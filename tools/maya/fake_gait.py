# -*- coding: utf-8 -*-
"""Stand-in for the walk that the Raspberry Pi sends, on this machine only.

    python fake_gait.py --ahead 1            # walks until Ctrl+C
    python fake_gait.py --turn 1 --walk 3    # walks for 3 s, then puts the feet down
    python fake_gait.py --servos absent      # says so, as a robot started without them

It is a plain tripod, enough to try the panel. The real cycle, with its gaits, is
src/hexapod_gait.
"""

import argparse
import json
import math
import time

HOST = "tcp://127.0.0.1"  # loopback only, by construction
GAITS = ("tripod", "ripple", "wave")
#: Metres, x ahead and y to the left, as src/hexapod_gait/config/gait.yaml.
RESTS = {
    "L_front": (0.1386, 0.1389),
    "L_mid": (0.0, 0.1718),
    "L_back": (-0.1386, 0.1389),
    "R_front": (0.1386, -0.1389),
    "R_mid": (0.0, -0.1718),
    "R_back": (-0.1386, -0.1389),
}
TRIPODS = (("L_front", "L_back", "R_mid"), ("L_mid", "R_front", "R_back"))
SPEED, TURN, STEP_SECONDS = 0.04, 0.22, 0.75
#: Metres, as the same file has them. The stand-in says the length and does not walk by it.
STEP = {"step_length": 0.10, "step_height": 0.03}
STEP_RANGE = {"step_length": (0.02, 0.10), "step_height": (0.02, 0.05)}


class FakeGait:
    def __init__(self):
        self.seq, self.selected, self.speed = 0, GAITS[0], 1.0
        self.step = dict(STEP)
        self.base = (0.0, 0.0, 0.0)
        self.feet = {leg: (x, y, 0.0) for leg, (x, y) in RESTS.items()}
        self.servos = None  # what it says of its servo node; None is a robot from before that
        self.in_the_air, self._tripod, self._done, self._left = (), 0, 0.0, {}

    def advance(self, ahead, left, turn, elapsed):
        elapsed *= self.speed
        self.seq += 1
        moving = bool(ahead or left or turn)
        if not self.in_the_air:
            resting = all(
                math.dist(self.feet[leg], (*RESTS[leg], 0.0)) < 1e-9
                for leg in TRIPODS[self._tripod]
            )
            if not moving and resting:
                self._tripod = 1 - self._tripod
                if all(math.dist(self.feet[leg], (*RESTS[leg], 0.0)) < 1e-9 for leg in RESTS):
                    return
            self.in_the_air, self._done = TRIPODS[self._tripod], 0.0
            self._left = {leg: self.feet[leg] for leg in self.in_the_air}
        dx, dy, turned = ahead * SPEED * elapsed, left * SPEED * elapsed, turn * TURN * elapsed
        x, y, yaw = self.base
        c, s = math.cos(yaw), math.sin(yaw)
        self.base = x + dx * c - dy * s, y + dx * s + dy * c, yaw + turned
        self._done = min(1.0, self._done + elapsed / STEP_SECONDS)
        for leg, foot in self.feet.items():
            if leg not in self.in_the_air:  # stays put, so it goes back as seen from the base
                c, s = math.cos(turned), math.sin(turned)
                px, py = foot[0] - dx, foot[1] - dy
                self.feet[leg] = px * c + py * s, py * c - px * s, 0.0
                continue
            rest, start = RESTS[leg], self._left[leg]
            half = STEP_SECONDS / 2.0
            target = (
                rest[0] + (ahead * SPEED - turn * TURN * rest[1]) * half,
                rest[1] + (left * SPEED + turn * TURN * rest[0]) * half,
            )
            share = self._done * self._done * (3.0 - 2.0 * self._done)
            self.feet[leg] = (
                start[0] + (target[0] - start[0]) * share,
                start[1] + (target[1] - start[1]) * share,
                (
                    self.step["step_height"] * math.sin(math.pi * self._done) ** 2
                    if self._done < 1.0
                    else 0.0
                ),
            )
        if self._done >= 1.0:
            self.in_the_air, self._tripod = (), 1 - self._tripod

    def apply(self, settings):
        """Take a change from the panel, as the real one does."""
        if settings.get("gait") in GAITS:
            self.selected = settings["gait"]
        self.speed = settings.get("speed", self.speed)
        for name, (least, most) in STEP_RANGE.items():
            if least <= settings.get(name, 0.0) <= most:
                self.step[name] = settings[name]

    def message(self):
        walking = bool(self.in_the_air) or any(
            math.dist(self.feet[leg], (*rest, 0.0)) > 1e-9 for leg, rest in RESTS.items()
        )
        return {
            "schema": 1,
            "type": "gait",
            "seq": self.seq,
            "gait": self.selected,
            "selected": self.selected,
            "speed": self.speed,
            **self.step,
            **{name + "_min": least for name, (least, _) in STEP_RANGE.items()},
            **{name + "_max": most for name, (_, most) in STEP_RANGE.items()},
            "walking": walking,
            "base": list(self.base),
            "feet": {leg: list(foot) for leg, foot in self.feet.items()},
            **({"servos": self.servos} if self.servos else {}),
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for way in ("ahead", "left", "turn"):
        parser.add_argument("--" + way, type=float, default=0.0, help="from -1 to 1")
    parser.add_argument("--wait", type=float, default=0.0, help="stand for this long first")
    parser.add_argument("--walk", type=float, default=0.0, help="seconds, 0 walks until Ctrl+C")
    parser.add_argument("--rate", type=float, default=50.0, help="messages per second")
    parser.add_argument("--port", type=int, default=5558, help="settings arrive on the next one")
    parser.add_argument("--servos", choices=("absent", "present", "unknown"), help="what it says")
    arguments = parser.parse_args()

    import zmq  # here, so that the tests of the format need no pyzmq

    context = zmq.Context.instance()
    out, settings = context.socket(zmq.PUB), context.socket(zmq.SUB)
    settings.setsockopt(zmq.SUBSCRIBE, b"")
    out.bind("%s:%d" % (HOST, arguments.port))
    settings.bind("%s:%d" % (HOST, arguments.port + 1))
    robot, begun, last = FakeGait(), time.monotonic(), time.monotonic()
    robot.servos = arguments.servos
    print("walking on %s:%d" % (HOST, arguments.port), flush=True)
    try:
        while True:
            time.sleep(1.0 / arguments.rate)
            while settings.poll(0):
                robot.apply(json.loads(settings.recv()))
            now = time.monotonic()
            since = now - begun - arguments.wait
            going = since > 0 and (not arguments.walk or since < arguments.walk)
            way = (arguments.ahead, arguments.left, arguments.turn) if going else (0.0, 0.0, 0.0)
            robot.advance(*way, min(now - last, 0.1))
            last = now
            out.send_string(json.dumps(robot.message()))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()

# -*- coding: utf-8 -*-
"""Measure rig_mapping.json on the robot, one joint at a time.

THIS MOVES THE ROBOT. Support the body with the legs clear of the ground, and
keep the joypad in hand: playstation stops, start arms.

    python calibrate_mapping.py --endpoint tcp://<robot>:5556

It holds the rest pose of homing.lua and moves only the joint being measured, by
at most 5 degrees at a time, through the same gate and speed limit as any pose.
For each joint it asks for two things: that the leg be brought to the shape the
rig has at rest, which gives servo_reference, and which way a larger servo angle
turns it, which gives sign. rig_reference is the rest angle of the rig joint,
already measured in Maya. Answers are saved after every joint; one that is left
out stays null, and the panel keeps refusing to send until all 18 are measured.

With --from-worked-out each joint starts from the values of rig_mapping.worked_out.json as a
proposal: `to` moves one step of at most 5 degrees towards the proposed angle. Nothing of it is
saved unless a person accepts the angle and says which way the joint went.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import shutil
import threading

import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))
#: In the repository, or a copy next to this file when installed for Maya.
HOMING = os.path.join(HERE, "..", "..", "src", "hexapod_servomotor", "config", "homing.lua")
if not os.path.exists(HOMING):
    HOMING = os.path.join(HERE, "homing.lua")
MAX_JOG = 5.0
SEND_PERIOD = 0.05

#: The shape of the rig at rest, and what a growing rig angle does, per segment.
REST_SHAPE = {
    "coxa": "middle legs straight out sideways, front and back legs 30 degrees from that",
    "femur": "the femur horizontal",
    "tibia": "the tibia hanging almost straight down, 86 degrees from the femur",
}
POSITIVE = {
    "coxa": "turn the leg counter-clockwise, seen from above",
    "femur": "raise the foot",
    "tibia": "open the knee, moving the foot outwards",
}


def segment_of(motor):
    return motor[2:-1]


def read_homing(text):
    """The rest angle of every motor, read from the text of homing.lua."""
    found = {name: float(value) for name, value in re.findall(r'\["(\w+)"\]\s*=\s*([0-9.]+)', text)}
    missing = [motor for motor in core.MOTORS if motor not in found]
    if missing:
        raise core.LinkError("homing.lua gives no angle for %s" % ", ".join(missing))
    return {motor: found[motor] for motor in core.MOTORS}


class Calibration:
    """The mapping being measured and the pose being held. No socket, no input."""

    def __init__(self, mapping, rest_mapping, homing, proposals=None):
        """:param proposals: the worked-out mapping, to start from; None proposes nothing"""
        if core.is_worked_out(mapping):
            raise core.LinkError("measured values do not go into the worked-out mapping")
        if proposals is not None and core.validate_mapping(proposals):
            raise core.LinkError("the worked-out mapping is not complete")
        self.mapping = mapping
        self._proposals = proposals
        self.pose = dict(homing)
        self._rest = {motor: rest_mapping[motor]["rig_reference"] for motor in core.MOTORS}

    def jog(self, motor, step):
        """Move one joint a little. Refuses a large step rather than cutting it."""
        if not math.isfinite(step) or abs(step) > MAX_JOG:
            raise core.LinkError("a step is at most %g degrees" % MAX_JOG)
        angle = self.pose[motor] + step
        if not core.MIN_SERVO <= angle <= core.MAX_SERVO:
            raise core.LinkError("%s would leave 0..180 degrees" % motor)
        self.pose[motor] = angle

    def proposal(self, motor):
        """The worked-out ``(servo angle at rest, whether a larger one is a larger rig angle)``."""
        if self._proposals is None:
            return None
        entry = self._proposals[motor]
        return entry["servo_reference"], entry["sign"] > 0

    def step_towards_proposal(self, motor):
        """One small step to the proposed angle, or none when it is there."""
        left = self.proposal(motor)[0] - self.pose[motor]
        self.jog(motor, max(-MAX_JOG, min(MAX_JOG, left)))

    def record(self, motor, rig_increases):
        """Keep the present angle as the one that matches the rig at rest.

        :param rig_increases: whether a larger servo angle is a larger rig angle
        """
        self.mapping[motor].update(
            sign=1 if rig_increases else -1,
            rig_reference=self._rest[motor],
            servo_reference=self.pose[motor],
        )

    def remaining(self):
        unmeasured = {motor for motor, _ in core.validate_mapping(self.mapping)}
        return [motor for motor in core.MOTORS if motor in unmeasured]

    def save(self, path):
        if os.path.exists(path):
            shutil.copyfile(path, path + ".bak")
        with open(path + ".tmp", "w", encoding="utf-8", newline="\n") as handle:
            json.dump(self.mapping, handle, indent=2)
            handle.write("\n")
        os.replace(path + ".tmp", path)


def ask(text, answers):
    while True:
        answer = input(text).strip().lower()
        if answer in answers:
            return answer
        print("  Answer with one of: %s" % ", ".join(answers))


def turns(segment, rig_increases):
    return "should %s%s" % ("" if rig_increases else "NOT ", POSITIVE[segment])


def see_direction(session, motor):
    """Move a little, ask, and move back. Whether a larger servo angle is a larger rig angle."""
    reference = session.pose[motor]
    step = MAX_JOG if reference + MAX_JOG <= core.MAX_SERVO else -MAX_JOG
    session.jog(motor, step)
    question = "  It is moving a little. Did that %s? y/n: " % POSITIVE[segment_of(motor)]
    try:
        seen = ask(question, ("y", "n"))
    finally:
        session.pose[motor] = reference
    return (seen == "y") == (step > 0)


def measure(session, motor):
    """Measure one joint. Returns False when it was left out."""
    segment, name = segment_of(motor), core.rig_name(session.mapping, motor)
    proposal = session.proposal(motor)
    print("\n%s  (%s)" % (name, motor))
    print("  Bring it to: %s." % REST_SHAPE[segment])
    if proposal:
        print(
            "  Worked out, not measured: that is at %.1f deg, and a larger angle %s."
            % (proposal[0], turns(segment, proposal[1]))
        )
    while True:
        text = input(
            "  %.1f deg. A number moves it (at most 5), %sok accepts, skip leaves it out: "
            % (session.pose[motor], "to goes towards the proposal, " if proposal else "")
        )
        text = text.strip().lower()
        if text == "skip":
            return False
        if text == "ok":
            break
        try:
            if proposal and text == "to":
                session.step_towards_proposal(motor)
            else:
                session.jog(motor, float(text))
        except ValueError as error:  # LinkError is one too
            print("  Refused: %s" % error)
    reference = session.pose[motor]
    rig_increases = see_direction(session, motor)
    if proposal and rig_increases != proposal[1]:
        print("  That is not what was worked out. Look once more: what you see counts.")
        rig_increases = see_direction(session, motor)
    if proposal:
        same = rig_increases == proposal[1]
        print("  The direction is %s." % ("as worked out" if same else "NOT as worked out"))
        print("  The angle is %+.1f deg from the worked-out one." % (reference - proposal[0]))
    session.record(motor, rig_increases)
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--endpoint", required=True, help="the bridge, tcp://<robot>:5556")
    parser.add_argument("--mapping", default=os.path.join(HERE, "rig_mapping.json"))
    parser.add_argument("--homing", default=HOMING, help="homing.lua of the robot")
    parser.add_argument("--motor", choices=core.MOTORS, help="measure this one only, again")
    parser.add_argument(
        "--from-worked-out",
        action="store_true",
        help="propose the values of %s, to be confirmed joint by joint" % core.WORKED_OUT_FILE,
    )
    arguments = parser.parse_args()

    from hexapod_pose_sender import PoseSender  # needs pyzmq, which the tests do not

    with open(arguments.homing, encoding="utf-8") as handle:
        homing = read_homing(handle.read())
    session = Calibration(
        core.load_json(arguments.mapping),
        core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
        homing,
        (
            core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))
            if arguments.from_worked_out
            else None
        ),
    )
    motors = [arguments.motor] if arguments.motor else session.remaining()
    if not motors:
        print("All 18 joints are measured. Use --motor to measure one again.")
        return

    finished = threading.Event()

    def stream():  # the robot stops when the poses do, so they never pause
        with PoseSender(endpoint=arguments.endpoint) as sender:
            while not finished.wait(SEND_PERIOD):
                sender.send(dict(session.pose))

    sender = threading.Thread(target=stream, daemon=True)
    sender.start()
    try:
        print(__doc__.split("\n\n")[1])
        input("Press start on the joypad, wait until the robot is at rest, then Enter: ")
        for motor in motors:
            if measure(session, motor):
                session.save(arguments.mapping)
                print("  Saved.")
    except (KeyboardInterrupt, EOFError):
        print("\nInterrupted: what was measured so far is saved.")
    finally:
        finished.set()  # the stream ends, and with it the permission to move
        sender.join(2)
    left = session.remaining()
    print("Still to measure: %s" % (", ".join(left) if left else "none"))


if __name__ == "__main__":
    main()

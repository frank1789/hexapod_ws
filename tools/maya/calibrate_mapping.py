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

A measurement is taken on real servos. The robot has to say, on the port of its walk, that it has
a servo node: without that nothing is sent and nothing recorded. The 3D robot of the dashboard
would confirm every worked-out value, because it is drawn with the same table.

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
import sys
import threading

import hexapod_link_core as core
import hexapod_link_gait as gait

HERE = os.path.dirname(os.path.abspath(__file__))
#: In the repository, or a copy next to this file when installed for Maya.
HOMING = os.path.join(HERE, "..", "..", "src", "hexapod_servomotor", "config", "homing.lua")
if not os.path.exists(HOMING):
    HOMING = os.path.join(HERE, "homing.lua")
MAX_JOG = 5.0
#: What a refusal calls the mapping that is being measured.
TO_FILL_IN = "the mapping to fill in (%s, or that of --mapping)" % core.MEASURED_FILE
SEND_PERIOD = 0.05
#: Seconds to wait for the word of the robot about its servos: the first, and each one after.
FIRST_WORD, NEXT_WORD = 5.0, 0.5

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


class ServoWatch:
    """Asks the robot, on the port of its walk, whether it has servos. Needs pyzmq."""

    def __init__(self, endpoint):
        """:param endpoint: where the poses go; the walk is two ports after, on the same robot"""
        import zmq

        self.endpoint = gait.endpoints(endpoint)[1]
        self._again = zmq.Again
        self._now = zmq.NOBLOCK
        self._socket = zmq.Context.instance().socket(zmq.SUB)
        self._socket.setsockopt(zmq.LINGER, 0)
        self._socket.setsockopt(zmq.CONFLATE, 1)
        self._socket.setsockopt(zmq.SUBSCRIBE, b"")
        self._socket.connect(self.endpoint)

    def doubt(self, wait=NEXT_WORD):
        """Why this may not be a robot with servos, None when it says now that it is one.

        A message that was lying there says nothing about now, so it waits for the next one.
        """
        try:
            self._socket.recv(self._now)
        except self._again:
            pass
        if not self._socket.poll(int(1000 * wait)):
            return (
                "the robot does not say on %s whether it has servos. It has to run, with "
                "hexapod_gait, and be reachable there" % self.endpoint
            )
        try:
            return servos_missing(gait.decode_gait(self._socket.recv()).servos)
        except core.LinkError as error:
            return "the message of the robot about its servos cannot be read: %s" % error

    def close(self):
        self._socket.close()


def servos_missing(servos):
    """Why nothing can be measured on a robot that says this word, None for ``present``."""
    if servos == "present":
        return None
    if servos is None:
        return "this robot does not say whether it has servos. Update its software"
    if servos == "absent":
        return (
            "the robot was started without its servos, so only the 3D robot of the dashboard "
            "would move. Start it with HEXAPOD_WITH_SERVOS=true and its power on"
        )
    return (
        "the robot has seen no servo node yet. Look in its log whether the node runs and both "
        "boards answer"
    )


def nobody_asked():
    return "nobody asked the robot whether it has servos"


class Calibration:
    """The mapping being measured and the pose being held. No socket, no input."""

    def __init__(self, mapping, rest_mapping, homing, proposals=None, doubt=nobody_asked):
        """
        :param proposals: the worked-out mapping, to start from; None proposes nothing
        :param doubt: called before a value is recorded: why the robot may have no servos, or None
        """
        if core.is_worked_out(mapping):
            raise core.LinkError("measured values do not go into the worked-out mapping")
        if proposals is not None and core.validate_mapping(proposals):
            raise core.LinkError("the worked-out mapping is not complete")
        others = {core.TEST_FILE: rest_mapping}
        if proposals is not None:
            others[core.WORKED_OUT_FILE] = proposals
        for file, each in {TO_FILL_IN: mapping, **others}.items():
            core.check_legs(each, file)  # by itself, so that the refusal names the file at fault
        for file, each in others.items():
            motor = core.other_legs(mapping, each)
            if motor:
                raise core.LinkError(
                    "%s and %s give %s to different legs of the rig, and one of them is wrong. "
                    "Take both from the same version of the panel" % (TO_FILL_IN, file, motor)
                )
        self.mapping = mapping
        self._proposals = proposals
        self._doubt = doubt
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

    def require_servos(self):
        doubt = self._doubt()
        if doubt:
            raise core.LinkError("only a robot with servos can be measured: %s" % doubt)

    def record(self, motor, rig_increases):
        """Keep the present angle as the one that matches the rig at rest. Refuses without servos.

        :param rig_increases: whether a larger servo angle is a larger rig angle
        """
        self.require_servos()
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
    question = "  The real leg is moving a little. Did that %s? y/n: " % POSITIVE[segment_of(motor)]
    try:
        seen = ask(question, ("y", "n"))
    finally:
        session.pose[motor] = reference
    return (seen == "y") == (step > 0)


def measure(session, motor):
    """Measure one joint. Returns False when it was left out, raises when there are no servos."""
    session.require_servos()  # before a person looks at anything; record() asks again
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

    from hexapod_pose_sender import PoseSender  # needs pyzmq

    with open(arguments.homing, encoding="utf-8") as handle:
        homing = read_homing(handle.read())
    watch = ServoWatch(arguments.endpoint)
    try:
        return calibrate(arguments, homing, watch, PoseSender)
    finally:
        watch.close()


def calibrate(arguments, homing, watch, pose_sender):
    try:
        session = Calibration(
            core.load_json(arguments.mapping),
            core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
            homing,
            (
                core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))
                if arguments.from_worked_out
                else None
            ),
            doubt=watch.doubt,
        )
    except core.LinkError as error:
        print("Nothing sent, nothing measured: %s." % error)
        return 1
    motors = [arguments.motor] if arguments.motor else session.remaining()
    if not motors:
        print("All 18 joints are measured. Use --motor to measure one again.")
        return 0
    doubt = watch.doubt(FIRST_WORD)
    if doubt:  # before the first pose
        print("Nothing sent, nothing measured: %s." % doubt)
        return 1

    finished = threading.Event()

    def stream():  # the robot stops when the poses do, so they never pause
        with pose_sender(endpoint=arguments.endpoint) as sender:
            while not finished.wait(SEND_PERIOD):
                sender.send(dict(session.pose))

    sender = threading.Thread(target=stream, daemon=True)
    sender.start()
    refused = False
    try:
        print(__doc__.split("\n\n")[1])
        input("Press start on the joypad, wait until the robot is at rest, then Enter: ")
        for motor in motors:
            if measure(session, motor):
                session.save(arguments.mapping)
                print("  Saved.")
    except (KeyboardInterrupt, EOFError):
        print("\nInterrupted: what was measured so far is saved.")
    except core.LinkError as error:
        refused = True
        print("\nStopped, this joint is not saved: %s." % error)
    finally:
        finished.set()  # the stream ends, and with it the permission to move
        sender.join(2)
    left = session.remaining()
    print("Still to measure: %s" % (", ".join(left) if left else "none"))
    return 1 if refused else 0


if __name__ == "__main__":
    sys.exit(main())

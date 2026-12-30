# -*- coding: utf-8 -*-
"""Unit tests for calibrate_mapping. Run: python -m unittest -v test_calibrate_mapping"""

import contextlib
import io
import json
import os
import sys
import tempfile
import threading
import unittest
from unittest import mock

try:
    import zmq
except ImportError:
    zmq = None

import calibrate_mapping as calibration
import fake_gait
import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))  # hexapod_pose_sender.py is one folder up


def with_servos():
    """What the robot answers when it has a servo node: no doubt."""
    return None


def session():
    return calibration.Calibration(
        core.load_json(os.path.join(HERE, "rig_mapping.json")),
        core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
        {motor: 90.0 for motor in core.MOTORS},
        doubt=with_servos,
    )


class Homing(unittest.TestCase):
    def test_reads_the_angles_the_robot_rests_at(self):
        with open(calibration.HOMING, encoding="utf-8") as handle:
            angles = calibration.read_homing(handle.read())
        self.assertEqual(set(angles), set(core.MOTORS))
        self.assertEqual(angles["L_coxaA"], 45.0)
        self.assertEqual(angles["R_tibiaB"], 90.0)

    def test_a_missing_motor_is_refused(self):
        with self.assertRaises(core.LinkError):
            calibration.read_homing('["L_coxaA"] = 45,')


class Jogging(unittest.TestCase):
    def test_moves_one_joint_only(self):
        s = session()
        s.jog("L_femurB", 2)
        self.assertEqual(s.pose["L_femurB"], 92.0)
        self.assertEqual({v for k, v in s.pose.items() if k != "L_femurB"}, {90.0})

    def test_refuses_a_large_step_and_the_ends_of_the_travel(self):
        s = session()
        with self.assertRaises(core.LinkError):
            s.jog("L_femurB", 6)
        s.pose["L_femurB"] = 178.0
        with self.assertRaises(core.LinkError):
            s.jog("L_femurB", 5)
        self.assertEqual(s.pose["L_femurB"], 178.0)

    def test_refuses_what_is_not_a_finite_number(self):
        with self.assertRaises(core.LinkError):
            session().jog("L_femurB", float("nan"))


class Recording(unittest.TestCase):
    def test_a_measured_joint_reproduces_its_rest_and_direction(self):
        s = session()
        s.jog("L_tibiaA", 4)
        s.record("L_tibiaA", rig_increases=False)
        entry = s.mapping["L_tibiaA"]
        rest = entry["rig_reference"]
        self.assertAlmostEqual(rest, -93.68)
        self.assertEqual(core.rig_to_servo(entry, rest), 94.0)
        self.assertEqual(core.rig_to_servo(entry, rest + 10), 84.0)

    def test_the_mapping_is_usable_only_when_all_eighteen_are_measured(self):
        s = session()
        for motor in core.MOTORS[:-1]:
            s.record(motor, rig_increases=True)
        self.assertEqual({m for m, _ in core.validate_mapping(s.mapping)}, {core.MOTORS[-1]})
        self.assertEqual(s.remaining(), [core.MOTORS[-1]])
        s.record(core.MOTORS[-1], rig_increases=True)
        self.assertEqual(core.validate_mapping(s.mapping), [])

    def test_saving_keeps_the_previous_file(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "rig_mapping.json")
            with open(path, "w", encoding="utf-8") as handle:
                handle.write('{"old": 1}')
            s = session()
            s.record("L_coxaA", rig_increases=True)
            s.save(path)
            self.assertEqual(core.load_json(path)["L_coxaA"]["sign"], 1)
            with open(path + ".bak", encoding="utf-8") as handle:
                self.assertEqual(json.load(handle), {"old": 1})


class OtherLegs(unittest.TestCase):
    """A file from before the rig was built anew would get the values of other legs."""

    FILES = (core.MEASURED_FILE, core.TEST_FILE, core.WORKED_OUT_FILE)

    def refusal(self, **changed):
        """What it says with one of the files changed: ``measured``, ``rest`` or ``worked_out``."""
        files = [core.load_json(os.path.join(HERE, name)) for name in self.FILES]
        for number, name in enumerate(("measured", "rest", "worked_out")):
            if name in changed:
                changed[name](files[number])
        with self.assertRaises(core.LinkError) as caught:
            calibration.Calibration(
                files[0],
                files[1],
                {motor: 90.0 for motor in core.MOTORS},
                files[2],
                doubt=with_servos,
            )
        return str(caught.exception)

    @staticmethod
    def old(mapping):
        """As a file from before the rig was built anew: other names and no places."""
        for motor in core.MOTORS:
            entry = mapping[motor]
            entry.pop("place", None)
            for one, other in (("L_Front", "L_Back"), ("L_Back", "L_Front")):
                if motor[0] == "L" and entry["attribute"].startswith(one):
                    entry["attribute"] = entry["attribute"].replace(one, other)
                    break

    def test_the_file_at_fault_is_named_and_no_other(self):
        for number, name in enumerate(("measured", "rest", "worked_out")):
            text = self.refusal(**{name: self.old})
            for other, file in enumerate(self.FILES):
                (self.assertIn if other == number else self.assertNotIn)(file, text)
            self.assertIn("from before the rig was built anew", text)

    def test_a_place_that_is_not_two_numbers_is_refused_without_a_traceback(self):
        for place in (None, "ahead", "ab", 8.76, [8.76], [8.76, None], ["a", "b"], [[], []], {}):
            for name in ("measured", "rest", "worked_out"):

                def spoil(mapping):
                    mapping["R_coxaB"]["place"] = place

                self.assertIn("R_coxaB", self.refusal(**{name: spoil}), place)

    def test_a_name_that_is_not_at_its_place_is_refused(self):
        def swapped(mapping):
            mapping["R_coxaB"]["place"] = mapping["L_coxaB"]["place"]

        self.assertIn("not at the place", self.refusal(measured=swapped))

        def one_joint(mapping):
            mapping["L_tibiaA"]["attribute"] = mapping["L_tibiaC"]["attribute"]

        self.assertIn("L_tibiaA the joint L_Back_Leg_tibia_FS_jnt", self.refusal(rest=one_joint))

    def test_two_good_files_that_disagree_are_both_named(self):
        def turned(mapping):
            for motor in core.MOTORS[:9]:
                other = "R" + motor[1:-1] + {"A": "C", "B": "B", "C": "A"}[motor[-1]]
                mapping[motor], mapping[other] = mapping[other], mapping[motor]

        text = self.refusal(measured=turned)
        self.assertIn(core.MEASURED_FILE, text)
        self.assertIn(core.TEST_FILE, text)
        self.assertIn("L_coxaA to different legs", text)

    def test_the_worked_out_file_has_the_same_legs(self):
        measured, worked_out = (
            core.load_json(os.path.join(HERE, name))
            for name in (core.MEASURED_FILE, core.WORKED_OUT_FILE)
        )
        self.assertIsNone(core.other_legs(measured, worked_out))


class FromWorkedOut(unittest.TestCase):
    """The worked-out values are proposals. What is saved is what a person saw."""

    def setUp(self):
        self.worked_out = core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))
        homing = {motor: 45.0 if "coxaA" in motor else 88.0 for motor in core.MOTORS}
        self.session = calibration.Calibration(
            core.load_json(os.path.join(HERE, core.MEASURED_FILE)),
            core.load_json(os.path.join(HERE, core.TEST_FILE)),
            homing,
            self.worked_out,
            doubt=with_servos,
        )

    def measure(self, motor, *answers):
        """Measure one joint with these answers. Returns the angles it went through and the text."""
        angles, given, shown = [], iter(answers), io.StringIO()

        def answer(question):
            shown.write(question)
            angles.append(self.session.pose[motor])
            return next(given)

        with mock.patch("builtins.input", answer), contextlib.redirect_stdout(shown):
            self.assertEqual(calibration.measure(self.session, motor), "skip" not in answers)
        self.assertEqual(list(given), [], "not every question was asked")
        return angles, shown.getvalue()

    def test_proposing_writes_nothing(self):
        self.assertEqual(self.session.remaining(), list(core.MOTORS))
        for answers in (("skip",), ("to", "skip")):
            self.measure("L_femurB", *answers)
            self.assertIsNone(self.session.mapping["L_femurB"]["sign"])
        self.assertEqual(self.session.remaining(), list(core.MOTORS))

    def test_the_way_to_the_proposal_is_in_small_steps(self):
        angles, text = self.measure("L_coxaA", *["to"] * 9, "ok", "n")
        self.assertEqual(angles[:10], [45.0 + 5.0 * step for step in range(10)])
        self.assertIn("at 90.0 deg", text)
        self.assertEqual(self.session.mapping["L_coxaA"]["servo_reference"], 90.0)

    def test_a_confirmed_proposal_is_what_the_worked_out_mapping_says(self):
        for motor in ("L_coxaA", "R_coxaB", "L_femurB", "R_tibiaC"):
            sign = self.worked_out[motor]["sign"]
            _, text = self.measure(motor, "to", "ok", "y" if sign > 0 else "n")
            self.assertEqual(self.session.mapping[motor]["sign"], sign)
            self.assertIn("is as worked out", text)
            self.assertIn("should %s" % ("" if sign > 0 else "NOT "), text)

    def test_what_the_person_saw_counts_not_the_proposal(self):
        # It is worked out to go down: seen going up twice, it goes up.
        _, text = self.measure("L_femurB", "4", "ok", "y", "y")
        entry = self.session.mapping["L_femurB"]
        self.assertEqual((entry["sign"], entry["servo_reference"]), (1, 92.0))
        self.assertIn("NOT as worked out", text)
        self.assertIn("+2.0 deg from the worked-out one", text)
        # A slip of the keyboard is put right by the second look.
        self.measure("R_femurB", "ok", "y", "n")
        self.assertEqual(self.session.mapping["R_femurB"]["sign"], -1)

    def test_a_large_step_is_refused_here_too(self):
        angles, text = self.measure("L_femurB", "6", "ok", "n")
        self.assertEqual(angles, [88.0, 88.0, 93.0])
        self.assertIn("Refused", text)

    def test_without_the_proposals_nothing_changes(self):
        self.session = session()
        angles, text = self.measure("L_femurB", "to", "ok", "y")
        self.assertEqual(angles, [90.0, 90.0, 95.0])
        self.assertNotIn("worked out", text.lower())

    def test_nothing_measured_goes_into_the_worked_out_file(self):
        with self.assertRaises(core.LinkError):
            calibration.Calibration(self.worked_out, self.worked_out, {})

    def test_proposals_that_are_not_complete_are_refused(self):
        unmeasured = core.load_json(os.path.join(HERE, core.MEASURED_FILE))
        with self.assertRaises(core.LinkError):
            calibration.Calibration(unmeasured, self.worked_out, {}, unmeasured)

    def test_a_saved_measurement_is_no_worked_out_mapping(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, core.MEASURED_FILE)
            self.measure("L_femurB", "to", "ok", "n")
            self.session.save(path)
            saved = core.load_json(path)
        self.assertFalse(core.is_worked_out(saved))
        self.assertNotIn("_local_only", saved)


class OnlyWithServos(unittest.TestCase):
    """The 3D robot agrees with every worked-out value, so it must not be able to confirm one."""

    def test_only_present_will_do(self):
        self.assertIsNone(calibration.servos_missing("present"))
        for word, reason in (
            ("absent", "HEXAPOD_WITH_SERVOS=true"),
            ("unknown", "both boards answer"),
            ("something new", "both boards answer"),
            ("Present", "both boards answer"),
            ("", "both boards answer"),
            (None, "Update its software"),
        ):
            self.assertIn(reason, calibration.servos_missing(word), word)

    def test_a_value_is_not_recorded_with_any_doubt(self):
        s = session()
        s._doubt = lambda: "the reason"
        with self.assertRaisesRegex(core.LinkError, "the reason"):
            s.record("L_femurB", True)
        self.assertEqual(s.remaining(), list(core.MOTORS))

    def test_without_an_answer_of_the_robot_there_is_doubt(self):
        s = calibration.Calibration(
            core.load_json(os.path.join(HERE, "rig_mapping.json")),
            core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
            {motor: 90.0 for motor in core.MOTORS},
        )
        with self.assertRaises(core.LinkError):
            s.record("L_femurB", True)


@unittest.skipIf(zmq is None, "pyzmq is not installed")
class AgainstARobot(unittest.TestCase):
    """The whole program, against a robot on this machine that says one thing or another."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = os.path.join(folder.name, core.MEASURED_FILE)
        with open(os.path.join(HERE, core.MEASURED_FILE), encoding="utf-8") as handle:
            self.before = handle.read()
        with open(self.path, "w", encoding="utf-8") as handle:
            handle.write(self.before)
        self.poses, self.walk = (zmq.Context.instance().socket(k) for k in (zmq.SUB, zmq.PUB))
        for socket in (self.poses, self.walk):
            socket.setsockopt(zmq.LINGER, 0)
            self.addCleanup(socket.close, 0)
        self.poses.setsockopt(zmq.SUBSCRIBE, b"")
        port = self.walk.bind_to_random_port("tcp://127.0.0.1", 20000, 60000) - 2
        self.endpoint = "tcp://127.0.0.1:%d" % port
        self.poses.bind(self.endpoint)
        self.robot = fake_gait.FakeGait()
        self.talking, self.nonsense, self.arrived = True, False, 0
        self.finished = threading.Event()
        talker = threading.Thread(target=self.play_the_robot, daemon=True)
        talker.start()
        self.addCleanup(talker.join)
        self.addCleanup(self.finished.set)
        for name, value in (("FIRST_WORD", 1.0), ("NEXT_WORD", 0.5)):
            patch = mock.patch.object(calibration, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def play_the_robot(self):
        while not self.finished.wait(0.02):
            while self.poses.poll(0):
                self.poses.recv()
                self.arrived += 1
            if self.talking:
                self.robot.seq += 1
                message = "{" if self.nonsense else json.dumps(self.robot.message())
                self.walk.send_string(message)

    def calibrate(self, *answers, options=("--from-worked-out",)):
        """Run the program with these answers. One that can be called is called for its answer."""
        given, shown = iter(answers), io.StringIO()

        def answer(question):
            shown.write(question)
            reply = next(given)
            if callable(reply):
                reply = reply()
            return reply

        arguments = ["calibrate_mapping.py", "--endpoint", self.endpoint, "--mapping", self.path]
        with mock.patch.object(sys, "argv", arguments + ["--motor", "L_femurB", *options]):
            with mock.patch("builtins.input", answer), contextlib.redirect_stdout(shown):
                status = calibration.main()
        self.assertEqual(list(given), [], "not every question was asked: " + shown.getvalue())
        return status, shown.getvalue()

    def assert_nothing_measured(self):
        with open(self.path, encoding="utf-8") as handle:
            self.assertEqual(handle.read(), self.before)

    def refused_before_the_first_pose(self, reason):
        for options in (("--from-worked-out",), ()):
            status, text = self.calibrate(options=options)
            self.assertEqual(status, 1, options)
            self.assertIn(reason, text)
            self.finished.wait(0.2)
            self.assertEqual(self.arrived, 0, "a pose was sent")
            self.assert_nothing_measured()

    def test_an_old_or_spoilt_file_ends_the_program_with_a_reason(self):
        self.robot.servos = "present"
        mapping = json.loads(self.before)
        for place in (None, "ahead", [8.76]):
            mapping["L_coxaA"]["place"] = place
            self.before = json.dumps(mapping)
            with open(self.path, "w", encoding="utf-8") as handle:
                handle.write(self.before)
            self.refused_before_the_first_pose("does not say where the leg of L_coxaA stands")

    def test_a_robot_with_servos_is_measured(self):
        self.robot.servos = "present"
        for options in (("--from-worked-out",), ()):

            def then_ok():
                self.finished.wait(0.5)  # the poses are on their way meanwhile
                return "ok"

            status, text = self.calibrate("", then_ok, "n", options=options)
            self.assertEqual(status, 0, text)
            entry = core.load_json(self.path)["L_femurB"]
            self.assertEqual((entry["sign"], entry["servo_reference"]), (-1, 90.0))
            self.assertGreater(self.arrived, 0)

    def test_a_robot_without_servos_is_refused(self):
        self.robot.servos = "absent"
        self.refused_before_the_first_pose("HEXAPOD_WITH_SERVOS=true")

    def test_a_robot_that_is_not_sure_is_refused(self):
        self.robot.servos = "unknown"
        self.refused_before_the_first_pose("both boards answer")

    def test_a_robot_from_before_the_word_is_refused(self):
        self.refused_before_the_first_pose("Update its software")

    def test_a_silent_robot_is_refused(self):
        self.robot.servos, self.talking = "present", False
        self.refused_before_the_first_pose("has to run")

    def test_a_message_that_cannot_be_read_is_refused(self):
        self.robot.servos, self.nonsense = "present", True
        self.refused_before_the_first_pose("cannot be read")

    def stops_when(self, change, reason):
        """The robot changes while a person looks at the leg, after the last check but one."""
        self.robot.servos = "present"

        def then_say_no():
            self.finished.wait(0.2)  # the time to look: messages go on arriving
            change()
            self.finished.wait(0.1)
            return "n"

        status, text = self.calibrate("", "ok", then_say_no)
        self.assertEqual(status, 1, text)
        self.assertIn(reason, text)
        self.assertNotIn("Saved", text)
        self.assert_nothing_measured()

    def test_a_robot_that_loses_its_servos_meanwhile_is_not_recorded(self):
        self.stops_when(lambda: setattr(self.robot, "servos", "absent"), "HEXAPOD_WITH_SERVOS=true")

    def test_a_word_from_before_the_silence_does_not_count(self):
        # The last "present" is still lying in the socket.
        self.stops_when(lambda: setattr(self, "talking", False), "has to run")


if __name__ == "__main__":
    unittest.main()

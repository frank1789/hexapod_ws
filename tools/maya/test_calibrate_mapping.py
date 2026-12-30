# -*- coding: utf-8 -*-
"""Unit tests for calibrate_mapping. Run: python -m unittest -v test_calibrate_mapping"""

import contextlib
import io
import json
import os
import tempfile
import unittest
from unittest import mock

import calibrate_mapping as calibration
import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))


def session():
    return calibration.Calibration(
        core.load_json(os.path.join(HERE, "rig_mapping.json")),
        core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
        {motor: 90.0 for motor in core.MOTORS},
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


if __name__ == "__main__":
    unittest.main()

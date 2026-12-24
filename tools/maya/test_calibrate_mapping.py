# -*- coding: utf-8 -*-
"""Unit tests for calibrate_mapping. Run: python -m unittest -v test_calibrate_mapping"""

import json
import os
import tempfile
import unittest

import calibrate_mapping as calibration
import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))
HOMING = os.path.join(HERE, "..", "..", "src", "hexapod_servomotor", "config", "homing.lua")


def session():
    return calibration.Calibration(
        core.load_json(os.path.join(HERE, "rig_mapping.json")),
        core.load_json(os.path.join(HERE, "rig_mapping.test.json")),
        {motor: 90.0 for motor in core.MOTORS},
    )


class Homing(unittest.TestCase):
    def test_reads_the_angles_the_robot_rests_at(self):
        with open(HOMING, encoding="utf-8") as handle:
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


if __name__ == "__main__":
    unittest.main()

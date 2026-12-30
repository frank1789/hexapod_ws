# -*- coding: utf-8 -*-
"""The worked-out mapping. Run: python -m unittest -v test_make_worked_out_mapping"""

import copy
import math
import os
import random
import unittest

import hexapod_link_core as core
import make_worked_out_mapping as maker

HERE = os.path.dirname(os.path.abspath(__file__))
#: How far, in cm, a foot of the 3D robot may be from that of the rig.
SAME_FOOT = 0.1


def turn(axis, degrees):
    """A turn about any axis, for column vectors."""
    x, y, z = axis
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    k = 1.0 - c
    return [
        [c + x * x * k, x * y * k - z * s, x * z * k + y * s, 0.0],
        [y * x * k + z * s, c + y * y * k, y * z * k - x * s, 0.0],
        [z * x * k - y * s, z * y * k + x * s, c + z * z * k, 0.0],
        [0.0, 0.0, 0.0, 1.0],
    ]


def move(matrix, point):
    return tuple(sum(m * p for m, p in zip(row, (*point, 1.0))) for row in matrix[:3])


class WorkedOut(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.transforms = maker.rig_transforms()
        cls.hinges = maker.rig_hinges(cls.transforms)
        cls.joints = maker.urdf_transforms()
        cls.motors = maker.motors_and_signs()
        cls.mapping = core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))

    def test_the_file_is_what_the_sources_give(self):
        text = maker.text_of(maker.work_out(self.hinges, self.joints, self.motors))
        with open(os.path.join(HERE, core.WORKED_OUT_FILE), encoding="utf-8") as handle:
            self.assertEqual(handle.read(), text, "run make_worked_out_mapping.py")

    def test_it_says_what_it_is(self):
        self.assertTrue(core.is_worked_out(self.mapping))
        self.assertIn("NOT MEASURED", self.mapping["_warning"])
        self.assertTrue(self.mapping["_local_only"], "a panel from before it refuses it by this")
        self.assertEqual(core.validate_mapping(self.mapping), [])

    def test_the_rig_at_rest_is_the_robot_with_every_servo_at_90(self):
        rest = {name: hinge.angle for name, hinge in self.hinges.items()}
        for motor, angle in core.build_pose(self.mapping, rest).items():
            self.assertAlmostEqual(angle, 90.0, places=2, msg=motor)

    def rig_foot(self, motor, angles, foot):
        """Where a point of the tibia goes when the three joints of the rig read ``angles``."""
        matrix, rest = turn((0, 1, 0), 0), turn((0, 1, 0), 0)
        for segment, angle in angles.items():
            attribute = self.mapping[motor.replace("tibia", segment)]["attribute"]
            name, axis = attribute.split(".")
            local = self.transforms[name][1]
            about = (0, 1, 0) if axis == "rotateY" else (0, 0, 1)
            rest = maker.multiply(rest, local)
            posed = turn(about, angle)
            for row in range(3):
                posed[row][3] = local[row][3]
            matrix = maker.multiply(matrix, posed)
        # The point in the tibia, from the rest: the inverse of a turn and a move.
        offset = [a - b for a, b in zip(foot, maker.place_of(rest))]
        inside = tuple(sum(rest[r][c] * offset[r] for r in range(3)) for c in range(3))
        return move(matrix, inside)

    def robot_foot(self, motor, pose):
        """Where the 3D robot shows the same point for the commands of ``pose``."""
        matrix, rest = turn((0, 1, 0), 0), turn((0, 1, 0), 0)
        for segment in ("coxa", "femur", "tibia"):
            name = motor.replace("tibia", segment)
            joint, sign = self.motors[name]
            _, local, axis = self.joints[joint]
            rest = maker.multiply(rest, local)
            matrix = maker.multiply(
                maker.multiply(matrix, local), turn(axis, sign * (pose[name] - 90.0))
            )
        joint = self.motors[motor][0]
        foot = maker.place_of(self.joints[joint.replace("tibia", "foot")][1])
        offset = [a - b for a, b in zip(foot, maker.place_of(rest))]
        inside = tuple(sum(rest[r][c] * offset[r] for r in range(3)) for c in range(3))
        return maker.in_rig(foot), maker.in_rig(move(matrix, inside))

    def test_a_pose_of_the_rig_looks_the_same_on_the_3d_robot(self):
        chance = random.Random(1)
        for _ in range(200):
            rig, turned = {}, {}
            for motor in core.MOTORS:
                entry = self.mapping[motor]
                turned[motor] = entry["rig_reference"] + chance.uniform(-80.0, 80.0)
                rig[entry["attribute"]] = turned[motor]
            pose = core.build_pose(self.mapping, rig)
            for motor in core.MOTORS:
                if "tibia" not in motor:
                    continue
                angles = {
                    segment: turned[motor.replace("tibia", segment)]
                    for segment in ("coxa", "femur", "tibia")
                }
                at_rest, shown = self.robot_foot(motor, pose)
                self.assertLess(
                    math.dist(self.rig_foot(motor, angles, at_rest), shown), SAME_FOOT, motor
                )

    def test_a_sign_of_the_robot_turns_that_of_the_mapping(self):
        motors = dict(self.motors, L_femurB=(self.motors["L_femurB"][0], -1))
        changed = maker.work_out(self.hinges, self.joints, motors)
        differ = [m for m in core.MOTORS if changed[m] != self.mapping[m]]
        self.assertEqual(differ, ["L_femurB"])
        self.assertEqual(changed["L_femurB"]["sign"], -self.mapping["L_femurB"]["sign"])

    def test_the_names_of_the_legs_do_not_matter(self):
        # As the export of 28 December 2026 had them, and the panel until then.
        old = {"L_Front": "R_Back", "L_Mid": "R_Mid", "L_Back": "R_Front"}
        old.update({"R_Front": "L_Front", "R_Mid": "L_Mid", "R_Back": "L_Back"})
        renamed = {}
        for attribute, hinge in self.hinges.items():
            leg, rest = attribute.split("_Leg_")
            renamed["%s_Leg_%s" % (old[leg], rest)] = hinge
        mapping = maker.work_out(renamed, self.joints, self.motors)
        self.assertEqual(mapping["L_coxaA"]["attribute"], "R_Back_Leg_coxa_FS_jnt.rotateY")
        for motor in core.MOTORS:
            for field in ("sign", "rig_reference", "servo_reference"):
                self.assertEqual(mapping[motor][field], self.mapping[motor][field], motor)

    def test_a_rig_that_does_not_fit_is_refused(self):
        for joint, change in (
            ("L_Mid_Leg_femur_FS_jnt.rotateZ", {"place": (0.0, 3.0, -9.9)}),
            ("L_Mid_Leg_femur_FS_jnt.rotateZ", {"axis": (0.0, 1.0, 0.0)}),
            ("L_Mid_Leg_tibia_FS_jnt.rotateZ", {"angle": -80.0}),
        ):
            hinges = copy.copy(self.hinges)
            hinges[joint] = hinges[joint]._replace(**change)
            with self.assertRaises(core.LinkError, msg=str(change)) as caught:
                maker.work_out(hinges, self.joints, self.motors)
            self.assertIn(caught.exception.joint, ("L_femurB", "L_tibiaB"))


if __name__ == "__main__":
    unittest.main()

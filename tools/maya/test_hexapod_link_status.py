# -*- coding: utf-8 -*-
"""The panel must never say something other than what is happening."""

import collections
import itertools
import unittest

import hexapod_link_status as status
from hexapod_link_core import Tilt


class Joypad(unittest.TestCase):
    def tone(self, *args, **kwargs):
        return status.joypad_status(*args, **kwargs).tone

    def test_each_state(self):
        self.assertEqual(self.tone(False, False, None), status.OFF)
        self.assertEqual(self.tone(True, True, None), status.WAITING)
        self.assertEqual(self.tone(True, False, 0.1), status.WAITING)
        self.assertEqual(self.tone(True, True, 0.1), status.ACTIVE)
        self.assertEqual(self.tone(True, True, 0.6), status.HELD)
        self.assertEqual(
            self.tone(True, False, 0.6), status.WAITING
        )  # box off: nothing is being held

    def test_a_blocked_leg_and_an_error_are_named(self):
        self.assertIn("R_Back_Leg", status.joypad_status(True, True, 0.1, ["R_Back_Leg"]).detail)
        self.assertIn("boom", status.joypad_status(True, False, 0.1, stopped="boom").detail)

    def test_the_help_tilts_with_select_and_recentres_with_triangle(self):
        held = status.joypad_status(True, True, 0.1, ["R_Back_Leg"]).detail
        self.assertIn("Triangle, which recentres", held)
        self.assertNotIn("Select", held)
        driving = status.joypad_status(True, True, 0.1).detail
        self.assertIn("Select makes it follow the tilt of the joypad", driving)
        self.assertIn("Triangle recentres it", driving)


class TheTilt(unittest.TestCase):
    def test_each_state(self):
        known = Tilt(True, True, 0.1, -0.05)
        for arguments, expected in (
            ((False, False, None, False), "not connected"),
            ((True, True, None, False), "nothing received"),
            ((True, True, Tilt(), False), "not there. The robot does not send it"),
            ((True, True, Tilt(sent=True), False), "not known"),
            (
                (True, False, known, False),
                "off (roll +5.7\u00b0, pitch -2.9\u00b0). The joypad does",
            ),
            ((True, True, known, False, None), "name no button"),
            ((True, True, known, False), "Select makes the body follow it"),
            ((True, True, known, True), "The body follows the tilt of the joypad: roll +5.7\u00b0"),
        ):
            self.assertIn(expected, status.tilt_text(*arguments))
        self.assertIn(
            "pitch +0.0", status.tilt_text(True, True, Tilt(True, True, 0.0, -1e-9), True)
        )


class Walk(unittest.TestCase):
    Message = collections.namedtuple("Message", "gait selected walking step", defaults=(None,))

    def test_each_state(self):
        stands = self.Message("tripod", "tripod", False)
        walks = self.Message("tripod", "tripod", True)
        changes = self.Message("tripod", "wave", True)
        for arguments, expected in (
            ((False, None, None, False), "Not connected"),
            ((True, None, None, False), "does not send its walk"),
            ((True, walks, 3.0, False), "stopped sending"),
            ((True, walks, 0.1, True), "Let go of L3"),
            ((True, changes, 0.1, False), "from tripod to wave"),
            ((True, walks, 0.1, False), "The robot walks"),
            ((True, stands, 0.1, False), "The robot stands"),
        ):
            self.assertIn(expected, status.walk_text(*arguments))

    def test_the_step_is_said_when_the_robot_says_it(self):
        walks = self.Message("tripod", "tripod", True, (6.0, 3.0))
        self.assertEqual(
            status.walk_text(True, walks, 0.1, False),
            "The robot walks. Its steps are 6.0 cm long and 3.0 cm high",
        )
        self.assertEqual(
            status.walk_text(True, walks._replace(step=None), 0.1, False), "The robot walks"
        )


class Robot(unittest.TestCase):
    def test_says_whether_the_robot_is_physical(self):
        self.assertIn("PHYSICAL ROBOT", status.robot_status(True, True, False).headline)
        self.assertNotIn("PHYSICAL", status.robot_status(True, True, True).headline)
        self.assertIn("PHYSICAL ROBOT", status.robot_status(True, False, False).detail)

    def test_an_error_carries_its_reason(self):
        got = status.robot_status(True, False, True, stopped="L_femurB is out of range")
        self.assertEqual(got.tone, status.ERROR)
        self.assertIn("L_femurB", got.detail)


class OutOfRange(unittest.TestCase):
    OUT = [("L_Front_Leg_tibia_FS_jnt", 3.68), ("R_Mid_Leg_femur_FS_jnt", 12.0)]

    def robot(self, held=True, local=False, **more):
        return status.robot_status(
            True, True, local, 20.0, out_of_range=self.OUT, held=held, **more
        )

    def test_it_names_every_joint_and_how_far(self):
        for held in (True, False):
            got = self.robot(held)
            self.assertEqual(got.tone, status.HELD)
            self.assertIn("out of range", got.headline)
            self.assertIn("L_Front_Leg_tibia_FS_jnt by 3.68\u00b0", got.detail)
            self.assertIn("R_Mid_Leg_femur_FS_jnt by 12.00\u00b0", got.detail)

    def test_it_says_whether_anything_is_sent(self):
        holding, silent = self.robot(), self.robot(False)
        self.assertIn("PHYSICAL ROBOT", holding.detail)
        self.assertIn("Holding", holding.headline)
        self.assertNotIn("PHYSICAL", silent.headline + silent.detail)
        self.assertIn("Nothing has been sent", silent.detail)
        self.assertIn("follows the walk again after half a second, or stops", silent.detail)

    def test_a_tiny_excess_is_not_said_to_be_nothing(self):
        for past, said in ((0.001, "by less than 0.01\u00b0"), (0.01, "by 0.01\u00b0")):
            got = status.robot_status(True, True, False, out_of_range=[("a_jnt", past)])
            self.assertIn("a_jnt " + said, got.detail)

    def test_the_top_names_the_joint_and_says_where_the_pose_goes(self):
        joypad = status.joypad_status(True, True, 0.1)
        top = status.overall_status(joypad, self.robot(), False)
        self.assertEqual(
            top.headline,
            "Holding the last pose: L_Front_Leg_tibia_FS_jnt out of range (+1 more)",
        )
        self.assertEqual(
            top.detail,
            "The last pose still goes to the PHYSICAL ROBOT. It follows the rig again as soon "
            "as every joint is back.",
        )
        one = status.robot_status(True, True, False, out_of_range=self.OUT[:1], held=True)
        top = status.overall_status(joypad, one, False)
        self.assertNotIn("more", top.headline)
        self.assertIn("as soon as the joint is back", top.detail)
        silent = status.overall_status(joypad, self.robot(False), False)
        self.assertIn("Nothing sent: L_Front_Leg_tibia_FS_jnt", silent.headline)
        self.assertIn("Nothing is being sent to the robot", silent.detail)
        worked = status.overall_status(joypad, self.robot(worked_out=True), False, True)
        self.assertIn("goes to the 3D robot of the dashboard", worked.detail)

    def test_only_the_joint_out_of_range_has_a_red_cell(self):
        self.assertEqual(status.cell_tone("R_Mid_Leg_femur_FS_jnt", self.OUT), status.ERROR)
        self.assertIsNone(status.cell_tone("R_Mid_Leg_tibia_FS_jnt", self.OUT))
        self.assertIsNone(status.cell_tone("R_Mid_Leg_femur_FS_jnt", []))

    def test_an_error_and_a_box_off_come_first(self):
        self.assertEqual(self.robot(stopped="boom").tone, status.ERROR)
        self.assertEqual(
            status.robot_status(True, False, False, out_of_range=self.OUT).headline, "Not sending"
        )

    def test_the_top_does_not_say_that_the_rig_is_sent(self):
        for joypad, held in itertools.product(
            (
                status.joypad_status(True, True, 0.1),
                status.joypad_status(True, False, None),
                status.joypad_status(True, True, 2.0),
                status.joypad_status(True, False, 0.1, stopped="bad"),
            ),
            (True, False),
        ):
            top = status.overall_status(joypad, self.robot(held), False)
            text = top.headline + " " + top.detail
            self.assertIn("out of range", text)
            self.assertEqual("Nothing is being sent to the robot" in text, not held, text)
            self.assertNotIn("rig moves the", text)
            self.assertNotIn("still being sent", text)
            self.assertNotEqual(top.tone, status.ACTIVE)
            if joypad.tone == status.HELD:
                self.assertIn("Joypad silent", text)


class WorkedOut(unittest.TestCase):
    def test_a_robot_without_servos_is_not_called_the_physical_one(self):
        joypad = status.joypad_status(True, True, 0.1)
        robot = status.robot_status(True, True, False, 20.0, worked_out=True)
        top = status.overall_status(joypad, robot, False, True)
        for text in (robot.headline, robot.detail, top.detail):
            self.assertNotIn("PHYSICAL", text)
        self.assertIn("not measured", robot.detail)
        self.assertIn("no servos", top.detail)


class Overall(unittest.TestCase):
    def test_every_combination_tells_the_truth_about_sending(self):
        joypads = [
            status.joypad_status(*a, stopped=s)
            for a, s in (
                ((False, False, None), None),
                ((True, False, None), None),
                ((True, True, 0.1), None),
                ((True, True, 2.0), None),
                ((True, False, 0.1), "bad"),
            )
        ]
        robots = [
            (sending, local, status.robot_status(True, sending, local, stopped=stop))
            for sending, local, stop in itertools.product(
                (True, False), (True, False), (None, "bad")
            )
            if not (sending and stop)
        ]
        # A joint out of range: with a held pose something is sent, without one nothing is.
        robots += [
            (
                held,
                local,
                status.robot_status(True, True, local, out_of_range=[("a_jnt", 1.0)], held=held),
            )
            for held, local in itertools.product((True, False), (True, False))
        ]
        for joypad, (sending, local, robot) in itertools.product(joypads, robots):
            top = status.overall_status(joypad, robot, local)
            text = top.headline + " " + top.detail
            self.assertEqual("PHYSICAL ROBOT" in text, sending and not local, text)
            if not sending:
                self.assertNotIn("rig moves the", text)

    def test_a_held_rig_is_explained_at_the_top(self):
        held = status.joypad_status(True, True, 0.1, ["R_Back_Leg"])
        for sending in (False, True):
            top = status.overall_status(held, status.robot_status(True, sending, True), True)
            self.assertEqual(top.tone, status.HELD)
            self.assertIn("leg out of reach", top.headline)
            self.assertNotIn("Tick a box", top.detail)
            self.assertEqual("still being sent" in top.detail, sending)

    def test_disconnected(self):
        top = status.overall_status(
            status.joypad_status(False, False, None), status.robot_status(False, False, True), True
        )
        self.assertEqual(top.tone, status.OFF)


if __name__ == "__main__":
    unittest.main()

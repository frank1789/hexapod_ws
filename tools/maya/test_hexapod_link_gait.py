# -*- coding: utf-8 -*-
"""Unit tests for hexapod_link_gait. Run: python -m unittest -v test_hexapod_link_gait"""

import json
import math
import unittest

import fake_gait
import hexapod_link_core as core
import hexapod_link_gait as gait

#: Where the feet of the rig rest around Base_main_secondary_ctrl, in cm, by place.
RESTS = {
    "L_front": (13.856, -13.888),
    "L_mid": (0.0, -17.181),
    "L_back": (-13.860, -13.886),
    "R_front": (13.858, 13.887),
    "R_mid": (0.0, 17.181),
    "R_back": (-13.858, 13.887),
}
STANDING = {leg: (x, 0.0, z) for leg, (x, z) in RESTS.items()}


def message(**changes):
    state = fake_gait.FakeGait().message()
    state.update(changes)
    return {key: value for key, value in state.items() if value is not ...}


class Decoding(unittest.TestCase):
    def test_metres_ahead_and_left_become_the_centimetres_of_the_rig(self):
        feet = message()["feet"]
        feet["L_front"] = [0.14, 0.13, 0.02]
        walk = gait.decode_gait(
            json.dumps(message(feet=feet, base=[0.1, 0.2, math.pi / 2], walking=True))
        )
        # Ahead is +X and the left is -Z.
        for value, expected in zip(walk.feet["L_front"], (14.0, 2.0, -13.0)):
            self.assertAlmostEqual(value, expected)
        for value, expected in zip(walk.base, (10.0, -20.0, 90.0)):
            self.assertAlmostEqual(value, expected)
        self.assertTrue(walk.walking)

    def test_each_foot_goes_where_the_rig_rests_it(self):
        walk = gait.decode_gait(json.dumps(message()))
        self.assertEqual(sorted(walk.feet), sorted(RESTS))
        for leg, (x, height, z) in walk.feet.items():
            self.assertLess(math.dist((x, height, z), STANDING[leg]), 0.05, leg)

    def test_the_step_is_in_the_centimetres_of_the_rig(self):
        walk = gait.decode_gait(json.dumps(message(step_length=0.06)))
        self.assertEqual(walk.step, (6.0, 3.0))
        self.assertEqual(walk.step_range, ((2.0, 10.0), (2.0, 5.0)))

    def test_a_robot_from_before_the_step_is_followed_all_the_same(self):
        old = message(**{key: ... for key in message() if key.startswith("step_")})
        walk = gait.decode_gait(json.dumps(old))
        self.assertIsNone(walk.step)
        self.assertIsNone(walk.step_range)
        self.assertEqual(walk.gait, "tripod")

    def test_a_malformed_message_is_refused(self):
        feet = message()["feet"]
        for payload in (
            b"\xff",
            "walk",
            "[1]",
            json.dumps(message(schema=2)),
            json.dumps(message(type="joypad")),
            json.dumps(message(seq=...)),
            json.dumps(message(seq=1.5)),
            json.dumps(message(gait="gallop")),
            json.dumps(message(selected=...)),
            json.dumps(message(speed="fast")),
            json.dumps(message(speed=0)),
            json.dumps(message(step_length="long")),
            json.dumps(message(step_height=...)),
            json.dumps(message(step_length=0)),
            json.dumps(message(step_length_max=...)),
            json.dumps(message(step_height_min=float("inf"))),
            json.dumps(message(walking=1)),
            json.dumps(message(base=[0, 0])),
            json.dumps(message(base=[0, 0, float("nan")])),
            json.dumps(message(feet=[])),
            json.dumps(message(feet=dict(feet, L_mid=[0, 1]))),
            json.dumps(message(feet={"L_mid": [0, 1, 2]})),
        ):
            with self.assertRaises(core.LinkError, msg=payload):
                gait.decode_gait(payload)


class OnTheRig(unittest.TestCase):
    def test_each_foot_goes_to_the_leg_that_stands_in_its_place(self):
        walk = gait.decode_gait(json.dumps(message()))
        for names, front_left in (
            (core.LEG_NAMES, "L_Front_Leg"),
            (core.OLD_LEG_NAMES, "R_Back_Leg"),
        ):
            places = {leg: core.LEG_PLACES[position] for position, leg in names.items()}
            feet = gait.on_rig(walk, places).feet
            self.assertEqual(feet[front_left], walk.feet["L_front"])
            self.assertEqual(len(feet), 6)
            for leg, (x, _, z) in feet.items():  # further out than its coxa, on the same side
                self.assertGreaterEqual(x * places[leg][0], 0.0, leg)
                self.assertGreater(z * places[leg][1], 0.0, leg)
                self.assertLess(math.dist((x, z), places[leg]), 11.0, leg)


class Asking(unittest.TestCase):
    def test_only_what_changes_is_asked_for(self):
        self.assertEqual(
            json.loads(gait.encode_settings("wave", 0.5)),
            {"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5},
        )
        self.assertEqual(
            json.loads(gait.encode_settings(None, 0.5)),
            {"schema": 1, "type": "gait_settings", "speed": 0.5},
        )

    def test_a_step_goes_out_in_metres_and_only_when_asked_for(self):
        self.assertEqual(
            json.loads(gait.encode_settings(None, 1.0, (6.0, None))),
            {"schema": 1, "type": "gait_settings", "speed": 1.0, "step_length": 0.06},
        )
        self.assertEqual(
            json.loads(gait.encode_settings("wave", 1.0, (10.0, 4.5))),
            {
                "schema": 1,
                "type": "gait_settings",
                "gait": "wave",
                "speed": 1.0,
                "step_length": 0.1,
                "step_height": 0.045,
            },
        )

    def test_what_the_robot_has_already_is_not_asked_for_again(self):
        self.assertEqual(gait.missing_step((6.0, 4.0), (6.0, 3.0)), (None, 4.0))
        self.assertEqual(gait.missing_step((None, 4.0), (6.0, 4.0)), (None, None))
        self.assertEqual(gait.missing_step((6.0, None), None), (6.0, None))

    def test_the_stand_in_takes_a_step_within_its_range(self):
        robot = fake_gait.FakeGait()
        robot.apply(json.loads(gait.encode_settings(None, 1.0, (6.0, 4.0))))
        self.assertEqual(gait.decode_gait(json.dumps(robot.message())).step, (6.0, 4.0))
        robot.apply(json.loads(gait.encode_settings(None, 1.0, (60.0, 1.0))))
        self.assertEqual(gait.decode_gait(json.dumps(robot.message())).step, (6.0, 4.0))

    def test_the_walk_is_on_the_two_ports_after_the_joypad(self):
        self.assertEqual(
            gait.endpoints("tcp://192.0.2.1:5557"), ("tcp://192.0.2.1:5558", "tcp://192.0.2.1:5559")
        )
        for bad in ("tcp://192.0.2.1", "tcp://192.0.2.1:65534", "tcp://host:port"):
            with self.assertRaises(core.LinkError):
                gait.endpoints(bad)


class Follower:
    """The rig in numbers, moved by the real follower."""

    def __init__(self):
        self.robot, self.follower = fake_gait.FakeGait(), gait.Follower()
        self.base, self.feet = (0.0, 0.0, 0.0), dict(STANDING)

    def tick(self, ahead=0.0, left=0.0, turn=0.0, elapsed=0.02, held=False):
        self.robot.advance(ahead, left, turn, elapsed)
        walk = gait.decode_gait(json.dumps(self.robot.message()))
        step = self.follower.follow(walk, self.feet, elapsed)
        if step and held:
            self.follower.forget()
        elif step:
            self.feet = step.feet
            self.base = gait.compose(self.base, step.moved)
        return step

    def run(self, seconds, **way):
        for _ in range(round(seconds / 0.02)):
            self.tick(**way)

    def world(self, leg):
        x, height, z = self.feet[leg]
        place = gait.compose(self.base, (x, z, 0.0))
        return place[0], height, place[1]


class Following(unittest.TestCase):
    def test_a_robot_that_stands_moves_nothing(self):
        rig = Follower()
        rig.feet["R_mid"] = (1.0, 2.0, 19.0)  # placed by hand
        for _ in range(20):
            self.assertIsNone(rig.tick())
        self.assertEqual(rig.feet["R_mid"], (1.0, 2.0, 19.0))

    def test_the_rig_goes_where_the_robot_goes(self):
        for way, expected in (
            ({"ahead": 1.0}, (1, 0, 0)),
            ({"ahead": -1.0}, (-1, 0, 0)),
            ({"left": 1.0}, (0, -1, 0)),
            ({"left": -1.0}, (0, 1, 0)),
            ({"turn": 1.0}, (0, 0, 1)),
            ({"turn": -1.0}, (0, 0, -1)),
        ):
            rig = Follower()
            rig.tick()
            rig.run(4.0, **way)
            for value, sign in zip(rig.base, expected):
                if sign:
                    self.assertGreater(value * sign, 5.0, way)
                else:
                    self.assertAlmostEqual(value, 0.0, places=6, msg=way)

    def test_the_rig_starts_from_where_it_is(self):
        rig = Follower()
        rig.robot.base = (3.0, -2.0, 1.0)  # the robot walked before the panel listened
        rig.base = (50.0, 20.0, 90.0)
        rig.tick()
        rig.run(4.0, ahead=1.0)
        self.assertAlmostEqual(rig.base[0], 50.0, places=6)  # facing -Z
        self.assertLess(rig.base[1], 15.0)

    def test_feet_on_the_ground_stay_put_even_when_messages_are_lost(self):
        for way in ({"ahead": 1.0}, {"turn": 1.0}, {"ahead": 0.5, "left": 0.5, "turn": -0.5}):
            rig = Follower()
            rig.feet["L_mid"] = (0.5, 0.0, -16.5)  # not quite where the robot rests
            rig.tick()
            for number in range(300):
                for _ in range(number % 4):  # these never arrive
                    rig.robot.advance(elapsed=0.02, **{"ahead": 0, "left": 0, "turn": 0, **way})
                before = {leg: rig.world(leg) for leg in RESTS}
                was = set(rig.robot.in_the_air)
                rig.tick(**way)
                if number % 4 == 0:
                    for leg in RESTS:
                        if leg not in was and leg not in rig.robot.in_the_air:
                            self.assertLess(math.dist(before[leg], rig.world(leg)), 1e-6)

    def test_a_foot_placed_by_hand_is_walked_back_without_a_jump(self):
        rig = Follower()
        rig.tick()
        rig.feet["R_mid"] = (1.0, 2.0, 19.0)
        for _ in range(300):
            before = dict(rig.feet)
            rig.tick(ahead=1.0)
            self.assertLess(max(math.dist(before[k], rig.feet[k]) for k in RESTS), 0.8)
        rig.run(4.0)
        self.assertLess(math.dist(rig.feet["R_mid"], STANDING["R_mid"]), 0.05)

    def test_a_walk_that_has_already_begun_is_not_joined(self):
        rig = Follower()
        for _ in range(50):
            self.assertIsNone(rig.tick(ahead=1.0))
        self.assertTrue(rig.follower.waiting)
        rig.run(3.0)  # let go: the feet go down
        self.assertFalse(rig.follower.waiting)
        rig.run(2.0, ahead=1.0)
        self.assertGreater(rig.base[0], 2.0)

    def test_a_rig_that_could_not_follow_waits_for_the_next_walk(self):
        rig = Follower()
        rig.tick()
        rig.run(1.0, ahead=1.0)
        rig.tick(ahead=1.0, held=True)
        base, feet = rig.base, dict(rig.feet)
        rig.run(1.0, ahead=1.0)
        self.assertEqual((rig.base, rig.feet), (base, feet))
        rig.run(4.0)
        rig.run(4.0, ahead=1.0)
        self.assertGreater(rig.base[0], base[0] + 5.0)
        rig.run(4.0)
        for leg, foot in rig.feet.items():
            self.assertLess(math.dist(foot, STANDING[leg]), 0.05)

    def test_a_restarted_robot_does_not_throw_the_rig_back(self):
        rig = Follower()
        rig.tick()
        rig.run(4.0, ahead=1.0)
        rig.run(4.0)
        place = rig.base
        rig.robot = fake_gait.FakeGait()  # counts from zero again
        rig.run(0.5)
        self.assertEqual(rig.base, place)
        rig.run(4.0, ahead=1.0)
        self.assertGreater(rig.base[0], place[0] + 5.0)


class Place(unittest.TestCase):
    def test_compose_and_relative_are_opposites(self):
        start = (12.0, -7.0, 130.0)
        place = (3.0, 5.0, -100.0)
        back = gait.compose(start, gait.relative(start, place))
        self.assertAlmostEqual(back[0], place[0])
        self.assertAlmostEqual(back[1], place[1])
        self.assertAlmostEqual(math.remainder(back[2] - place[2], 360.0), 0.0)

    def test_heading_is_positive_to_the_left(self):
        x, z, heading = gait.compose((0.0, 0.0, 90.0), (10.0, 0.0, 0.0))
        self.assertAlmostEqual(x, 0.0)
        self.assertAlmostEqual(z, -10.0)
        self.assertEqual(heading, 90.0)


if __name__ == "__main__":
    unittest.main()

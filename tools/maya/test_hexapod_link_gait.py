# -*- coding: utf-8 -*-
"""Unit tests for hexapod_link_gait. Run: python -m unittest -v test_hexapod_link_gait"""

import math
import unittest

import hexapod_link_gait as gait

#: Where the feet of the rig rest around Base_main_secondary_ctrl, in cm.
RESTS = {
    "L_Front_Leg": (13.858, 13.887),
    "L_Mid_Leg": (0.0, 17.181),
    "L_Back_Leg": (-13.858, 13.887),
    "R_Front_Leg": (-13.860, -13.886),
    "R_Mid_Leg": (0.0, -17.181),
    "R_Back_Leg": (13.856, -13.888),
}
SETTINGS = {
    "forward": {"L3.y": 1.0},
    "sideways": {"Circle": 1.0, "Square": -1.0},
    "turn": {"L3.x": -1.0},
    "speed": 6.0,
    "turn_speed": 17.0,
    "step_length": 6.0,
    "step_height": 3.0,
}
TICK = 0.02


class Walker:
    """The rig in numbers: where the base is, and the feet around it."""

    def __init__(self, pace=1.0):
        self.state, self.pace = gait.IDLE, pace
        self.base = (0.0, 0.0, 0.0)
        self.feet = {leg: (0.0, 0.0, 0.0) for leg in RESTS}

    def tick(self, forward=0.0, turn=0.0, elapsed=TICK, sideways=0.0):
        inputs = {"L3.y": forward, "L3.x": -turn, "Circle": sideways}
        self.state, self.feet, moved = gait.advance(
            self.state, self.feet, RESTS, SETTINGS, inputs, elapsed, self.pace
        )
        self.base = gait.compose(self.base, moved)

    def run(self, seconds, forward=0.0, turn=0.0, sideways=0.0):
        for _ in range(round(seconds / TICK)):
            self.tick(forward, turn, sideways=sideways)

    def world(self, leg):
        x, height, z = self.feet[leg]
        place = gait.compose(self.base, (RESTS[leg][0] + x, RESTS[leg][1] + z, 0.0))
        return place[0], height, place[1]

    def reach(self):
        return max(math.hypot(x, z) for x, _, z in self.feet.values())


class Tripods(unittest.TestCase):
    def test_each_leg_is_in_one_tripod(self):
        self.assertEqual(sorted(sum(gait.TRIPODS, ())), sorted(RESTS))

    def test_the_centre_stays_over_the_three_feet_on_the_ground(self):
        for legs in gait.TRIPODS:
            corners = [RESTS[leg] for leg in legs]
            sides = [a[0] * b[1] - a[1] * b[0] for a, b in zip(corners, corners[1:] + corners[:1])]
            self.assertTrue(all(s > 0 for s in sides) or all(s < 0 for s in sides), legs)


class Walking(unittest.TestCase):
    def test_a_centred_stick_moves_nothing(self):
        walker = Walker()
        walker.run(1.0)
        self.assertEqual(walker.base, (0.0, 0.0, 0.0))
        self.assertFalse(walker.state.walking)

    def test_forward_goes_towards_plus_x_at_the_speed_of_the_settings(self):
        walker = Walker()
        walker.run(2.0, forward=1.0)
        x = walker.base[0]
        walker.run(5.0, forward=1.0)
        self.assertAlmostEqual(walker.base[0] - x, 30.0, delta=0.3)
        self.assertAlmostEqual(walker.base[1], 0.0)
        self.assertAlmostEqual(walker.base[2], 0.0)

    def test_backward_is_the_other_way(self):
        walker = Walker()
        walker.run(3.0, forward=-1.0)
        self.assertLess(walker.base[0], -10.0)

    def test_the_stick_to_the_right_turns_to_the_right_on_the_spot(self):
        walker = Walker()
        for _ in range(100):
            walker.state, walker.feet, moved = gait.advance(
                walker.state, walker.feet, RESTS, SETTINGS, {"L3.x": 1.0}, TICK
            )
            walker.base = gait.compose(walker.base, moved)
        self.assertLess(walker.base[2], -20.0)  # clockwise from above, as rotateY counts
        self.assertAlmostEqual(math.hypot(*walker.base[:2]), 0.0)

    def test_circle_and_square_walk_sideways_without_turning(self):
        for button, sign in (("Circle", 1), ("Square", -1)):  # +Z is the right when facing +X
            walker = Walker()
            for _ in range(150):
                walker.state, walker.feet, moved = gait.advance(
                    walker.state, walker.feet, RESTS, SETTINGS, {button: 1.0}, TICK
                )
                walker.base = gait.compose(walker.base, moved)
            self.assertGreater(walker.base[1] * sign, 10.0, button)
            self.assertAlmostEqual(walker.base[0], 0.0)
            self.assertAlmostEqual(walker.base[2], 0.0)

    def test_sideways_follows_the_heading(self):
        walker = Walker()
        walker.base = (0.0, 0.0, -90.0)  # turned right: the right is now -X
        walker.run(3.0, sideways=1.0)
        self.assertLess(walker.base[0], -10.0)
        self.assertAlmostEqual(walker.base[1], 0.0)

    def test_a_slanting_walk_is_not_faster(self):
        walker = Walker()
        walker.run(2.0, forward=1.0, sideways=1.0)
        start = walker.base
        walker.run(4.0, forward=1.0, sideways=1.0)
        self.assertAlmostEqual(math.dist(start, walker.base), 24.0, delta=0.3)

    def test_forward_follows_the_heading(self):
        walker = Walker()
        walker.base = (0.0, 0.0, -90.0)  # turned right: ahead is now +Z
        walker.run(3.0, forward=1.0)
        self.assertAlmostEqual(walker.base[0], 0.0)
        self.assertGreater(walker.base[1], 10.0)

    def test_a_foot_on_the_ground_never_slides(self):
        for forward, turn, sideways in (
            (1.0, 0.0, 0.0),
            (0.0, 1.0, 0.0),
            (0.7, -0.7, 0.0),
            (0.02, 0.0, 0.0),
            (0.5, 0.5, -1.0),
        ):
            walker = Walker()
            for _ in range(400):
                swinging = set(gait.TRIPODS[walker.state.tripod])
                before = {leg: walker.world(leg) for leg in RESTS}
                tripod = walker.state.tripod
                walker.tick(forward, turn, sideways=sideways)
                if walker.state.tripod != tripod:
                    continue  # the feet changed over within this tick
                for leg in set(RESTS) - swinging:
                    self.assertLess(math.dist(before[leg], walker.world(leg)), 1e-9)

    def test_three_feet_are_always_down(self):
        walker = Walker()
        highest = 0.0
        for _ in range(400):
            walker.tick(1.0, 0.5)
            heights = [foot[1] for foot in walker.feet.values()]
            self.assertLessEqual(sum(h > 1e-9 for h in heights), 3)
            self.assertGreaterEqual(min(heights), 0.0)
            highest = max(highest, *heights)
        self.assertAlmostEqual(highest, 3.0, delta=0.1)

    def test_no_foot_leaves_its_step_even_when_the_stick_jumps_about(self):
        sticks = ((1, 0), (-1, 1), (0, -1), (1, 1), (0.1, 0), (-1, -1), (0, 0), (0, 1), (1, -1))
        for pace in (0.05, 1.0, 2.0):
            walker = Walker(pace)
            for number in range(1200):
                walker.tick(*sticks[number // 17 % len(sticks)])
                self.assertLess(walker.reach(), 3.1)  # half a step, and a little for the arc

    def test_feet_never_jump(self):
        walker = Walker()
        for number in range(1200):
            before = dict(walker.feet)
            walker.tick(*((1, 0), (0, 0), (-1, 1))[number // 13 % 3])
            step = max(math.dist(before[leg], walker.feet[leg]) for leg in RESTS)
            self.assertLess(step, 0.8)  # 40 cm/s

    def test_letting_go_puts_every_foot_down_at_rest(self):
        for seconds in (0.1, 0.5, 1.3, 2.7):
            walker = Walker()
            walker.run(seconds, forward=1.0, turn=0.4)
            place = walker.base
            walker.run(2.5)
            self.assertFalse(walker.state.walking)
            self.assertEqual(walker.base, place)
            for foot in walker.feet.values():
                self.assertLess(math.hypot(*foot), 1e-6)

    def test_rig_speed_changes_the_pace_and_not_the_length_of_the_steps(self):
        places = {}
        for pace in (0.5, 1.0, 2.0):
            walker = Walker(pace)
            walker.run(2.0, forward=1.0)
            start, longest = walker.base[0], 0.0
            for _ in range(200):
                walker.tick(1.0)
                longest = max(longest, walker.reach())
            places[pace] = walker.base[0] - start
            self.assertAlmostEqual(longest, 3.0, delta=0.15)
        self.assertAlmostEqual(places[2.0], 2 * places[1.0], delta=0.5)
        self.assertAlmostEqual(places[0.5], places[1.0] / 2, delta=0.5)

    def test_the_way_walked_does_not_depend_on_the_ticks(self):
        ends = []
        for elapsed in (0.01, 0.05):
            walker = Walker()
            for _ in range(round(4.0 / elapsed)):
                walker.tick(1.0, 0.0, elapsed)
            ends.append(walker.base[0])
        self.assertAlmostEqual(*ends, delta=0.1)

    def test_a_stalled_maya_does_not_become_a_long_jump(self):
        walker = Walker()
        walker.tick(1.0, elapsed=30.0)
        self.assertLessEqual(walker.base[0], 0.6 + 1e-9)

    def test_a_foot_moved_by_hand_is_walked_back_to_rest(self):
        walker = Walker()
        walker.feet["L_Mid_Leg"] = (1.0, 2.0, -1.0)
        walker.run(1.0)
        self.assertEqual(walker.feet["L_Mid_Leg"], (1.0, 2.0, -1.0))  # not before it walks
        walker.run(2.0, forward=1.0)
        walker.run(2.5)
        self.assertLess(math.hypot(*walker.feet["L_Mid_Leg"]), 1e-6)


class Place(unittest.TestCase):
    def test_relative_undoes_compose(self):
        start, moved = (3.0, -4.0, 30.0), (10.0, 2.0, -75.0)
        back = gait.relative(start, gait.compose(start, moved))
        for got, wanted in zip(back, moved):
            self.assertAlmostEqual(got, wanted)

    def test_the_heading_goes_the_short_way_round(self):
        self.assertAlmostEqual(gait.relative((0, 0, 170.0), (0, 0, -170.0))[2], 20.0)


if __name__ == "__main__":
    unittest.main()

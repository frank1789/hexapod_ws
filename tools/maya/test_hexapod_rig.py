# -*- coding: utf-8 -*-
"""What the panel reads from the scene and writes to it, with a few lines in the place of Maya.

The joints are those of the exported model, at rest. The controls are made up: a foot control
rests where hexapod_gait rests that foot, and turns with its leg.
Run: python -m unittest -v test_hexapod_rig
"""

import json
import math
import os
import sys
import types
import unittest
from unittest import mock

import fake_gait
import hexapod_link_core as core
import hexapod_link_gait as gait
import hexapod_rig as rig
import make_worked_out_mapping as maker

HERE = os.path.dirname(os.path.abspath(__file__))


class Matrix:
    """MMatrix, as far as it is used: rows, the translation in the last one."""

    def __init__(self, numbers):
        self.rows = [list(numbers[row : row + 4]) for row in range(0, 16, 4)]

    def getElement(self, row, column):  # noqa: N802 - the name Maya gives it
        return self.rows[row][column]

    def __mul__(self, other):
        return Matrix(
            [
                sum(self.rows[r][k] * other.rows[k][c] for k in range(4))
                for r in range(4)
                for c in range(4)
            ]
        )

    def flat(self):
        return [number for row in self.rows for number in row]

    def inverse(self):
        """Of a turn and a move."""
        turn = [[self.rows[c][r] for c in range(3)] for r in range(3)]
        back = [-sum(self.rows[3][k] * turn[k][c] for k in range(3)) for c in range(3)]
        return Matrix([*turn[0], 0, *turn[1], 0, *turn[2], 0, *back, 1])


def turned(degrees, place=(0.0, 0.0, 0.0)):
    """A turn about Y as rotateY has it, then a move."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return Matrix([c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, *place, 1])


class Scene:
    """The stand-in for maya.cmds.

    :param names: what the leg at each place is called
    :param under_body: turns the legs with their joints under the body, in degrees
    :param mirror: puts the legs of one side on the other
    :param base: the turn of the base against the body, in degrees
    """

    def __init__(self, names=None, under_body=0.0, mirror=False, base=0.0):
        self.names = names or core.LEG_NAMES
        self.controls, self.switches, self.fixed = {}, {}, {}
        self.walk = {".translateX": 0.0, ".translateZ": 0.0, ".rotateY": 0.0}
        self.body = turned(12.0, (1.0, 2.0, -3.0))  # as the joypad may have left it
        transforms = maker.rig_transforms()
        for position, name in self.names.items():
            for segment in ("coxa", "femur", "tibia"):
                exported = "%s_%s_FS_jnt" % (core.LEG_NAMES[position], segment)
                local = transforms[exported][1]
                rows = Matrix([local[row][column] for column in range(4) for row in range(4)])
                joint = "%s_%s_FS_jnt" % (name, segment)
                self.fixed[joint + ".matrix"] = rows.flat()
                if segment == "coxa":
                    if mirror:
                        rows.rows[3][2] *= -1.0
                    world = rows * turned(under_body) * self.body
                    self.fixed[joint + ".worldMatrix[0]"] = world.flat()
            x, y = fake_gait.RESTS[position]
            control = name + "_ik_tip_ctrl"
            self.controls[control] = [0.0, 0.0, 0.0]
            self.fixed[control + ".parentMatrix[0]"] = (
                turned(37.0 * len(self.controls), (100.0 * x, 0.0, -100.0 * y)) * turned(base)
            ).flat()
            self.switches[name + "_ik_fk_switch_ctrl.ik_fk_switch"] = 0.0
        self.written = []  #: every control set, in order
        self.out = lambda pushed: False  #: whether a leg is out of reach with the body there
        self.pushed = dict.fromkeys((axis["attribute"] for axis in LAYOUT["axes"]), 0.0)
        self.fixed[rig.BODY_JOINT + ".worldInverseMatrix[0]"] = self.body.inverse().flat()

    def foot(self, position):
        """Where the foot control of the leg at a place is, ``(x, height, z)`` from the base."""
        control = self.names[position] + "_ik_tip_ctrl"
        parent = Matrix(self.fixed[control + ".parentMatrix[0]"])
        place = Matrix([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, *self.controls[control], 1]) * parent
        return tuple(place.rows[3][:3])

    # -- maya.cmds
    def currentUnit(self, angle=False, **_):  # noqa: N802
        return "deg" if angle else "cm"

    def objExists(self, node):  # noqa: N802
        everything = [*self.fixed, *self.controls, *self.switches, *self.pushed, rig.WALK_CONTROL]
        tips = [name + "_tip_jnt" for name in self.names.values()]
        known = {each.split(".")[0] for each in everything + tips}
        return node.split(".")[0] in known

    def ls(self, pattern, recursive):
        assert pattern.startswith("*") and recursive
        return [n[: -len(".matrix")] for n in self.fixed if n.endswith(pattern[1:] + ".matrix")]

    def getAttr(self, attribute):  # noqa: N802
        node, _, channel = attribute.partition(".")
        if node == rig.WALK_CONTROL:
            if channel == "worldInverseMatrix[0]":  # the controls hang on it: seen from it
                return turned(0.0).flat()
            return self.walk["." + channel]
        if channel == "translate":
            return [tuple(self.controls[node])]
        if attribute in self.pushed:
            return self.pushed[attribute]
        if attribute in self.switches:
            return self.switches[attribute]
        return self.fixed[attribute]

    def setAttr(self, attribute, value):  # noqa: N802
        self.written.append(attribute)
        node, channel = attribute.split(".")
        if node == rig.WALK_CONTROL:
            self.walk["." + channel] = value
        elif attribute in self.pushed:
            self.pushed[attribute] = value
        else:
            self.controls[node]["XYZ".index(channel[-1])] = value

    def xform(self, node, **_):
        """Every foot reaches its target, but for one leg where ``out`` says so."""
        off = node == self.names["L_front"] + "_tip_jnt" and self.out(self.pushed)
        return (1.0 if off else 0.0, 0.0, 0.0)

    def undoInfo(self, **_):  # noqa: N802
        pass


LAYOUT = core.load_json(os.path.join(HERE, "link_config.json"))["layout"]


class InAScene(unittest.TestCase):
    def use(self, scene):
        maya, api = types.ModuleType("maya"), types.ModuleType("maya.api")
        maya.cmds, maya.api, api.OpenMaya = scene, api, types.SimpleNamespace(MMatrix=Matrix)
        modules = {
            "maya": maya,
            "maya.cmds": scene,
            "maya.api": api,
            "maya.api.OpenMaya": api.OpenMaya,
        }
        patched = mock.patch.dict(sys.modules, modules)
        patched.start()
        self.addCleanup(patched.stop)
        self.robot, self.follower = fake_gait.FakeGait(), gait.Follower()
        return rig.Rig()

    def step(self, model, **way):
        self.robot.advance(**{"ahead": 0.0, "left": 0.0, "turn": 0.0, "elapsed": 0.02, **way})
        walk = gait.decode_gait(json.dumps(self.robot.message()))
        self.assertEqual(model.follow(self.follower, walk, 0.02), [])
        return walk


class Lean(InAScene):
    """The body of the rig and the tilt of the joypad."""

    ROLL, PITCH = "Body_01_ctrl.rotateX", "Body_01_ctrl.rotateZ"

    def follow(self, scene, ticks, inputs=None, roll=8.0, pitch=-8.0):
        """A press of Select, then so many ticks. Returns what held the body in the last one."""
        model, mode = self.use(scene), core.TiltMode()
        self.model, self.mode = model, mode
        buttons = dict.fromkeys(core.BUTTONS, 0)
        tilt = core.Tilt(True, True, math.radians(roll), math.radians(pitch))
        for down in (0, 1):
            mode.update(LAYOUT, {"buttons": {**buttons, "Select": down}, "tilt": tilt})
        for _ in range(ticks):
            blocked = model.move(LAYOUT, inputs or {}, 0.02, 1.0, mode)
        return blocked

    def test_the_body_leans_as_the_joypad_does(self):
        scene = Scene()
        self.assertEqual(self.follow(scene, 1), [])
        self.assertAlmostEqual(scene.pushed[self.ROLL], 0.9)
        self.assertEqual(sorted(scene.written), [self.ROLL, self.PITCH], "set once each")
        self.assertEqual(self.follow(scene, 20), [])
        self.assertAlmostEqual(scene.pushed[self.ROLL], 8.0)
        self.assertAlmostEqual(scene.pushed[self.PITCH], 8.0)

    def test_it_goes_back_and_then_rests(self):
        scene = Scene()
        self.follow(scene, 20)
        self.mode.forget()
        for _ in range(20):
            self.model.move(LAYOUT, {}, 0.02, 1.0, self.mode)
        self.assertEqual((scene.pushed[self.ROLL], scene.pushed[self.PITCH]), (0.0, 0.0))
        self.assertFalse(self.mode.leaning)

    def silent(self, seconds, speed=1.0):
        for _ in range(round(seconds / 0.02)):  # as the session: it asks for moves while it leans
            self.mode.forget()
            if self.mode.leaning:
                self.model.move(LAYOUT, {}, 0.02, speed, self.mode)

    def test_a_silent_joypad_does_not_leave_a_way_back_for_later(self):
        scene = Scene()
        self.follow(scene, 20)
        scene.out = lambda pushed: min(pushed[self.ROLL], pushed[self.PITCH]) < 5.0
        self.silent(1.0)
        self.assertTrue(self.mode.leaning, "a foot may still come down")
        self.silent(0.5)
        self.assertFalse(self.mode.leaning)
        stays = dict(scene.pushed)
        self.assertGreater(stays[self.ROLL], 5.0)
        scene.out = lambda pushed: False  # the leg is free, and the joypad as silent as before
        self.silent(5.0)
        self.assertEqual(scene.pushed, stays)
        # Nor does it go on once the joypad is back: nobody asked for it.
        tilt = core.Tilt(True, True, 0.1, 0.1)
        self.mode.update(LAYOUT, {"buttons": dict.fromkeys(core.BUTTONS, 0), "tilt": tilt})
        self.model.move(LAYOUT, {}, 0.02, 1.0, self.mode)
        self.assertEqual(scene.pushed, stays)

    def test_a_leg_that_is_free_in_time_lets_it_go_back(self):
        scene = Scene()
        self.follow(scene, 20)
        scene.out = lambda pushed: min(pushed[self.ROLL], pushed[self.PITCH]) < 5.0
        self.silent(0.8)
        scene.out = lambda pushed: False
        self.silent(0.5)
        self.assertEqual((scene.pushed[self.ROLL], scene.pushed[self.PITCH]), (0.0, 0.0))

    def test_a_slow_way_back_is_not_taken_for_a_held_one(self):
        scene = Scene()
        self.follow(scene, 20)
        self.silent(4.0, speed=0.05)  # 8 degrees at 2.25 a second
        self.assertEqual((scene.pushed[self.ROLL], scene.pushed[self.PITCH]), (0.0, 0.0))

    def test_short_holds_add_up(self):
        """Or a leg that lets go now and then would leave it open for ever."""
        scene = Scene()
        self.follow(scene, 20)
        for hold in range(4):
            at = dict(scene.pushed)
            scene.out = lambda pushed, at=at: pushed != at
            self.silent(0.3)
            self.assertEqual(self.mode.leaning, hold < 3)
            scene.out = lambda pushed: False
            self.silent(0.02)
        self.assertGreater(scene.pushed[self.ROLL], 4.0)

    def test_while_somebody_holds_the_joypad_it_waits_for_the_leg(self):
        scene = Scene()
        self.follow(scene, 20)
        scene.out = lambda pushed: min(pushed[self.ROLL], pushed[self.PITCH]) < 5.0
        state = {"buttons": dict.fromkeys(core.BUTTONS, 0), "tilt": core.Tilt(sent=True)}
        for _ in range(150):
            self.mode.update(LAYOUT, state)
            held = self.model.move(LAYOUT, {}, 0.02, 1.0, self.mode)
        self.assertEqual(held, [scene.names["L_front"]], "and the leg is named")
        self.assertTrue(self.mode.leaning)
        for _ in range(3):  # each silence has its own second
            self.silent(0.8)
            self.assertTrue(self.mode.leaning)
            self.mode.update(LAYOUT, state)

    def test_where_both_tilts_are_out_of_reach_one_goes_on(self):
        for stuck, free in ((self.ROLL, self.PITCH), (self.PITCH, self.ROLL)):
            scene = Scene()
            scene.out = lambda pushed, stuck=stuck: pushed[stuck] > 3.0
            for ticks in (5, 20):  # while the other still goes, and once it is there
                held = self.follow(scene, ticks)
                self.assertEqual(held, [scene.names["L_front"]], "and it is said")
            self.assertAlmostEqual(scene.pushed[free], 8.0)
            self.assertAlmostEqual(scene.pushed[stuck], 2.7)

    def test_a_tilt_out_of_reach_holds_up_no_other_move(self):
        scene = Scene()
        scene.out = lambda pushed: pushed[self.ROLL] > 3.0 or pushed[self.PITCH] > 3.0
        self.follow(scene, 20, {"R2": 1.0})
        self.assertAlmostEqual(scene.pushed["Body_01_ctrl.translateY"], 20 * 0.18)

    def test_a_move_out_of_reach_holds_up_no_tilt(self):
        scene = Scene()
        scene.out = lambda pushed: pushed["Body_01_ctrl.translateY"] > 1.0
        self.assertEqual(self.follow(scene, 20, {"R2": 1.0}), [scene.names["L_front"]])
        self.assertAlmostEqual(scene.pushed[self.ROLL], 8.0)


class Legs(InAScene):
    def test_the_places_are_those_of_the_export_wherever_the_body_is(self):
        for position, place in self.use(Scene()).read_leg_places().items():
            at = {leg: p for p, leg in core.LEG_NAMES.items()}[position]
            self.assertLess(math.dist(place, core.LEG_PLACES[at]), 0.02, position)

    def test_every_foot_of_the_walk_moves_the_leg_in_its_place(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            for way in ({"ahead": 1.0}, {"left": -1.0}, {"turn": 1.0}):
                scene = Scene(names)
                model = self.use(scene)
                self.step(model)
                lifted = set()
                for _ in range(90):
                    walk = self.step(model, **way)
                    for position, foot in walk.feet.items():
                        self.assertLess(math.dist(scene.foot(position), foot), 0.05, position)
                        if foot[1] > 1.0:
                            lifted.add(position)
                self.assertEqual(lifted, set(core.LEG_PLACES), "the walk lifts every foot")

    def test_the_body_goes_by_the_joypad_alone_and_only_once(self):
        """The walk of the robot has a body of its own, moved by the same joypad. The panel follows
        the base and the feet of it and no body, so an arrow counts once here."""
        for button, channel, way in (
            ("Up", "translateX", 1.0),
            ("Down", "translateX", -1.0),
            ("Right", "translateZ", 1.0),
            ("Left", "translateZ", -1.0),
        ):
            scene = Scene()
            model = self.use(scene)
            self.step(model)
            for tick in range(1, 6):
                self.robot.advance(ahead=1.0, left=0.0, turn=0.0, elapsed=0.02)
                # As much as the robot has moved its own by then, in metres, under its own names.
                own = {name: 0.0024 * tick for name in ("body_x", "body_y", "body_z")}
                message = self.robot.message()
                walk = gait.decode_gait(json.dumps({**message, **own}))
                self.assertEqual(walk, gait.decode_gait(json.dumps(message)))
                self.assertEqual(model.move(LAYOUT, {button: 1.0}, 0.02), [])
                self.assertEqual(model.follow(self.follower, walk, 0.02), [])
            for attribute, value in scene.pushed.items():
                expected = way * 5 * 0.24 if attribute.endswith("." + channel) else 0.0
                self.assertAlmostEqual(value, expected, msg="%s, %s" % (button, attribute))
            self.assertGreater(scene.walk[".translateX"], 0.0, "it walks meanwhile")

    def test_one_foot_moves_one_leg(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            for position, leg in names.items():
                scene = Scene(names)
                model = self.use(scene)
                self.step(model)
                message = self.robot.message()
                x, y, _ = message["feet"][position]
                message["feet"][position] = [x, y, 0.03]
                message.update(walking=True, seq=message["seq"] + 1)
                walk = gait.decode_gait(json.dumps(message))
                model.follow(self.follower, walk, 0.02)
                moved = {c for c, values in scene.controls.items() if max(map(abs, values)) > 0.1}
                self.assertEqual(moved, {leg + "_ik_tip_ctrl"})
                self.assertAlmostEqual(scene.foot(position)[1], 3.0)

    def refused(self, scene, *words):
        model = self.use(scene)
        with self.assertRaises(core.LinkError) as caught:
            self.step(model)
        for word in words:
            self.assertIn(word, str(caught.exception))
        self.assertTrue(all(value == [0.0] * 3 for value in scene.controls.values()))
        self.assertEqual(set(scene.walk.values()), {0.0})

    def test_a_turned_or_mirrored_rig_is_refused_and_nothing_moves(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            self.refused(Scene(names, under_body=180.0), "turned, mirrored or misnamed")
            self.refused(Scene(names, mirror=True), "turned, mirrored or misnamed")
            self.refused(Scene(names, under_body=90.0), "no leg where the front left one")

    def test_feet_that_do_not_rest_with_their_coxae_are_refused(self):
        self.refused(Scene(base=180.0), "rests at")

    def test_a_scene_with_other_names_says_what_it_has(self):
        names = dict(core.LEG_NAMES, L_mid="Arm")
        self.refused(Scene(names), "L_Mid_Leg_coxa_FS_jnt is not in this scene", "Arm_coxa_FS_jnt")

    def test_a_pose_at_rest_is_the_rest_of_every_mapping_in_both_scenes(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            model = self.use(Scene(names))
            for file in (core.TEST_FILE, core.WORKED_OUT_FILE):
                mapping = core.fit_legs(
                    core.load_json(os.path.join(HERE, file)), model.read_leg_places()
                )
                for motor, angle in model.read_pose(mapping).items():
                    self.assertAlmostEqual(angle, 90.0, places=2, msg=motor)


if __name__ == "__main__":
    unittest.main()

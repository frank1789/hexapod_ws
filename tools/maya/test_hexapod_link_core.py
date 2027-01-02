# -*- coding: utf-8 -*-
"""Unit tests for hexapod_link_core. Run: python -m unittest -v test_hexapod_link_core"""

import itertools
import json
import math
import os
import tempfile
import unittest

import fake_joypad
import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))


def joypad(**changes):
    message = {
        "schema": 1,
        "type": "joypad",
        "seq": 42,
        "sticks": {"L3": [0.0, 0.0], "R3": [0.0, 0.0]},
        "triggers": {"L2": 0.0, "R2": 0.0},
        "buttons": {name: 0 for name in core.BUTTONS},
        "tilt": {"known": False, "roll": 0.0, "pitch": 0.0},
    }
    message.update(changes)
    return message


def complete_mapping():
    return {
        motor: {
            "attribute": "%s_FS_jnt.rotateZ" % motor,
            "sign": 1,
            "rig_reference": 0.0,
            "servo_reference": 90.0,
        }
        for motor in core.MOTORS
    }


class DecodeJoypad(unittest.TestCase):
    def test_valid_message(self):
        state = core.decode_joypad(json.dumps(joypad(sticks={"L3": [0.5, -1.0], "R3": [0, 0]})))
        self.assertEqual(state["seq"], 42)
        self.assertEqual(state["sticks"]["L3"], (0.5, -1.0))
        self.assertEqual(state["buttons"]["Cross"], 0)

    def test_bytes_and_y_sign(self):
        raw = json.dumps(joypad(sticks={"L3": [0.2, 0.4], "R3": [0, 0]})).encode()
        self.assertEqual(core.decode_joypad(raw, y_sign=-1)["sticks"]["L3"], (0.2, -0.4))

    def test_missing_button_is_not_pressed(self):
        state = core.decode_joypad(json.dumps(joypad(buttons={"Cross": 1})))
        self.assertEqual((state["buttons"]["Cross"], state["buttons"]["Start"]), (1, 0))

    def test_malformed(self):
        bad = [
            b"",
            b"not json",
            b"[1, 2]",
            b"\xff\xfe",
            "null",
            '{"schema": 1',
            json.dumps(joypad(schema=2)),
            json.dumps(joypad(schema="1")),
            json.dumps(joypad(schema=True)),
            json.dumps(joypad(type="pose")),
            json.dumps(joypad(sticks={"L3": [0, 0]})),
            json.dumps(joypad(sticks={"L3": [0, 0, 0], "R3": [0, 0]})),
            json.dumps(joypad(sticks={"L3": ["a", 0], "R3": [0, 0]})),
            json.dumps(joypad(sticks={"L3": [1.5, 0], "R3": [0, 0]})),
            json.dumps(joypad(sticks=[0, 0])),
            json.dumps(joypad(triggers={"L2": 0.0})),
            json.dumps(joypad(triggers={"L2": -0.1, "R2": 0})),
            json.dumps(joypad(triggers={"L2": 2, "R2": 0})),
            json.dumps(joypad(buttons={"Cross": 2})),
            json.dumps(joypad(buttons={"Cross": "1"})),
            json.dumps(joypad(seq="x")),
            json.dumps(joypad(tilt=None)),
            json.dumps(joypad(tilt=[0.1, 0.2])),
            json.dumps(joypad(tilt={"roll": 0.1, "pitch": 0.2})),
            json.dumps(joypad(tilt={"known": 1, "roll": 0.1, "pitch": 0.2})),
            json.dumps(joypad(tilt={"known": True, "roll": 0.1})),
            json.dumps(joypad(tilt={"known": True, "roll": float("nan"), "pitch": 0.2})),
            json.dumps(joypad(tilt={"known": True, "roll": "0.1", "pitch": 0.2})),
        ]
        for payload in bad:
            with self.assertRaises(core.LinkError, msg=repr(payload)):
                core.decode_joypad(payload)

    def test_nan_and_infinity(self):
        for token in ("NaN", "Infinity", "-Infinity"):
            payload = json.dumps(joypad()).replace('"L3": [0.0, 0.0]', '"L3": [%s, 0.0]' % token)
            self.assertIn(token, payload)
            with self.assertRaises(core.LinkError):
                core.decode_joypad(payload)

    def test_the_tilt_is_kept_in_radians_and_y_sign_leaves_it_alone(self):
        raw = json.dumps(joypad(tilt={"known": True, "roll": 0.1, "pitch": -0.05}))
        for y_sign in (1, -1):
            self.assertEqual(core.decode_joypad(raw, y_sign)["tilt"], (True, True, 0.1, -0.05))

    def test_a_tilt_that_is_not_known_keeps_no_angle(self):
        raw = json.dumps(joypad(tilt={"known": False, "roll": 0.3, "pitch": 0.3}))
        self.assertEqual(core.decode_joypad(raw)["tilt"], (True, False, 0.0, 0.0))

    def test_a_bridge_from_before_the_tilt_is_still_understood(self):
        message = joypad(buttons={"Cross": 1})
        del message["tilt"]
        state = core.decode_joypad(json.dumps(message))
        self.assertEqual(state["buttons"]["Cross"], 1)
        self.assertEqual(state["tilt"], (False, False, 0.0, 0.0))

    def test_the_simulator_sends_the_tilt_as_the_bridge_does(self):
        self.assertEqual(json.loads(fake_joypad.message(42)), joypad())
        sent = core.decode_joypad(fake_joypad.message(1, tilt=(0.1, 0.2)))
        self.assertEqual(sent["tilt"], (True, True, 0.1, 0.2))

    def test_bad_y_sign(self):
        with self.assertRaises(core.LinkError):
            core.decode_joypad(json.dumps(joypad()), y_sign=0)


class Buttons(unittest.TestCase):
    def test_every_button_the_bridge_sends_is_known(self):
        # L2 and R2 are not here: they arrive as triggers.
        self.assertEqual(
            set(core.BUTTONS),
            set("Cross Circle Triangle Square L1 R1 L3 R3 Select Start Playstation".split())
            | set("Up Down Left Right".split()),
        )

    def test_a_stick_pressed_in_is_not_a_stick_that_leans(self):
        inputs = core.joypad_inputs(core.decode_joypad(json.dumps(joypad(buttons={"L3": 1}))))
        self.assertEqual((inputs["L3"], inputs["L3.x"], inputs["L3.y"]), (1.0, 0.0, 0.0))
        self.assertEqual(inputs["R3"], 0.0)

    def test_the_simulator_sends_the_same_buttons(self):
        self.assertEqual(fake_joypad.BUTTONS, core.BUTTONS)


class DeadZone(unittest.TestCase):
    def test_inside_is_zero(self):
        self.assertEqual(core.apply_dead_zone(0.2, 0.1), (0.0, 0.0))
        self.assertEqual(core.apply_dead_zone(0.0, 0.0), (0.0, 0.0))

    def test_rim_is_one_and_direction_kept(self):
        x, y = core.apply_dead_zone(1.0, 0.0)
        self.assertAlmostEqual(x, 1.0)
        x, y = core.apply_dead_zone(0.5, 0.5)
        self.assertAlmostEqual(x, y)
        self.assertAlmostEqual(math.hypot(x, y), (math.hypot(0.5, 0.5) - 0.25) / 0.75)

    def test_corner_does_not_exceed_one(self):
        self.assertLessEqual(math.hypot(*core.apply_dead_zone(1.0, 1.0)), 1.0 + 1e-9)


class StickCurve(unittest.TestCase):
    """How far the stick leans is the multiplier of the speed, from 0 to 1."""

    @staticmethod
    def multiplier(lean, curve=2.0, angle=0.0):
        x, y = lean * math.cos(angle), lean * math.sin(angle)
        return math.hypot(*core.apply_dead_zone(x, y, 0.25, curve))

    def test_almost_nothing_just_past_the_dead_zone(self):
        self.assertGreater(self.multiplier(0.30), 0.0)
        self.assertLess(self.multiplier(0.30), 0.01)

    def test_a_quarter_half_way_and_one_at_the_rim(self):
        self.assertAlmostEqual(self.multiplier(0.625), 0.25)
        self.assertAlmostEqual(self.multiplier(1.0), 1.0)

    def test_never_falls_as_the_stick_leans_further(self):
        values = [round(self.multiplier(lean / 100), 12) for lean in range(0, 142)]
        self.assertEqual(values, sorted(values))
        self.assertEqual(values[-1], 1.0)

    def test_same_in_every_direction_and_direction_kept(self):
        for angle in (0.3, 1.0, 2.5, -2.0):
            self.assertAlmostEqual(self.multiplier(0.7, angle=angle), self.multiplier(0.7))
            x, y = core.apply_dead_zone(0.7 * math.cos(angle), 0.7 * math.sin(angle), 0.25, 2.0)
            self.assertAlmostEqual(math.atan2(y, x), angle)

    def test_the_shipped_settings_reach_the_rig(self):
        config = core.load_json(os.path.join(HERE, "link_config.json"))
        curve = core.stick_curve(config)
        state = core.decode_joypad(json.dumps(joypad(sticks={"L3": [0.0, 0.625], "R3": [0, 0]})))
        inputs = core.joypad_inputs(state, config["dead_zone"], curve)
        self.assertAlmostEqual(inputs["L3.y"], 0.25)

    def test_triggers_are_left_alone(self):
        state = core.decode_joypad(json.dumps(joypad(triggers={"L2": 0.5, "R2": 0.0})))
        self.assertAlmostEqual(core.joypad_inputs(state, 0.25, 2.0)["L2"], 0.5)

    def test_unusable_curves_are_refused(self):
        self.assertEqual(core.stick_curve({"stick_curve": 1}), 1.0)
        for value in (0, 0.5, -2, 6, "2", None, True, float("nan")):
            with self.assertRaises(core.LinkError):
                core.stick_curve({"stick_curve": value})

    def test_settings_from_before_the_curve_get_it_too(self):
        self.assertEqual(core.stick_curve({}), 2.0)


class Layout(unittest.TestCase):
    LAYOUT = {
        "axes": [
            {"attribute": "Body.tx", "terms": {"L3.y": 1.0}, "rate": 4.0, "min": -3, "max": 3},
            {
                "attribute": "Body.ty",
                "terms": {"R2": 1.0, "L2": -1.0},
                "rate": 2.0,
                "min": -1,
                "max": 1,
            },
        ],
    }

    def inputs(self, **sticks):
        return core.joypad_inputs(core.decode_joypad(json.dumps(joypad(**sticks))))

    def test_shipped_layout_is_valid(self):
        config = core.load_json(os.path.join(HERE, "link_config.json"))
        self.assertEqual(core.validate_layout(config["layout"]), [])

    def test_shipped_stick_directions(self):
        # Both axes of L3 were reversed until the owner tried it with the real controller.
        config = core.load_json(os.path.join(HERE, "link_config.json"))
        body = {axis["attribute"]: 0.0 for axis in config["layout"]["axes"]}
        for sticks, control, sign in (
            ({"L3": [0, 0], "R3": [0, 1]}, "rotateZ", 1),
            ({"L3": [0, 0], "R3": [1, 0]}, "rotateX", -1),
        ):
            moved = core.integrate(config["layout"], self.inputs(sticks=sticks), body, 0.05)
            self.assertEqual(list(moved), ["Body_01_ctrl." + control])
            self.assertGreater(sign * moved["Body_01_ctrl." + control], 0.0)
        for button, sign in (("L1", 1), ("R1", -1)):
            moved = core.integrate(config["layout"], self.inputs(buttons={button: 1}), body, 0.05)
            self.assertEqual(list(moved), ["Body_01_ctrl.rotateY"])
            self.assertGreater(sign * moved["Body_01_ctrl.rotateY"], 0.0)

    def test_the_arrows_move_the_body_and_the_walking_inputs_do_not(self):
        layout = core.load_json(os.path.join(HERE, "link_config.json"))["layout"]
        current = {axis["attribute"]: 0.0 for axis in layout["axes"]}
        for inputs, attribute, sign in (
            ({"Up": 1.0}, "translateX", 1),
            ({"Down": 1.0}, "translateX", -1),
            ({"Right": 1.0}, "translateZ", 1),
            ({"Left": 1.0}, "translateZ", -1),
        ):
            changed = core.integrate(layout, inputs, current, 0.1)
            self.assertEqual(list(changed), ["Body_01_ctrl." + attribute])
            self.assertGreater(changed["Body_01_ctrl." + attribute] * sign, 0.0)
        for name in ("L3.x", "L3.y", "Square", "Circle"):
            self.assertEqual(core.integrate(layout, {name: 1.0}, current, 0.1), {}, name)

    def test_the_stick_that_walks_the_robot_is_refused(self):
        for name in ("L3.x", "L3.y"):
            axis = {"attribute": "a_ctrl.b", "terms": {name: 1}, "rate": 1, "min": 0, "max": 1}
            problems = core.validate_layout({"axes": [axis]})
            self.assertEqual(len(problems), 1, problems)
            self.assertIn(name + " is reserved for walking", problems[0])

    def test_buttons_of_the_raspberry_pi_are_refused(self):
        for button in ("Playstation", "Start", "L3", "Square", "Circle", "Triangle"):
            layout = {
                "axes": [{"attribute": "a.b", "terms": {button: 1}, "rate": 1, "min": 0, "max": 1}]
            }
            self.assertTrue(any(button in p for p in core.validate_layout(layout)))
            self.assertTrue(
                any(
                    "tilt_button: %s is reserved" % button in p
                    for p in core.validate_layout(
                        {"axes": self.LAYOUT["axes"], "tilt_button": button}
                    )
                )
            )

    def test_a_tilt_that_makes_no_sense_is_refused(self):
        def problems(tilt, button="Select"):
            axis = {"attribute": "a_ctrl.b", "terms": {"R3.x": 1}, "rate": 1, "min": 0, "max": 1}
            axis = dict(axis, tilt=tilt) if tilt is not ... else axis
            return core.validate_layout({"axes": [axis], "tilt_button": button})

        self.assertEqual(problems({"roll": 1.0}), [])
        for tilt in (None, {}, [1.0], {"yaw": 1.0}, {"roll": "1"}, {"roll": True}, ...):
            self.assertEqual(len(problems(tilt)), 1, tilt)
        self.assertIn("unknown button", problems({"roll": 1.0}, "Cross.x")[0])

    def test_the_settings_from_before_the_tilt_are_refused_with_what_to_do(self):
        problems = core.validate_layout({"axes": self.LAYOUT["axes"], "reset_button": None})
        problems = [p for p in problems if "reset_button" in p]
        self.assertEqual(len(problems), 1)
        self.assertIn("link_config.json that comes with this panel", problems[0])

    def test_unknown_input_and_empty(self):
        layout = {
            "axes": [{"attribute": "a.b", "terms": {"L4.x": 1}, "rate": 1, "min": 0, "max": 1}]
        }
        self.assertTrue(core.validate_layout(layout))
        self.assertTrue(core.validate_layout({}))

    def test_scales_with_time_not_message_count(self):
        inputs = self.inputs(sticks={"L3": [0.0, 1.0], "R3": [0, 0]})
        once = core.integrate(self.LAYOUT, inputs, {"Body.tx": 0.0, "Body.ty": 0.0}, 0.05)
        value = 0.0
        for _ in range(5):
            value = core.integrate(self.LAYOUT, inputs, {"Body.tx": value, "Body.ty": 0.0}, 0.01)[
                "Body.tx"
            ]
        self.assertAlmostEqual(once["Body.tx"], 0.2)
        self.assertAlmostEqual(value, 0.2)

    def test_rig_speed_scales_the_movement_but_not_the_limits_or_the_reset(self):
        inputs = self.inputs(sticks={"L3": [0.0, 1.0], "R3": [0, 0]})
        rest = {"Body.tx": 0.0, "Body.ty": 0.0}
        for speed, expected in ((0.5, 0.1), (1.0, 0.2), (2.0, 0.4)):
            out = core.integrate(self.LAYOUT, inputs, rest, 0.05, speed)
            self.assertAlmostEqual(out["Body.tx"], expected)
        near = {"Body.tx": 2.95, "Body.ty": 0.0}
        self.assertEqual(core.integrate(self.LAYOUT, inputs, near, 0.05, 2.0)["Body.tx"], 3)
        reset = self.inputs(buttons={"Triangle": 1})
        out = core.integrate(self.LAYOUT, reset, {"Body.tx": 2.0, "Body.ty": 0.0}, 0.01, 0.1)
        self.assertEqual(out["Body.tx"], 0.0)

    def test_triangle_alone_recentres_the_body(self):
        # On the Raspberry Pi it also brings the walk to rest.
        layout = core.load_json(os.path.join(HERE, "link_config.json"))["layout"]
        away = {axis["attribute"]: 1.0 for axis in layout["axes"]}
        centred = {name: 0.0 for name in away}
        inputs = self.inputs(buttons={"Triangle": 1, "R2": 1}, triggers={"L2": 0.0, "R2": 1.0})
        self.assertEqual(core.integrate(layout, inputs, away, 0.05), centred)
        self.assertEqual(core.integrate(layout, inputs, away, 0.05, leaning=True), centred)
        for button in set(core.BUTTONS) - {"Triangle", "L1", "R1", "Up", "Down", "Left", "Right"}:
            inputs = self.inputs(buttons={button: 1})
            self.assertEqual(core.integrate(layout, inputs, away, 0.05), {}, button)

    def test_centred_stick_changes_nothing(self):
        inputs = self.inputs(sticks={"L3": [0.1, 0.2], "R3": [0, 0]})
        self.assertEqual(
            core.integrate(self.LAYOUT, inputs, {"Body.tx": 1.0, "Body.ty": 0.0}, 0.05), {}
        )

    def test_limits_and_long_step(self):
        inputs = self.inputs(sticks={"L3": [0.0, 1.0], "R3": [0, 0]})
        out = core.integrate(self.LAYOUT, inputs, {"Body.tx": 2.95, "Body.ty": 0.0}, 0.05)
        self.assertEqual(out["Body.tx"], 3)
        out = core.integrate(self.LAYOUT, inputs, {"Body.tx": 0.0, "Body.ty": 0.0}, 30.0)
        self.assertAlmostEqual(out["Body.tx"], 4.0 * core.MAX_STEP_SECONDS)

    def test_triggers_oppose_and_reset(self):
        inputs = self.inputs(triggers={"L2": 1.0, "R2": 0.0})
        out = core.integrate(self.LAYOUT, inputs, {"Body.tx": 0.0, "Body.ty": 0.0}, 0.1)
        self.assertAlmostEqual(out["Body.ty"], -0.2)
        inputs = self.inputs(buttons={"Triangle": 1})
        out = core.integrate(self.LAYOUT, inputs, {"Body.tx": 2.0, "Body.ty": -0.5}, 0.01)
        self.assertEqual(out, {"Body.tx": 0.0, "Body.ty": 0.0})


class Tilt(unittest.TestCase):
    """The rules of TiltMode and BodyMoves in hexapod_gait, on the shipped settings."""

    ROLL, PITCH = "Body_01_ctrl.rotateX", "Body_01_ctrl.rotateZ"
    HEIGHT = "Body_01_ctrl.translateY"

    def setUp(self):
        self.layout = core.load_json(os.path.join(HERE, "link_config.json"))["layout"]
        self.body = {axis["attribute"]: 0.0 for axis in self.layout["axes"]}
        self.mode = core.TiltMode()
        self.news = []
        self.tick()  # Select is seen up first: only then is it a press

    def tick(self, *pressed, tilt=(0.0, 0.0), sent=True, seconds=0.02, speed=1.0, **message):
        """One tick of the panel with every leg in reach. :param tilt: degrees, None if unknown"""
        buttons = {name: int(name in pressed) for name in core.BUTTONS}
        known = {"known": tilt is not None, "roll": 0.0, "pitch": 0.0}
        if tilt is not None:
            known.update(roll=math.radians(tilt[0]), pitch=math.radians(tilt[1]))
        message = joypad(buttons=buttons, tilt=known, **message)
        if not sent:
            del message["tilt"]
        state = core.decode_joypad(json.dumps(message))
        self.mode.update(self.layout, state)
        self.move(core.joypad_inputs(state), seconds, speed)

    def silent(self, seconds=0.02):
        self.mode.forget()
        self.move({}, seconds, 1.0)

    def move(self, inputs, seconds, speed):
        self.news += filter(None, [self.mode.take_news()])
        leaning = self.mode.begin(self.layout, inputs, self.body)
        self.body.update(
            core.integrate(self.layout, inputs, self.body, seconds, speed, leaning=leaning)
        )
        if leaning:
            tries = self.mode.leans(self.layout, self.body, seconds, speed)
            self.body.update(tries[0] if tries else {})
            self.mode.arrived(self.body, seconds)

    def settle(self, **held):
        for _ in range(30):  # 0.6 s: 10 degrees take 0.22
            self.tick(**held)

    def leans(self, roll, pitch):
        """Whether the rig has this roll and this pitch of the body, in degrees."""
        self.assertAlmostEqual(self.body[self.ROLL], roll, places=6)
        self.assertAlmostEqual(self.body[self.PITCH], -pitch, places=6)

    def test_select_switches_it_on_and_off(self):
        self.settle(tilt=(5.0, 3.0))
        self.leans(0.0, 0.0)
        self.tick("Select", tilt=(5.0, 3.0))
        self.assertTrue(self.mode.on)
        for _ in range(30):  # held down, it is one press
            self.tick("Select", tilt=(5.0, 3.0))
        self.leans(5.0, 3.0)
        self.settle(tilt=(-2.0, 4.0))
        self.leans(-2.0, 4.0)
        self.tick("Select", tilt=(-2.0, 4.0))
        self.assertFalse(self.mode.on)
        self.settle(tilt=(-2.0, 4.0))
        self.leans(0.0, 0.0)
        self.assertEqual(
            self.news,
            [
                "The body follows the tilt of the joypad",
                "The body no longer follows the tilt of the joypad: Select",
            ],
        )

    def test_the_rig_leans_with_the_signs_of_the_robot(self):
        """The left of the rig is -Z and ahead is +X: turned about X by a positive angle the left
        side goes up, as with a positive roll; about Z the front goes up, which is a pitch below 0.
        """
        self.tick("Select", tilt=(5.0, 5.0))
        self.settle(tilt=(5.0, 5.0))
        roll, pitch = (math.radians(self.body[a]) for a in (self.ROLL, self.PITCH))
        left, front = -math.sin(roll) * -1.0, math.sin(pitch) * 1.0
        self.assertGreater(left, 0.0)
        self.assertLess(front, 0.0)

    def test_it_leans_at_the_speed_of_r3_and_no_further_than_it(self):
        self.tick("Select", tilt=(40.0, -40.0))
        self.leans(0.9, -0.9)  # 45 degrees a second for 0.02 s
        self.tick(tilt=(40.0, -40.0), speed=0.5)
        self.leans(1.35, -1.35)
        self.tick(tilt=(40.0, -40.0), seconds=30.0)
        self.leans(5.85, -5.85)  # a stall counts as 0.1 s
        self.settle(tilt=(40.0, -40.0))
        self.leans(10.0, -10.0)
        self.tick("Select", tilt=(40.0, -40.0))
        self.leans(9.1, -9.1)  # the way back is no jump either

    def test_it_goes_back_to_where_r3_had_the_body(self):
        self.tick(sticks={"L3": [0, 0], "R3": [1.0, 0.0]}, seconds=0.1)
        self.leans(-4.5, 0.0)
        for end in (
            lambda: self.tick("Select", tilt=(8.0, 2.0)),
            lambda: self.tick("Playstation", tilt=(8.0, 2.0)),
            lambda: self.tick(tilt=None),
            lambda: self.tick(sent=False),
            self.silent,
        ):
            self.tick("Select", tilt=(8.0, 2.0))
            self.settle(tilt=(8.0, 2.0))
            self.leans(8.0, 2.0)
            end()
            self.assertFalse(self.mode.on)
            self.assertTrue(self.mode.leaning)
            self.settle(tilt=(8.0, 2.0))
            self.assertFalse(self.mode.leaning)
            self.leans(-4.5, 0.0)

    def test_r3_tilts_nothing_while_it_follows_and_takes_over_on_the_way_back(self):
        pushed = {"L3": [0, 0], "R3": [0.0, 1.0]}
        self.tick("Select", tilt=(8.0, 2.0))
        self.settle(tilt=(8.0, 2.0), sticks=pushed)
        self.leans(8.0, 2.0)
        self.tick("Select", tilt=(8.0, 2.0), sticks=pushed)
        self.assertFalse(self.mode.leaning)
        self.leans(8.0, 1.1)
        self.settle(tilt=(8.0, 2.0))
        self.leans(8.0, 1.1)  # kept where R3 let it go

    def test_the_other_moves_go_on_beside_it(self):
        self.tick("Select", tilt=(8.0, 2.0))
        self.settle(tilt=(8.0, 2.0), triggers={"L2": 0.0, "R2": 0.5})
        self.leans(8.0, 2.0)
        self.assertAlmostEqual(self.body[self.HEIGHT], 30 * 0.02 * 4.5)

    def test_triangle_ends_it_and_recentres_at_once(self):
        self.tick(sticks={"L3": [0, 0], "R3": [1.0, 0.0]}, seconds=0.1)  # not where it goes back to
        self.tick("Select", tilt=(8.0, 2.0))
        self.settle(tilt=(8.0, 2.0))
        self.tick("Triangle", tilt=(8.0, 2.0))
        self.leans(0.0, 0.0)
        self.assertFalse(self.mode.leaning)
        self.settle(tilt=(8.0, 2.0))
        self.leans(0.0, 0.0)

    def test_triangle_and_playstation_win_over_select(self):
        for button in ("Triangle", "Playstation"):
            self.tick("Select", button, tilt=(8.0, 2.0))
            self.assertFalse(self.mode.on, button)
            self.tick("Select", tilt=(8.0, 2.0))
            self.assertFalse(self.mode.on, "that press is over")
            self.tick()

    def test_without_a_tilt_select_does_nothing_and_says_why(self):
        self.tick("Select", tilt=None)
        self.tick(tilt=(5.0, 0.0))
        self.tick("Select", sent=False)
        self.assertFalse(self.mode.on)
        self.assertEqual(len(self.news), 2)
        self.assertIn("the motion sensor of the joypad says nothing", self.news[0])
        self.assertIn("the robot does not send the tilt", self.news[1])
        self.settle(tilt=(5.0, 0.0))
        self.leans(0.0, 0.0)  # a tilt that comes later does not switch it on

    def test_only_a_new_press_brings_it_back(self):
        self.tick("Select", tilt=(8.0, 2.0))
        self.silent()
        self.tick("Select", tilt=(8.0, 2.0))  # held through the silence, or so it may be
        self.assertFalse(self.mode.on)
        self.tick(tilt=(8.0, 2.0))
        self.assertFalse(self.mode.on)
        self.silent()
        self.tick("Select", tilt=(8.0, 2.0))  # nobody saw it go down
        self.assertFalse(self.mode.on)
        self.tick(tilt=(8.0, 2.0))
        self.tick("Select", tilt=(8.0, 2.0))
        self.assertTrue(self.mode.on)

    def test_a_reset_leaves_the_body_where_it_is(self):
        self.tick("Select", tilt=(8.0, 2.0))
        self.settle(tilt=(8.0, 2.0))
        self.mode.reset()
        self.assertFalse(self.mode.leaning)
        self.settle(tilt=(8.0, 2.0))
        self.leans(8.0, 2.0)

    def test_settings_without_a_button_have_no_tilt(self):
        del self.layout["tilt_button"]
        self.tick("Select", tilt=(8.0, 2.0))
        self.assertFalse(self.mode.leaning)

    def test_what_to_try_when_a_leg_does_not_reach(self):
        self.tick("Select", tilt=(8.0, 2.0))
        both, *alone = self.mode.leans(self.layout, self.body, 0.02)
        self.assertEqual(set(both), {self.ROLL, self.PITCH})
        self.assertEqual(alone, [{name: value} for name, value in both.items()])
        self.settle(tilt=(8.0, 2.0))
        self.assertEqual(self.mode.leans(self.layout, self.body, 0.02), [])


class Reach(unittest.TestCase):
    def test_a_foot_on_its_target_is_fine(self):
        self.assertEqual(core.legs_out_of_reach({"a": 0.0}, {"a": 0.0001}), [])

    def test_names_only_the_legs_that_came_off(self):
        self.assertEqual(
            core.legs_out_of_reach({"a": 0, "b": 0, "c": 0}, {"a": 0.2, "b": 0.01, "c": 0.06}),
            ["a", "c"],
        )

    def test_a_leg_already_off_may_come_back_but_not_go_further(self):
        self.assertEqual(core.legs_out_of_reach({"a": 1.0}, {"a": 0.8}), [])
        self.assertEqual(core.legs_out_of_reach({"a": 1.0}, {"a": 1.1}), ["a"])


class Mapping(unittest.TestCase):
    def test_every_file_gives_a_motor_the_same_leg(self):
        # A, B, C are front, middle and back, and ahead is +X as in the walk. That the real
        # motors A are at that end is open: see TODO.md.
        for name in (core.MEASURED_FILE, core.TEST_FILE, core.WORKED_OUT_FILE):
            mapping = core.load_json(os.path.join(HERE, name))
            for motor in core.MOTORS:
                position = motor[0] + {"A": "_front", "B": "_mid", "C": "_back"}[motor[-1]]
                entry = mapping[motor]
                self.assertEqual(
                    entry["attribute"].split("_%s_FS" % motor[2:-1])[0],
                    core.LEG_NAMES[position],
                    (name, motor),
                )
                if "_coxa" in motor:
                    self.assertEqual(tuple(entry["place"]), core.LEG_PLACES[position], name)

    def test_nothing_is_measured_yet(self):
        mapping = core.load_json(os.path.join(HERE, core.MEASURED_FILE))
        for motor in core.MOTORS:
            for field in ("sign", "rig_reference", "servo_reference"):
                self.assertIsNone(mapping[motor][field], motor)

    def test_the_rest_the_calibration_uses_is_that_of_the_export(self):
        test, worked_out = (
            core.load_json(os.path.join(HERE, name))
            for name in (core.TEST_FILE, core.WORKED_OUT_FILE)
        )
        for motor in core.MOTORS:
            self.assertEqual(
                test[motor]["rig_reference"], worked_out[motor]["rig_reference"], motor
            )

    def rig(self, mapping, value=0.0):
        return {entry["attribute"]: value for entry in mapping.values()}

    def test_eighteen_motors(self):
        self.assertEqual(len(core.MOTORS), 18)
        self.assertIn("L_coxaA", core.MOTORS)
        self.assertIn("R_tibiaC", core.MOTORS)

    def test_people_see_the_names_of_the_rig(self):
        mapping = core.load_json(os.path.join(HERE, "rig_mapping.test.json"))
        self.assertEqual(core.rig_name(mapping, "L_tibiaA"), "L_Front_Leg_tibia_FS_jnt")
        self.assertEqual(len({core.rig_name(mapping, motor) for motor in core.MOTORS}), 18)
        rig = {
            mapping[motor]["attribute"]: mapping[motor]["rig_reference"] for motor in core.MOTORS
        }
        self.assertEqual(set(core.build_pose(mapping, rig).values()), {90.0})
        rig["L_Front_Leg_tibia_FS_jnt.rotateZ"] = 0.0  # 93.68 from its rest
        with self.assertRaises(core.LinkError) as caught:
            core.build_pose(mapping, rig)
        self.assertIn("L_Front_Leg_tibia_FS_jnt", str(caught.exception))
        self.assertNotIn("L_tibiaA", str(caught.exception))

    def test_a_motor_without_a_joint_keeps_its_own_name(self):
        for mapping in ({}, {"L_coxaA": None}, {"L_coxaA": {"attribute": None}}, None):
            self.assertEqual(core.rig_name(mapping, "L_coxaA"), "L_coxaA")

    def test_only_fs_joints_are_read(self):
        for attribute in ("L_Front_Leg_tibia_jnt.rotateZ", "L_Front_Leg_tibia_FS_jnt.rotateX"):
            mapping = complete_mapping()
            mapping["L_tibiaA"]["attribute"] = attribute
            self.assertEqual([motor for motor, _ in core.validate_mapping(mapping)], ["L_tibiaA"])

    def test_only_controls_are_written(self):
        axis = {"terms": {"R3.x": 1.0}, "rate": 1.0, "min": -1.0, "max": 1.0}
        self.assertEqual(
            core.validate_layout({"axes": [dict(axis, attribute="Body_01_ctrl.translateX")]}), []
        )
        self.assertTrue(
            core.validate_layout({"axes": [dict(axis, attribute="L_Mid_Leg_coxa_FS_jnt.rotateY")]})
        )

    def test_hinge_angle_all_the_way_round(self):
        for degrees in range(-179, 180):
            c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
            for scale in (1.0, 2.0):
                c2, s2 = c * scale, s * scale
                about_y = [c2, 0, -s2, 0, 0, scale, 0, 0, s2, 0, c2, 0, 5, 6, 7, 1]
                about_z = [c2, s2, 0, 0, -s2, c2, 0, 0, 0, 0, scale, 0, 5, 6, 7, 1]
                self.assertAlmostEqual(core.hinge_angle(about_y, "rotateY"), degrees, places=6)
                self.assertAlmostEqual(core.hinge_angle(about_z, "rotateZ"), degrees, places=6)
            if abs(degrees) > 1:  # the wrong axis is refused, not read as something else
                self.assertRaises(core.LinkError, core.hinge_angle, about_y, "rotateZ")

    def test_240_and_minus_120_are_the_same_angle(self):
        entry = {"sign": -1, "rig_reference": 240.0, "servo_reference": 90.0}
        self.assertAlmostEqual(core.rig_to_servo(entry, -120.0), 90.0)
        self.assertAlmostEqual(core.rig_to_servo(entry, -110.0), 80.0)

    def test_formula(self):
        entry = {"sign": -1, "rig_reference": 10.0, "servo_reference": 90.0}
        self.assertAlmostEqual(core.rig_to_servo(entry, 25.0), 75.0)

    def test_complete_mapping_builds_all(self):
        mapping = complete_mapping()
        pose = core.build_pose(mapping, self.rig(mapping, 12.5))
        self.assertEqual(sorted(pose), sorted(core.MOTORS))
        self.assertAlmostEqual(pose["L_coxaA"], 102.5)

    def test_real_mapping_is_refused(self):
        mapping = core.load_json(os.path.join(HERE, "rig_mapping.json"))
        self.assertEqual(sorted(k for k in mapping if not k.startswith("_")), sorted(core.MOTORS))
        self.assertTrue(core.validate_mapping(mapping))
        with self.assertRaises(core.LinkError) as caught:
            core.build_pose(mapping, {})
        self.assertIn(caught.exception.joint, core.MOTORS)

    def test_test_mapping_is_complete(self):
        mapping = core.load_json(os.path.join(HERE, "rig_mapping.test.json"))
        self.assertEqual(core.validate_mapping(mapping), [])

    def test_null_field_names_the_motor(self):
        for field in ("sign", "rig_reference", "servo_reference"):
            mapping = complete_mapping()
            mapping["R_femurB"][field] = None
            with self.assertRaises(core.LinkError) as caught:
                core.build_pose(mapping, self.rig(mapping))
            self.assertEqual(caught.exception.joint, "R_femurB")

    def test_missing_motor_bad_sign_and_extra_name(self):
        mapping = complete_mapping()
        del mapping["L_tibiaC"]
        self.assertEqual(core.validate_mapping(mapping)[0][0], "L_tibiaC")
        mapping = complete_mapping()
        mapping["L_coxaA"]["sign"] = 2
        self.assertTrue(core.validate_mapping(mapping))
        mapping = complete_mapping()
        mapping["L_coxaD"] = dict(mapping["L_coxaA"])
        self.assertEqual(core.validate_mapping(mapping)[0][0], "L_coxaD")

    def test_out_of_range_is_refused_not_clamped(self):
        mapping = complete_mapping()
        for rig_value in (90.01, -90.01, 179.0):
            rig = self.rig(mapping)
            rig[mapping["L_femurA"]["attribute"]] = rig_value
            with self.assertRaises(core.LinkError) as caught:
                core.build_pose(mapping, rig)
            self.assertEqual(caught.exception.joint, "L_femurA")
        rig = self.rig(mapping)
        rig[mapping["L_femurA"]["attribute"]] = 90.0
        self.assertEqual(core.build_pose(mapping, rig)["L_femurA"], 180.0)

    def test_nan_and_missing_rig_value(self):
        mapping = complete_mapping()
        for bad in (float("nan"), float("inf"), None, "12", True):
            rig = self.rig(mapping)
            rig[mapping["R_coxaC"]["attribute"]] = bad
            with self.assertRaises(core.LinkError) as caught:
                core.build_pose(mapping, rig)
            self.assertEqual(caught.exception.joint, "R_coxaC")
        rig = self.rig(mapping)
        del rig[mapping["R_coxaC"]["attribute"]]
        with self.assertRaises(core.LinkError):
            core.build_pose(mapping, rig)

    def test_nan_in_mapping(self):
        mapping = complete_mapping()
        mapping["L_coxaB"]["servo_reference"] = float("nan")
        with self.assertRaises(core.LinkError):
            core.build_pose(mapping, self.rig(mapping))


class Addresses(unittest.TestCase):
    def test_only_this_machine_is_local(self):
        for endpoint in ("tcp://127.0.0.1:5556", "tcp://localhost:5556", "tcp://[::1]:5556"):
            self.assertTrue(core.is_local(endpoint), endpoint)
        for endpoint in (
            "tcp://192.0.2.1:5556",
            "tcp://198.51.100.7:5556",
            "tcp://127.0.0.1.example.org:5556",
            "tcp://0.0.0.0:5556",
            "",
            "tcp://",
        ):
            self.assertFalse(core.is_local(endpoint), endpoint)

    def test_the_test_mapping_is_refused_away_from_this_machine(self):
        mapping = core.load_json(os.path.join(HERE, "rig_mapping.test.json"))
        core.check_destination(mapping, "tcp://127.0.0.1:5556")
        with self.assertRaises(core.LinkError):
            core.check_destination(mapping, "tcp://192.0.2.1:5556")
        core.check_destination(complete_mapping(), "tcp://192.0.2.1:5556")


class MappingByDestination(unittest.TestCase):
    def test_invented_values_are_offered_for_this_machine_only(self):
        self.assertEqual(core.mapping_file("tcp://127.0.0.1:5556"), "rig_mapping.test.json")
        self.assertEqual(core.mapping_file("tcp://localhost:5556"), "rig_mapping.test.json")

    def test_another_machine_gets_the_measured_mapping(self):
        self.assertEqual(core.mapping_file("tcp://192.0.2.7:5556"), "rig_mapping.json")
        self.assertEqual(core.mapping_file("robot.example:5556"), "rig_mapping.json")

    def test_what_is_offered_is_never_refused_for_its_destination(self):
        for endpoint in ("tcp://127.0.0.1:5556", "tcp://192.0.2.7:5556"):
            mapping = core.load_json(os.path.join(HERE, core.mapping_file(endpoint)))
            core.check_destination(mapping, endpoint)


class WorkedOutMapping(unittest.TestCase):
    """Made without the robot, so only for one that says it has no servos."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.worked_out = core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))
        self.unmeasured = core.load_json(os.path.join(HERE, core.MEASURED_FILE))

    def write(self, name, mapping):
        path = os.path.join(self.folder, name)
        with open(path, "w", encoding="utf-8") as handle:
            json.dump(mapping, handle)
        return path

    def test_it_stands_in_for_a_mapping_that_is_not_measured(self):
        path = self.write(core.MEASURED_FILE, self.unmeasured)
        self.assertEqual(core.load_mapping(path)[0], self.unmeasured)
        self.write(core.WORKED_OUT_FILE, self.worked_out)
        mapping, missing = core.load_mapping(path)
        self.assertEqual((mapping, len(missing)), (self.worked_out, 18))

    def test_a_partly_measured_mapping_is_not_mixed_with_it(self):
        self.write(core.WORKED_OUT_FILE, self.worked_out)
        partly = complete_mapping()
        partly["R_femurB"]["sign"] = None
        path = self.write(core.MEASURED_FILE, partly)
        self.assertEqual(core.load_mapping(path), (self.worked_out, ["R_femurB_FS_jnt"]))

    def test_a_measured_mapping_wins_whichever_is_chosen(self):
        measured = self.write(core.MEASURED_FILE, complete_mapping())
        worked_out = self.write(core.WORKED_OUT_FILE, self.worked_out)
        for path in (measured, worked_out):
            self.assertEqual(core.load_mapping(path), (complete_mapping(), []))

    def test_another_file_is_never_replaced(self):
        self.write(core.WORKED_OUT_FILE, self.worked_out)
        path = self.write("my_own.json", self.unmeasured)
        self.assertEqual(core.load_mapping(path)[0], self.unmeasured)

    def test_it_is_refused_with_any_doubt_wherever_it_goes(self):
        for endpoint in ("tcp://127.0.0.1:5556", "tcp://192.0.2.1:5556"):
            core.check_destination(self.worked_out, endpoint, None)
            with self.assertRaises(core.LinkError):
                core.check_destination(self.worked_out, endpoint, "the reason")
            with self.assertRaises(core.LinkError, msg="nobody asked"):
                core.check_destination(self.worked_out, endpoint)

    def test_only_a_fresh_absent_of_the_same_robot_is_no_doubt(self):
        self.assertIsNone(core.servos_doubt("absent", 0.1, 0.5, True))
        for given in (
            ("absent", 0.1, 0.5, False),
            ("absent", 0.6, 0.5, True),
            ("absent", None, 0.5, True),
            (None, None, 0.5, True),
            (None, 0.1, 0.5, True),
            ("present", 0.1, 0.5, True),
            ("unknown", 0.1, 0.5, True),
            ("Absent", 0.1, 0.5, True),
            ("", 0.1, 0.5, True),
        ):
            self.assertTrue(core.servos_doubt(*given), given)

    def test_which_addresses_are_one_machine(self):
        for first, second, same in (
            ("tcp://192.0.2.1:5557", "tcp://192.0.2.1:5556", True),
            ("tcp://Robot.example:5557", "tcp://robot.example:5556", True),
            ("tcp://localhost:5557", "tcp://127.0.0.1:5556", True),
            ("tcp://192.0.2.1:5557", "tcp://192.0.2.2:5556", False),
            ("tcp://127.0.0.1:5557", "tcp://192.0.2.1:5556", False),
        ):
            self.assertEqual(core.same_machine(first, second), same, (first, second))

    def test_each_motor_gets_the_leg_in_its_place_whatever_its_name(self):
        self.assertEqual(core.fit_legs(self.worked_out, scene()), self.worked_out)
        fitted = core.fit_legs(self.worked_out, scene(core.OLD_LEG_NAMES))
        self.assertEqual(core.validate_mapping(fitted), [])
        self.assertEqual(fitted["L_tibiaA"]["attribute"], "R_Back_Leg_tibia_FS_jnt.rotateZ")
        self.assertEqual(fitted["R_coxaC"]["attribute"], "L_Back_Leg_coxa_FS_jnt.rotateY")
        self.assertEqual(fitted["L_tibiaA"]["sign"], self.worked_out["L_tibiaA"]["sign"])

    def test_a_mapping_that_does_not_say_where_its_legs_are_is_refused(self):
        for change, reason in (
            ({"place": None}, "from before the rig was built anew"),
            ({"place": [8.76]}, "from before the rig was built anew"),
            ({"place": [0.0, 0.0]}, "no leg or that of another motor"),
            ({"place": [8.76, 5.06]}, "no leg or that of another motor"),
            ({"place": ["ahead", 0.0]}, "not a number"),
        ):
            mapping = dict(self.worked_out)
            mapping["R_coxaB"] = dict(mapping["R_coxaB"], **change)
            with self.assertRaisesRegex(core.LinkError, reason):
                core.fit_legs(mapping, scene())


def scene(names=None, along=1.0, across=1.0):
    """Where the coxae are, as Rig.read_leg_places() gives them, turned or mirrored if asked."""
    return {
        leg: (along * core.LEG_PLACES[position][0], across * core.LEG_PLACES[position][1])
        for position, leg in (names or core.LEG_NAMES).items()
    }


class LegsByPlace(unittest.TestCase):
    def test_both_scenes_known_are_paired_by_place(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            self.assertEqual(core.legs_by_place(scene(names)), names)

    def test_the_names_are_those_of_the_place(self):
        self.assertEqual(core.LEG_NAMES["L_front"], "L_Front_Leg")
        self.assertEqual(core.LEG_NAMES["R_back"], "R_Back_Leg")
        self.assertGreater(core.LEG_PLACES["L_front"][0], 0.0)  # ahead is +X
        self.assertLess(core.LEG_PLACES["L_front"][1], 0.0)  # and the left -Z

    def test_a_turned_or_mirrored_scene_is_refused_and_says_what_it_found(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            for along, across in ((-1.0, -1.0), (1.0, -1.0), (-1.0, 1.0)):
                with self.assertRaisesRegex(
                    core.LinkError, "turned, mirrored or misnamed"
                ) as caught:
                    core.legs_by_place(scene(names, along, across))
                for leg in names.values():
                    self.assertIn(leg + " at the ", str(caught.exception))
                self.assertIn("L_Front_Leg at the front left, or open", str(caught.exception))

    def test_a_quarter_turn_and_another_size_are_refused(self):
        turned = {leg: (z, -x) for leg, (x, z) in scene().items()}
        larger = {leg: (2 * x, 2 * z) for leg, (x, z) in scene().items()}
        for places in (turned, larger, {}):
            with self.assertRaisesRegex(core.LinkError, "no leg where the front left one"):
                core.legs_by_place(places)

    def test_any_two_legs_swapped_are_refused(self):
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            for one, other in itertools.combinations(names, 2):
                swapped = dict(names)
                swapped[one], swapped[other] = names[other], names[one]
                with self.assertRaises(core.LinkError, msg=(one, other)):
                    core.legs_by_place(scene(swapped))

    def test_two_legs_in_one_place_are_refused(self):
        places = dict(scene(), L_Mid_Leg=core.LEG_PLACES["R_front"])
        with self.assertRaisesRegex(core.LinkError, "no leg where the middle left"):
            core.legs_by_place(places)
        places = dict(scene(), another=core.LEG_PLACES["R_front"])
        with self.assertRaisesRegex(core.LinkError, "2 legs where the front right"):
            core.legs_by_place(places)


class LocalAddresses(unittest.TestCase):
    """link_local.json: the addresses of one workstation, kept out of git."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = os.path.join(folder.name, "link_local.json")

    def load(self, text, encoding="utf-8"):
        with open(self.path, "w", encoding=encoding) as handle:
            handle.write(text)
        return core.load_addresses(self.path)

    def refused(self, text, *mentions):
        with self.assertRaises(core.LinkError) as caught:
            self.load(text)
        for word in ("link_local.json",) + mentions:
            self.assertIn(word, str(caught.exception))

    def test_without_the_file_everything_stays_on_this_machine(self):
        joypad, robot = core.load_addresses(self.path)
        self.assertEqual((joypad, robot), ("tcp://127.0.0.1:5557", "tcp://127.0.0.1:5556"))

    def test_both_addresses(self):
        text = '{"joypad": "tcp://192.0.2.1:5557", "robot": "tcp://robot.example:5556"}'
        self.assertEqual(self.load(text), ("tcp://192.0.2.1:5557", "tcp://robot.example:5556"))

    def test_an_address_left_out_stays_on_this_machine(self):
        self.assertEqual(
            self.load('{"joypad": "tcp://192.0.2.1:5557"}'),
            ("tcp://192.0.2.1:5557", core.DEFAULT_ROBOT),
        )

    def test_a_file_saved_by_a_windows_editor(self):
        text = '{"robot": "tcp://192.0.2.1:5556"}'
        self.assertEqual(self.load(text, "utf-8-sig")[1], "tcp://192.0.2.1:5556")

    def test_an_unknown_name_is_refused(self):
        self.refused('{"rover": "tcp://192.0.2.1:5556"}', "rover")

    def test_what_is_not_an_address_is_refused(self):
        for value in (
            "192.0.2.1:5556",
            "tcp://192.0.2.1",
            "tcp://:5556",
            "tcp://192.0.2.1:0",
            "tcp://192.0.2.1:65536",
            "tcp://192.0.2.1:5556 ",
            "",
            5556,
            None,
        ):
            with self.subTest(value=value):
                self.refused(json.dumps({"robot": value}), "robot")

    def test_a_broken_file_is_refused(self):
        for text in ("", "{", "[]", '"tcp://192.0.2.1:5556"'):
            with self.subTest(text=text):
                self.refused(text)


class Pacing(unittest.TestCase):
    def sends(self, times, period=0.05):
        pacer = core.Pacer(period)
        return [t for t in times if pacer.due(t)]

    def test_keeps_the_mean_rate_on_a_coarser_timer(self):
        # Ticks every 20 ms cannot hit 50 ms exactly: 60, 40, 60, 40 is right,
        # a flat 60 would be 16.7 Hz instead of 20.
        sent = self.sends([i * 0.02 for i in range(501)])
        self.assertAlmostEqual(len(sent) / 10.0, 20.0, delta=0.2)

    def test_no_burst_after_a_stall(self):
        self.assertEqual(self.sends([0.0, 3.0, 3.01, 3.02, 3.03, 3.06]), [0.0, 3.0, 3.06])


class Statistics(unittest.TestCase):
    def test_rate_gap_and_largest_step(self):
        stats = core.StreamStats()
        for time_, a, b in (
            (0.0, 90.0, 10.0),
            (0.05, 92.0, 10.0),
            (0.25, 60.0, 11.0),
            (0.30, 61.0, 11.0),
        ):
            stats.add(time_, {"L_coxaA": a, "R_tibiaC": b})
        self.assertEqual(stats.count, 4)
        self.assertAlmostEqual(stats.mean_rate, 10.0)
        self.assertAlmostEqual(stats.longest_gap, 0.2)
        self.assertEqual((stats.largest_step, stats.largest_step_name), (32.0, "L_coxaA"))

    def test_nothing_or_one_sample(self):
        stats = core.StreamStats()
        self.assertEqual((stats.count, stats.mean_rate, stats.longest_gap), (0, 0.0, 0.0))
        stats.add(5.0)
        self.assertEqual((stats.count, stats.mean_rate, stats.longest_gap), (1, 0.0, 0.0))


if __name__ == "__main__":
    unittest.main(verbosity=2)

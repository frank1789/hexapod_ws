# -*- coding: utf-8 -*-
"""When the panel sends, with the real sockets on this machine and no Maya.

It needs pyzmq. Without PySide6 a few lines stand in for Qt: the session wants signals and a
timer of it, and the tests call tick() themselves.
"""

import json
import os
import shutil
import sys
import tempfile
import time
import types
import unittest

try:
    import zmq
except ImportError:
    zmq = None

try:
    from PySide6 import QtCore
except ImportError:

    class Signal:
        """One for each object, as Qt has it."""

        def __init__(self, *_):
            pass

        def __set_name__(self, _, name):
            self._name = "_signal_" + name

        def __get__(self, owner, _):
            called = owner.__dict__.setdefault(self._name, [])
            return types.SimpleNamespace(
                connect=called.append, emit=lambda *what: [each(*what) for each in called]
            )

    class Timer:
        def __init__(self, *_):
            self.timeout = types.SimpleNamespace(connect=lambda _: None)

        def __getattr__(self, _):
            return lambda *_: None

    class Object:
        def __init__(self, *_):
            pass

    QtCore = types.SimpleNamespace(
        QObject=Object, Signal=Signal, QTimer=Timer, Qt=types.SimpleNamespace(PreciseTimer=0)
    )
    sys.modules["PySide6"] = types.SimpleNamespace(QtCore=QtCore)

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))  # hexapod_pose_sender.py is one folder up

import fake_gait  # noqa: E402
import fake_joypad  # noqa: E402
import hexapod_link_core as core  # noqa: E402
import hexapod_link_status as link_status  # noqa: E402

if zmq:
    import hexapod_link_session as session  # noqa: E402

ELSEWHERE = "tcp://192.0.2.1:%d"  # an address for documentation: nobody has it


class Rig:
    """The rig at rest, as Maya would read it."""

    def __init__(self):
        mapping = core.load_json(os.path.join(HERE, core.WORKED_OUT_FILE))
        self.angles = {
            entry["attribute"]: entry["rig_reference"]
            for motor, entry in mapping.items()
            if motor in core.MOTORS
        }
        self.places = {leg: core.LEG_PLACES[at] for at, leg in core.LEG_NAMES.items()}
        self.followed, self.moved, self.held = [], [], False

    def read_leg_places(self):
        return self.places

    def read_pose(self, mapping):
        return core.build_pose(mapping, self.angles)

    def rename(self, names):
        """The same rig, with its legs called as in ``names``."""
        new = {core.LEG_NAMES[at]: leg for at, leg in names.items()}
        self.places = {new[leg]: place for leg, place in self.places.items()}
        self.angles = {
            attribute.replace(attribute[: attribute.index("_Leg") + 4], new[leg]): angle
            for attribute, angle in self.angles.items()
            for leg in new
            if attribute.startswith(leg)
        }

    def move(self, layout, inputs, elapsed, speed, tilt):
        self.moved.append(inputs)
        current = {axis["attribute"]: 0.0 for axis in layout["axes"]}
        if tilt.begin(layout, inputs, current):
            lean = {name: 5.0 for name in current} if self.held else current
            tilt.arrived(lean, elapsed)
        return []

    def follow(self, _, walk, __):
        self.followed.append(walk)
        return []


def bind(kind):
    socket = zmq.Context.instance().socket(kind)
    socket.setsockopt(zmq.LINGER, 0)
    return socket


@unittest.skipIf(zmq is None, "pyzmq is not installed")
class Sending(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        for name in (core.MEASURED_FILE, core.WORKED_OUT_FILE, core.TEST_FILE):
            shutil.copy(os.path.join(HERE, name), self.folder)
        self.robot, self.out = bind(zmq.SUB), bind(zmq.PUB)
        self.addCleanup(self.robot.close, 0)
        self.addCleanup(self.out.close, 0)
        self.robot.setsockopt(zmq.SUBSCRIBE, b"")
        self.poses = "tcp://127.0.0.1:%d" % self.robot.bind_to_random_port("tcp://127.0.0.1")
        port = self.out.bind_to_random_port("tcp://127.0.0.1", 20000, 60000)
        self.joypad = "tcp://127.0.0.1:%d" % (port - 1)  # the walk is on the port after it
        self.gait = fake_gait.FakeGait()
        self.gait.servos = "absent"
        self.said = []
        self.session = session.LinkSession(Rig())
        self.session.message.connect(lambda level, text: self.said.append((level, text)))
        self.addCleanup(self.session.disconnect_links)

    def connect(self, robot=None):
        config = os.path.join(HERE, "link_config.json")
        self.assertTrue(self.session.connect_links(self.joypad, robot or self.poses, config))

    def tick(self, seconds, talking=True):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if talking:
                self.gait.seq += 1
                self.out.send_string(json.dumps(self.gait.message()))
            time.sleep(0.01)
            self.session.tick()

    def hear(self):
        """Until the first message of the robot is there."""
        end = time.monotonic() + 10.0
        while self.session.walk is None and time.monotonic() < end:
            self.tick(0.05)
        self.assertIsNotNone(self.session.walk)
        self.received()  # ZeroMQ lets a sender in only when its receiver is asked for something
        self.tick(0.1)

    def switch_on(self, name=core.MEASURED_FILE):
        self.session.set_robot(True, os.path.join(self.folder, name))
        return self.session.robot_enabled

    def received(self):
        found = []
        while self.robot.poll(100):
            found.append(json.loads(self.robot.recv()))
        return found

    def measure(self):
        """Complete rig_mapping.json, with values that are not the worked-out ones."""
        path = os.path.join(self.folder, core.MEASURED_FILE)
        mapping, rig = core.load_json(path), self.session.rig
        for motor in core.MOTORS:
            reference = rig.angles[mapping[motor]["attribute"]]
            mapping[motor].update(sign=1, rig_reference=reference, servo_reference=70.0)
        with open(path, "w", encoding="utf-8") as handle:
            json.dump(mapping, handle)

    def refused(self, *words):
        self.assertFalse(self.session.robot_enabled)
        for word in words + ("calibrate_mapping.py",):
            self.assertIn(word, self.session.robot_error)
        self.assertEqual(self.received(), [])

    def test_a_robot_without_servos_gets_the_worked_out_mapping(self):
        self.connect()
        self.hear()
        self.assertTrue(self.switch_on(), self.session.robot_error)
        self.tick(0.6)
        poses = self.received()
        self.assertGreater(len(poses), 5)
        self.assertEqual({pose.get("mapping") for pose in poses}, {"worked_out"})
        self.assertEqual(sorted(poses[-1]["joints"]), sorted(core.MOTORS))
        self.assertTrue(any("Nothing of it is measured" in text for _, text in self.said))
        self.assertIn("no servos", self.session.robot_status().headline)

    def test_any_doubt_about_the_servos_refuses(self):
        self.connect()
        self.switch_on()
        self.refused("no message of the robot")
        self.hear()
        for word, reason in (
            ("present", "has a servo node"),
            ("unknown", "not sure"),
            ("something new", "not sure"),
            (None, "Update its software"),
        ):
            self.gait.servos = word
            self.tick(0.3)
            for name in (core.MEASURED_FILE, core.WORKED_OUT_FILE):
                self.switch_on(name)
                self.refused(reason)

    def test_an_old_word_is_refused(self):
        self.connect()
        self.hear()
        self.tick(0.7, talking=False)
        self.switch_on()
        self.refused("s old")

    def test_the_word_of_another_machine_does_not_count(self):
        self.connect(ELSEWHERE % 5556)
        self.hear()
        self.switch_on()
        self.refused("two machines")

    def send(self):
        self.connect()
        self.hear()
        self.assertTrue(self.switch_on(), self.session.robot_error)
        self.tick(0.4)
        self.assertTrue(self.session.robot_enabled)

    def test_servos_that_appear_stop_the_sending_at_once(self):
        self.send()
        self.gait.servos = "present"
        end = time.monotonic() + 5.0
        while self.session.walk.servos != "present" and time.monotonic() < end:
            self.assertTrue(self.session.robot_enabled)
            self.tick(0.001)
        # The very tick that heard it, before another pose.
        sent = self.session.robot_stats.count
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("has a servo node", self.session.robot_error)
        self.assertIn(("error", "Rig \u2192 robot off: " + self.session.robot_error), self.said)
        self.received()
        self.gait.servos = "absent"
        self.tick(0.4)
        self.assertEqual((self.session.robot_stats.count, self.received()), (sent, []))

    def test_a_robot_that_falls_silent_stops_the_sending(self):
        self.send()
        self.tick(0.8, talking=False)
        self.received()
        self.tick(0.2, talking=False)
        self.refused("s old")

    def test_a_patient_configuration_does_not_keep_an_old_word_alive(self):
        self.send()
        self.session.config = dict(self.session.config, silence_timeout_s=5.0)
        self.tick(0.8, talking=False)
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("s old", self.session.robot_error)

    def test_a_measured_mapping_wins_and_needs_no_word_about_the_servos(self):
        self.measure()
        self.connect()
        self.gait.servos = "present"
        self.hear()
        for name in (core.MEASURED_FILE, core.WORKED_OUT_FILE):
            self.assertTrue(self.switch_on(name), self.session.robot_error)
            self.tick(0.4)
            poses = self.received()
            self.assertTrue(poses)
            self.assertFalse(any("mapping" in pose for pose in poses))
            self.assertEqual(poses[-1]["joints"]["L_femurA"], 70.0)
            self.session.set_robot(False)

    def test_a_measured_mapping_reaches_another_machine(self):
        self.measure()
        self.connect(ELSEWHERE % 5556)
        self.assertTrue(self.switch_on(), self.session.robot_error)

    def test_the_invented_mapping_stays_on_this_machine(self):
        self.connect(ELSEWHERE % 5556)
        self.hear()
        self.switch_on(core.TEST_FILE)
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("invented test values", self.session.robot_error)

    def test_without_the_worked_out_file_nothing_changes(self):
        os.remove(os.path.join(self.folder, core.WORKED_OUT_FILE))
        self.connect()
        self.hear()
        self.switch_on()
        self.refused("not measured yet for 18 joint(s)", "L_Front_Leg_coxa_FS_jnt")
        self.assertNotIn("worked-out", self.session.robot_error)

    def test_a_measured_mapping_finds_the_legs_of_the_old_scene(self):
        self.measure()
        self.session.rig.rename(core.OLD_LEG_NAMES)
        self.session.rig.angles["R_Back_Leg_femur_FS_jnt.rotateZ"] += 7.0  # the front left one
        self.connect(ELSEWHERE % 5556)
        self.assertTrue(self.switch_on(), self.session.robot_error)
        moved = {motor: angle for motor, angle in self.session.pose.items() if angle != 70.0}
        self.assertEqual(list(moved), ["L_femurA"])
        self.assertAlmostEqual(moved["L_femurA"], 77.0)

    def test_a_turned_scene_is_refused_with_every_mapping_and_by_the_joypad(self):
        rig = self.session.rig
        rig.places = {leg: (-x, -z) for leg, (x, z) in rig.places.items()}
        self.measure()
        self.connect()
        for name in (core.MEASURED_FILE, core.TEST_FILE):
            self.assertFalse(self.switch_on(name))
            self.assertIn("turned, mirrored or misnamed", self.session.robot_error)
        self.session.set_joypad(True)
        self.assertFalse(self.session.joypad_enabled)
        self.assertIn("L_Front_Leg at the back right", self.session.joypad_error)
        self.hear()
        self.assertEqual(rig.followed, [])
        self.assertEqual(self.received(), [])

    def test_the_joypad_moves_a_rig_with_the_names_of_either_scene(self):
        self.connect()
        for names in (core.LEG_NAMES, core.OLD_LEG_NAMES):
            self.session.rig = Rig()
            self.session.rig.rename(names)
            self.session.set_joypad(True)
            self.assertTrue(self.session.joypad_enabled, self.session.joypad_error)
            self.session.set_joypad(False)

    def joypad_says(self, *pressed, tilt=(0.1, 0.0), old=False):
        """One message of the joypad and the tick that reads it, without its socket."""
        message = json.loads(fake_joypad.message(1, pressed=pressed, tilt=tilt))
        if old:
            del message["tilt"]
        self.session.joypad_state = core.decode_joypad(json.dumps(message))
        self.session.joypad_time = time.monotonic()
        self.session.tick()
        return self.session.tilt_text()

    def test_select_makes_the_rig_follow_the_tilt(self):
        self.connect()
        self.assertIn("nothing received", self.session.tilt_text())
        self.joypad_says()
        self.assertIn("does not move the rig", self.joypad_says("Select"))
        self.session.set_joypad(True)
        self.assertIn("off", self.joypad_says("Select"), "held since before the box was ticked")
        self.joypad_says()
        self.assertIn("The body follows the tilt", self.joypad_says("Select"))
        self.assertIn(("info", "The body follows the tilt of the joypad"), self.said)
        self.session.set_joypad(False)
        self.assertFalse(self.session.tilt.leaning)

    def test_a_silent_joypad_ends_the_tilt_and_the_body_goes_back(self):
        self.connect()
        self.session.set_joypad(True)
        self.joypad_says()
        self.joypad_says("Select", "Up")
        self.session.joypad_time -= 1.0
        before = len(self.session.rig.moved)
        self.session.tick()
        self.assertFalse(self.session.tilt.on)
        self.assertEqual(self.session.rig.moved[before:], [{}], "nothing held counts any more")
        self.assertIn("nothing received", self.session.tilt_text())
        self.session.tick()
        self.assertEqual(len(self.session.rig.moved), before + 1, "back, it moves no more")
        self.assertIn("the joypad is silent", self.said[-1][1])

    def test_a_way_back_that_a_leg_holds_is_shown_and_given_up(self):
        self.connect()
        self.session.set_joypad(True)
        self.joypad_says()
        self.joypad_says("Select")
        self.session.rig.held = True
        self.session.joypad_time -= 1.0

        def words():
            self.session.tick()
            return self.session.tilt_text(), self.session.joypad_status().detail

        for text in words():
            self.assertIn("The body goes back", text)
        self.session._last_tick -= 0.5
        for text in words():
            self.assertIn("a leg holds it", text)
        self.session._last_tick -= 0.5
        for text in words():
            self.assertIn("The body stays tilted", text)
        self.assertFalse(self.session.tilt.leaning)
        moves = len(self.session.rig.moved)
        self.session.rig.held = False
        for text in words():
            self.assertIn("The body stays tilted", text)
        self.assertEqual(len(self.session.rig.moved), moves, "nothing resumes by itself")
        self.assertIn("The body stays tilted", self.said[-1][1])
        self.assertNotIn("stays", self.joypad_says())

    def test_a_robot_that_sends_no_tilt_still_moves_the_rig(self):
        self.connect()
        self.session.set_joypad(True)
        self.assertIn("not there", self.joypad_says(old=True))
        self.assertIn("not there", self.joypad_says("Select", "Up", old=True))
        self.assertEqual(self.session.rig.moved[-1]["Up"], 1.0)
        self.assertTrue(self.session.joypad_enabled, self.session.joypad_error)
        self.assertIn("Select does nothing", self.said[-1][1])

    def test_a_mapping_from_before_the_new_rig_is_refused(self):
        path = os.path.join(self.folder, core.TEST_FILE)
        mapping = core.load_json(path)
        for motor in core.MOTORS:
            mapping[motor].pop("place", None)
        with open(path, "w", encoding="utf-8") as handle:
            json.dump(mapping, handle)
        self.connect()
        self.assertFalse(self.switch_on(core.TEST_FILE))
        self.assertIn("from before the rig was built anew", self.session.robot_error)

    TIBIA = "L_Front_Leg_tibia_FS_jnt"
    FEMUR = "R_Mid_Leg_femur_FS_jnt"

    def bend(self, joint, degrees=200.0):
        """Turn a joint that far from rest: further than any servo goes."""
        rig = self.session.rig
        attribute = next(name for name in rig.angles if name.startswith(joint + "."))
        rig.angles[attribute] = self.rest[attribute] + degrees

    def straighten(self):
        self.session.rig.angles = dict(self.rest)

    def ready(self):
        """On, sending the pose at rest, with a measured mapping and the panel heard."""
        self.measure()
        self.rest = dict(self.session.rig.angles)
        self.connect()
        self.hear()  # or the first poses are lost before the receiver lets the sender in
        self.assertTrue(self.switch_on(), self.session.robot_error)

    def lines(self, word):
        return [(level, text) for level, text in self.said if word in text]

    def test_a_joint_out_of_range_holds_the_last_pose(self):
        self.ready()
        self.tick(0.4)
        before = self.received()
        self.bend(self.TIBIA)
        self.tick(0.5)
        held = self.received()
        self.assertTrue(self.session.robot_enabled, self.session.robot_error)
        self.assertIsNone(self.session.robot_error)
        self.assertGreater(len(held), 5)  # at the pace of 20 a second
        self.assertEqual(
            {json.dumps(p["joints"]) for p in held}, {json.dumps(before[-1]["joints"])}
        )
        numbers = [p["seq"] for p in before + held]
        self.assertEqual(numbers, list(range(numbers[0], numbers[0] + len(numbers))))
        self.assertEqual(self.session.pose, before[-1]["joints"])
        shown = self.session.robot_status()
        self.assertEqual(shown.tone, link_status.HELD)
        self.assertIn(self.TIBIA, shown.detail)
        self.assertEqual(len(self.lines("out of range")), 1, self.said)
        self.assertEqual(self.lines("out of range")[0][0], "error")

    def test_the_order_of_steps_of_the_integration_test(self):
        """integration_test.py needs Maya: what it relies on, in its order, without it."""
        self.ready()  # the box is ticked
        self.tick(0.3)  # its pump: without a pose sent there is none to hold
        self.assertGreater(self.session.robot_stats.count, 0)
        self.bend(self.FEMUR)
        self.tick(0.4)
        self.assertTrue(self.session.robot_enabled)
        self.assertTrue(self.session.holding)
        held = self.session.robot_stats.held
        self.tick(0.4)
        self.assertGreater(self.session.robot_stats.held, held)
        self.straighten()
        self.tick(0.4)
        held, sent = self.session.robot_stats.held, self.session.robot_stats.count
        self.tick(0.4)
        self.assertGreater(self.session.robot_stats.count, sent)
        self.assertEqual(self.session.robot_stats.held, held)
        self.assertEqual(self.session.robot_status().tone, link_status.ACTIVE)

    def test_a_held_pose_keeps_the_flags(self):
        self.rest = dict(self.session.rig.angles)
        self.send()
        self.session.write_interval_ms = 70
        self.tick(0.2)
        self.bend(self.TIBIA)
        self.tick(0.1)
        self.received()
        self.tick(0.3)
        held = self.received()
        self.assertTrue(self.session.holding)
        self.assertGreater(len(held), 3)
        self.assertEqual({p.get("mapping") for p in held}, {"worked_out"})
        self.assertEqual({p.get("write_interval_ms") for p in held}, {70})

    def test_back_in_range_the_new_pose_goes_out(self):
        self.ready()
        self.tick(0.3)
        self.bend(self.TIBIA)
        self.tick(0.3)
        self.straighten()
        self.session.rig.angles[self.TIBIA + ".rotateZ"] += 7.0
        self.received()
        self.tick(0.3)
        poses = self.received()
        self.assertEqual(poses[-1]["joints"]["L_tibiaA"], 77.0)  # as it is, not on the way there
        self.assertEqual({p["joints"]["L_tibiaA"] for p in poses} - {70.0}, {77.0})
        self.assertEqual(self.session.robot_status().tone, link_status.ACTIVE)
        self.assertEqual(len(self.lines("out of range")), 1, self.said)
        self.assertEqual(len(self.lines("back in range")), 1, self.said)

    def test_a_second_joint_changes_the_status_without_another_line(self):
        self.ready()
        self.tick(0.3)
        self.bend(self.TIBIA)
        self.tick(0.2)
        self.bend(self.FEMUR)
        self.tick(0.2)
        detail = self.session.robot_status().detail
        self.assertIn(self.TIBIA, detail)
        self.assertIn(self.FEMUR, detail)
        self.assertEqual(len(self.lines("out of range")), 1, self.said)
        self.straighten()
        self.bend(self.FEMUR)
        self.tick(0.2)
        self.assertNotIn(self.TIBIA, self.session.robot_status().detail)
        self.assertEqual(self.lines("back in range"), [])
        self.straighten()
        self.tick(0.2)
        self.bend(self.TIBIA)
        self.tick(0.2)
        self.assertEqual(len(self.lines("out of range")), 2, self.said)  # a new episode

    def test_out_of_range_from_the_first_pose_sends_nothing(self):
        self.ready()
        self.tick(0.3)  # an earlier run, whose pose must not be taken for one of the next
        self.session.set_robot(False)
        self.received()
        self.said.clear()
        self.bend(self.TIBIA)
        self.assertTrue(self.switch_on(), self.session.robot_error)
        self.tick(0.4)
        self.assertTrue(self.session.robot_enabled)
        self.assertEqual(self.received(), [])
        self.assertEqual(self.session.pose, {})
        self.assertEqual(self.lines("sending to"), [])
        self.assertEqual(self.session.robot_stats.count, 0)
        shown = self.session.robot_status()
        self.assertEqual(shown.tone, link_status.HELD)
        self.assertIn("Nothing", shown.headline)
        self.assertIn(self.TIBIA, shown.detail)
        self.assertEqual(len(self.lines("out of range")), 1, self.said)
        self.straighten()
        self.tick(0.3)
        self.assertTrue(self.received())
        self.assertEqual(len(self.lines("back in range")), 1, self.said)

    def test_a_new_run_forgets_the_joint_that_was_out(self):
        self.ready()
        self.tick(0.2)
        self.bend(self.TIBIA)
        self.tick(0.2)
        self.session.set_robot(False)
        self.straighten()
        self.said.clear()
        self.assertTrue(self.switch_on())
        self.tick(0.2)
        self.assertEqual(self.lines("back in range"), [])
        self.assertEqual(self.session.robot_status().tone, link_status.ACTIVE)

    def test_the_held_repeats_are_not_steps_of_the_rig(self):
        self.ready()
        self.tick(0.3)
        self.session.rig.angles[self.TIBIA + ".rotateZ"] += 7.0
        self.tick(0.3)
        self.bend(self.TIBIA)
        self.tick(0.5)
        stats = self.session.robot_stats
        self.assertEqual(stats.count, len(self.received()))
        self.assertGreater(stats.held, 5)
        self.assertLess(stats.held, stats.count - 5)
        self.assertEqual((stats.largest_step, stats.largest_step_name), (7.0, "L_tibiaA"))
        self.session.set_robot(False)
        self.assertTrue(self.lines("%d of them held" % stats.held), self.said)

    def holding(self):
        self.ready()
        self.tick(0.2)
        self.bend(self.TIBIA)
        self.tick(0.2)
        self.assertTrue(self.session.robot_enabled, self.session.robot_error)

    def stopped(self, reason):
        self.assertFalse(self.session.robot_enabled)
        self.assertIn(reason, self.session.robot_error)
        self.assertEqual(self.session.robot_status().tone, link_status.ERROR)
        self.received()
        self.tick(0.2)
        self.assertEqual(self.received(), [])

    def fails(self, problem):
        def fail(*_, **__):
            raise problem

        return fail

    def test_a_joint_missing_from_the_rig_still_switches_off(self):
        self.holding()
        self.session.rig.read_pose = self.fails(core.LinkError("some_jnt is not in this scene"))
        self.tick(0.2)
        self.stopped("some_jnt is not in this scene")

    def test_a_value_that_is_missing_beside_one_out_of_range_switches_off(self):
        self.holding()
        del self.session.rig.angles[self.FEMUR + ".rotateZ"]
        self.tick(0.2)
        self.stopped("is None")

    def test_an_error_nobody_expected_still_switches_off(self):
        for problem in (RuntimeError("the unexpected"), ValueError("the unexpected")):
            self.holding()
            self.session.rig.read_pose = self.fails(problem)
            self.tick(0.2)
            self.stopped("the unexpected")
            del self.session.rig.read_pose
            self.session.disconnect_links()

    def test_a_socket_error_while_holding_still_switches_off(self):
        self.holding()
        self.session._sender.send = self.fails(zmq.ZMQError(msg="the socket broke"))
        self.tick(0.2)
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("the socket broke", self.session.robot_error)

    def test_servos_in_doubt_still_switch_off_while_holding(self):
        self.rest = dict(self.session.rig.angles)
        self.send()
        self.bend(self.TIBIA)
        self.tick(0.2)
        self.assertTrue(self.session.robot_enabled, self.session.robot_error)
        self.gait.servos = "present"
        self.tick(0.3)
        self.stopped("has a servo node")

    def test_another_scene_still_switches_off_while_holding(self):
        self.holding()
        self.session.scene_changed()
        self.stopped("another scene")

    def test_a_scene_with_other_legs_is_refused(self):
        self.session.rig.places["L_Mid_Leg"] = (0.0, 0.0)
        self.connect()
        self.hear()
        self.switch_on()
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("no leg where", self.session.robot_error)


if __name__ == "__main__":
    unittest.main()

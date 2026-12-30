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
import hexapod_link_core as core  # noqa: E402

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
        self.followed = []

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

    def test_a_scene_with_other_legs_is_refused(self):
        self.session.rig.places["L_Mid_Leg"] = (0.0, 0.0)
        self.connect()
        self.hear()
        self.switch_on()
        self.assertFalse(self.session.robot_enabled)
        self.assertIn("no leg where", self.session.robot_error)


if __name__ == "__main__":
    unittest.main()

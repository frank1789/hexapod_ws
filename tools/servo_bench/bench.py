"""Drive the real bridge and servo nodes against a simulated pair of boards.

Run it in the dev container, with the workspace built and sourced:

    python3 tools/servo_bench/bench.py            # behaviour and timings
    python3 tools/servo_bench/bench.py --intervals 50 5

It never touches the robot: the servo node opens an ordinary file, fake_i2c.cc
answers in place of the boards, the ROS graph is private to this machine and the
ZeroMQ ports are not the ones the robot uses. What it cannot tell is anything
about current, load or how a servo behaves: those need the bench.
"""

import argparse
import json
import math
import os
import signal
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

from hexapod_pose_sender import PoseSender  # noqa: E402

PORT = 15556
DOMAIN = "87"
MOTORS = [
    f"{side}_{segment}{leg}"
    for side in "LR"
    for leg in "ABC"
    for segment in ("coxa", "femur", "tibia")
]
REST = {name: 45.0 if name[2:] in ("coxaA", "coxaC") else 90.0 for name in MOTORS}
FREQUENCY = 25e6 / 4096 / round(25e6 / 4096 / 50)


def angle(ticks):
    """Undo the pulse arithmetic of the servo node, in degrees."""
    return (ticks / FREQUENCY / 4096 * 1e6 - 650.0) * 180.0 / 1700.0


class Stream:
    """Sends the current pose at 20 Hz, as the Maya panel does."""

    def __init__(self):
        self.pose, self.interval, self.on = dict(REST), None, True
        self._sender = PoseSender(endpoint=f"tcp://127.0.0.1:{PORT}")
        self._running = True
        self._thread = threading.Thread(target=self._run, daemon=True)
        self._thread.start()

    def _run(self):
        while self._running:
            if self.on:
                self._sender.send(self.pose, write_interval_ms=self.interval)
            time.sleep(0.05)

    def close(self):
        self._running = False
        self._thread.join()
        self._sender.close()


class Robot:
    """The two nodes, and the log of what the boards were told."""

    def __init__(self, folder, floor_ms):
        self.log = os.path.join(folder, "writes.log")
        bus = os.path.join(folder, "fake-bus")
        for path in (self.log, bus):
            open(path, "w", encoding="utf-8").close()
        library = os.path.join(folder, "fake_i2c.so")
        subprocess.run(
            ["g++", "-std=c++20", "-shared", "-fPIC", "-o", library]
            + [os.path.join(HERE, "fake_i2c.cc"), "-ldl"],
            check=True,
        )
        self.environment = dict(
            os.environ,
            ROS_DOMAIN_ID=DOMAIN,
            ROS_AUTOMATIC_DISCOVERY_RANGE="LOCALHOST",
        )
        self.servo_environment = dict(
            self.environment, FAKE_I2C_BUS=bus, FAKE_I2C_LOG=self.log, LD_PRELOAD=library
        )
        self.servo_command = self._command(
            "hexapod_servomotor", i2c_bus=bus, min_write_interval_ms=floor_ms
        )
        self.output = open(os.path.join(folder, "nodes.log"), "w", encoding="utf-8")
        self.bridge = self._start(
            self._command(
                "hexapod_bridge",
                endpoint=f"tcp://127.0.0.1:{PORT}",
                joypad_endpoint="''",
                walk_from_gait="true",
            ),
            self.environment,
        )
        self.servos = self._start(self.servo_command, self.servo_environment)
        self.walk = []

    @staticmethod
    def _command(package, **parameters):
        prefix = subprocess.check_output(["ros2", "pkg", "prefix", package], text=True).strip()
        command = [f"{prefix}/lib/{package}/{package}_node", "--ros-args"]
        for name, value in parameters.items():
            command += ["-p", f"{name}:={value}"]
        return command

    def _start(self, command, environment):
        return subprocess.Popen(
            command, env=environment, stdout=self.output, stderr=subprocess.STDOUT
        )

    def restart_servos(self):
        self.servos.kill()
        self.servos.wait()
        self.servos = self._start(self.servo_command, self.servo_environment)

    def start_walk(self):
        """The walking cycle and its inverse kinematics, as the robot runs them."""
        self.walk = [
            self._start(
                self._command(package) + ["--params-file", self._file(package, name)],
                self.environment,
            )
            for package, name in (
                ("hexapod_gait", "gait.yaml"),
                ("hexapod_model", "joints.yaml"),
            )
        ]

    def end_walk(self):
        for process in self.walk:
            process.kill()
            process.wait()
        self.walk = []

    @staticmethod
    def _file(package, name):
        prefix = subprocess.check_output(["ros2", "pkg", "prefix", package], text=True).strip()
        return f"{prefix}/share/{package}/config/{name}"

    def writes(self, since=0):
        """(seconds, motor, degrees) for each servo write after a monotonic time."""
        found = []
        with open(self.log, encoding="utf-8") as handle:
            for line in handle:
                stamp, board, channel, ticks = (int(field) for field in line.split())
                if channel >= 0 and stamp / 1e9 >= since:
                    found.append((stamp / 1e9, (board, channel), angle(ticks)))
        return found

    def close(self):
        self.end_walk()
        for process in (self.servos, self.bridge):
            process.send_signal(signal.SIGINT)
        for process in (self.servos, self.bridge):
            process.wait(10)
        self.output.close()


class Control:
    """Arms and stops the robot, through the services an operator would use."""

    def __init__(self):
        os.environ["ROS_DOMAIN_ID"] = DOMAIN
        os.environ["ROS_AUTOMATIC_DISCOVERY_RANGE"] = "LOCALHOST"
        import rclpy
        from hexapod_msgs.msg import JoypadState
        from sensor_msgs.msg import JointState
        from std_msgs.msg import Bool, String
        from std_srvs.srv import Trigger

        self._rclpy, self._trigger = rclpy, Trigger
        rclpy.init()
        self._node = rclpy.create_node("servo_bench")
        self._clients = {
            name: self._node.create_client(Trigger, f"/hexapod_bridge/{name}")
            for name in ("arm", "stop")
        }
        self.armed, self.source, self.commands, self.stick = None, None, [], None
        self._joypad = self._node.create_publisher(JoypadState, "/joypad/state", 10)
        self._joypad_state = JoypadState
        node = self._node
        self._heard = [
            node.create_subscription(Bool, "/motion_enabled", self._on_armed, 10),
            node.create_subscription(String, "/pose_source", self._on_source, 10),
            node.create_subscription(JointState, "/joint_command", self._on_command, 10),
        ]
        node.create_timer(0.05, self._send_joypad)
        for client in self._clients.values():
            if not client.wait_for_service(15):
                raise SystemExit("the bridge did not start")

    def _on_armed(self, message):
        self.armed = message.data

    def _on_source(self, message):
        self.source = message.data

    def _on_command(self, message):
        pose = dict(zip(message.name, map(math.degrees, message.position)))
        self.commands.append((time.monotonic(), pose))

    def _send_joypad(self):
        """The joypad at 20 Hz, from the first time somebody leans the stick."""
        if self.stick is not None:
            self._joypad.publish(self._joypad_state(left_y=self.stick))

    def listen(self, seconds):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            self._rclpy.spin_once(self._node, timeout_sec=0.02)

    def listen_until(self, condition, limit=10.0):
        """For what a busy machine may take its time over; the check that follows judges it."""
        deadline = time.monotonic() + limit
        while time.monotonic() < deadline and not condition():
            self._rclpy.spin_once(self._node, timeout_sec=0.02)

    def publishers(self, topic):
        return [info.node_name for info in self._node.get_publishers_info_by_topic(topic)]

    def call(self, name):
        future = self._clients[name].call_async(self._trigger.Request())
        self._rclpy.spin_until_future_complete(self._node, future, timeout_sec=5)
        return future.result()

    def arm(self, patience=5.0):
        """Arm, allowing the nodes the time to find each other."""
        deadline = time.monotonic() + patience
        while True:
            answer = self.call("arm")
            if answer.success or time.monotonic() > deadline:
                return answer
            time.sleep(0.1)

    def close(self):
        self._node.destroy_node()
        self._rclpy.shutdown()


FAILURES = []


def check(what, passed, detail=""):
    print(f"{'ok  ' if passed else 'FAIL'}  {what}{': ' + detail if detail else ''}", flush=True)
    if not passed:
        FAILURES.append(what)


def moving_before(what, robot, control, seconds):
    """Arm, and prove the robot is moving: a stop of a still robot proves nothing."""
    armed = control.arm().success
    time.sleep(seconds)
    recent = robot.writes(time.monotonic() - 0.3)
    check(f"the robot is moving before {what}", armed and bool(recent), f"{len(recent)} writes")


def behaviour(robot, stream, control):
    """What must hold whatever the speed."""
    time.sleep(1.0)
    check("nothing is written before arming", not robot.writes())

    start = time.monotonic()
    check("arming succeeds", control.arm().success)
    time.sleep(2.2)  # a late tick may skip a turn, which makes homing slower, never faster
    homing = robot.writes(start)
    check("homing writes each motor once", len({w[1] for w in homing}) == len(homing) == 18)
    if len(homing) > 1:
        pause = min(b[0] - a[0] for a, b in zip(homing, homing[1:]))
        check("homing keeps 50 ms between motors", pause > 0.045, f"{pause * 1000:.0f} ms")

    stream.on = False
    time.sleep(0.9)
    stream.pose = {name: value + 40 for name, value in REST.items()}
    stream.on = True
    quiet = time.monotonic()
    time.sleep(0.7)
    check("a stream that comes back moves nothing", not robot.writes(quiet))

    moving_before("restarting the servo node", robot, control, 0.5)
    robot.restart_servos()
    quiet = time.monotonic()
    time.sleep(2.0)
    check("a servo node that restarts moves nothing", not robot.writes(quiet))

    moving_before("freezing the bridge", robot, control, 2.4)
    robot.bridge.send_signal(signal.SIGSTOP)
    time.sleep(0.4)
    quiet = time.monotonic()
    time.sleep(0.5)
    check("a frozen bridge stops the servos", not robot.writes(quiet))
    robot.bridge.send_signal(signal.SIGCONT)
    quiet = time.monotonic()
    time.sleep(0.7)
    check("and nothing resumes when it wakes up", not robot.writes(quiet))


def handover(robot, stream, control):
    """Maya and the walk of the joypad take turns. The boards are simulated all the same."""

    def armed_with(source):
        return control.armed is True and control.source == source

    stream.pose, stream.on = dict(REST), True
    robot.start_walk()
    control.stick = 0.0
    # ROS may take seconds to join two nodes, and only without Maya does the bridge say that it
    # hears the walk.
    stream.on = False
    control.listen_until(lambda: control.source == "walk")
    stream.on = True
    control.listen_until(lambda: control.source == "maya")
    check("arming with both sources follows Maya", control.arm().success)
    control.listen(0.5)
    start = time.monotonic()
    control.listen(1.0)
    recent = [heard for heard in control.commands if heard[0] >= start]
    check("Maya is followed while it streams", armed_with("maya"), str(control.source))
    # The walk stands at 90 degrees where Maya rests the corner coxae at 45.
    strangers = [pose for _, pose in recent if abs(pose["L_coxaA"] - REST["L_coxaA"]) > 0.1]
    check(
        "and the walk is kept out", recent and not strangers, f"{len(strangers)} of {len(recent)}"
    )

    stream.on = False
    control.stick = 1.0
    control.listen(1.5)
    check("a silent Maya hands over to the walk, still armed", armed_with("walk"))
    start = time.monotonic()
    control.listen(1.0)
    recent = [heard for heard in control.commands if heard[0] >= start]
    check("the walk reaches joint_command", len(recent) > 30, f"{len(recent)} poses in 1 s")
    check("the servos are written", bool(robot.writes(start)))
    publishers = control.publishers("/joint_command")
    check("joint_command has one publisher", publishers == ["hexapod_bridge"], str(publishers))

    stream.on = True
    control.listen(0.3)
    check("Maya does not take over at its first pose", armed_with("walk"))
    control.listen(0.7)
    check("Maya takes over once it streams, still armed", armed_with("maya"))

    stream.on = False
    control.listen(1.0)
    check("and the walk again", armed_with("walk"))
    robot.end_walk()
    control.listen(1.0)
    check("with nobody left the robot stops", control.armed is False and control.source == "none")
    quiet = time.monotonic()
    robot.start_walk()
    control.listen_until(lambda: control.source == "walk")
    control.listen(1.0)
    check("a walk that comes back is a source again", control.source == "walk")
    check("but moves nothing", control.armed is False and not robot.writes(quiet))
    check("arming with the walk alone succeeds", control.arm().success)
    control.listen(0.5)
    check("and follows it", armed_with("walk"))
    control.call("stop")
    control.stick = None
    robot.end_walk()
    control.listen(0.6)
    stream.on = True
    control.listen(0.5)


def timing(robot, stream, control, interval, seconds):
    """Move all 18 joints and read the pace off the simulated boards."""
    stream.interval, stream.pose = interval, dict(REST)
    if not control.arm().success:
        check(f"{interval} ms: arming", False)
        return None
    time.sleep(2.0)
    direction = 80 if interval % 20 else -40
    stream.pose = {name: value + direction for name, value in REST.items()}
    start = time.monotonic()
    time.sleep(seconds)
    asked = time.monotonic()
    control.call("stop")
    time.sleep(0.4)

    writes = robot.writes(start)
    moving = [w for w in writes if w[0] < asked]
    late = max((w[0] - asked for w in writes if w[0] >= asked), default=0.0)
    gaps = sorted(b[0] - a[0] for a, b in zip(moving, moving[1:]))
    by_motor = {}
    for stamp, motor, degrees in moving:
        by_motor.setdefault(motor, []).append((stamp, degrees))
    passes = [b[0] - a[0] for track in by_motor.values() for a, b in zip(track, track[1:])]
    steps = [abs(b[1] - a[1]) for track in by_motor.values() for a, b in zip(track, track[1:])]
    speeds = [
        abs(track[-1][1] - track[0][1]) / (track[-1][0] - track[0][0])
        for track in by_motor.values()
    ]
    result = {
        "interval_ms": interval,
        "writes": len(moving),
        "gap_median_ms": round(gaps[len(gaps) // 2] * 1000, 2),
        "gap_p99_ms": round(gaps[int(len(gaps) * 0.99)] * 1000, 2),
        "pass_ms": round(sum(passes) / len(passes) * 1000, 1),
        "largest_step_deg": round(max(steps), 2),
        "fastest_joint_deg_s": round(max(speeds), 1),
        "last_write_after_stop_ms": round(late * 1000, 1),
    }
    print(json.dumps(result), flush=True)
    check(f"{interval} ms: all 18 motors move", len(by_motor) == 18)
    # One PWM count is about half a degree, so a reading may be off by that much.
    check(f"{interval} ms: no step above 3 degrees", max(steps) < 3.6)
    check(f"{interval} ms: at most 30 degrees a second", max(speeds) < 31.5)
    check(f"{interval} ms: a stop is obeyed at once", late < 0.1)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--intervals", type=int, nargs="+", default=[50, 20, 10, 5])
    parser.add_argument("--skip-behaviour", action="store_true")
    arguments = parser.parse_args()

    with tempfile.TemporaryDirectory() as folder:
        robot = Robot(folder, min(arguments.intervals))
        stream, control = Stream(), None
        try:
            control = Control()
            if not arguments.skip_behaviour:
                behaviour(robot, stream, control)
                handover(robot, stream, control)
            for interval in arguments.intervals:
                # Three passes at least, and never past the end of the travel.
                timing(robot, stream, control, interval, max(1.2, interval * 18 * 3.5 / 1000))
        finally:
            stream.close()
            if control is not None:
                control.close()
            robot.close()
            if FAILURES:
                with open(os.path.join(folder, "nodes.log"), encoding="utf-8") as handle:
                    print("--- node output ---\n" + handle.read()[-6000:])
    print("FAILED: " + ", ".join(FAILURES) if FAILURES else "all checks passed")
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())

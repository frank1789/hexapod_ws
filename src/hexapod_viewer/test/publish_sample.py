#!/usr/bin/env python3
"""Play the robot for the viewer: its pictures and every other topic, through ROS.

    publish_sample.py --fixtures <dir>               until it is stopped
    publish_sample.py --fixtures <dir> --seconds 3   for so long after somebody listens

The messages are made from the recorded frames of the gateway, so what the
viewer shows of them is known. Exits with 1 when nobody subscribed.
"""

import argparse
import json
import pathlib
import sys
import time

import rclpy
from builtin_interfaces.msg import Time
from geometry_msgs.msg import PoseStamped, Vector3
from hexapod_msgs.msg import (
    ArmTicket,
    DashboardLog,
    DashboardObstacles,
    DashboardStatus,
    GaitSettings,
    GaitState,
    JoypadState,
)
from nav_msgs.msg import Path
from sensor_msgs.msg import CompressedImage, Imu, JointState
from std_msgs.msg import Bool, String

PERIOD_S = 0.1
WAIT_S = 45.0


def track_message(data):
    track = Path()
    for x, y in zip(data["x"], data["y"]):
        pose = PoseStamped()
        pose.pose.position.x = x
        pose.pose.position.y = y
        track.poses.append(pose)
    return track


LEVELS = {"debug": 10, "info": 20, "warn": 30, "error": 40, "fatal": 50}


def log_message(data):
    lines = data["lines"]
    return DashboardLog(
        run=data["run"],
        first=data["first"],
        file=data["file"],
        problem=data["problem"],
        stamp=[
            Time(sec=line["t_ms"] // 1000, nanosec=line["t_ms"] % 1000 * 1000000) for line in lines
        ],
        level=[LEVELS[line["level"]] for line in lines],
        source=[line["source"] for line in lines],
        text=[line["text"] for line in lines],
    )


PICTURES = [
    ("/dashboard/color/compressed", "sample.jpg"),
    ("/dashboard/depth/compressed", "sample_depth.jpg"),
    ("/dashboard/infrared/compressed", "sample_infrared.jpg"),
]

# Frame -> topic, and the message the frame was made from.
SAMPLES = {
    "hud": ("/dashboard/hud", lambda data: String(data=data["text"])),
    "status": ("/dashboard/status", lambda data: DashboardStatus(**data)),
    "motion": ("/motion_enabled", lambda data: Bool(data=data["enabled"])),
    "arm_ticket": (
        "/hexapod_bridge/arm_ticket",
        lambda data: ArmTicket(ticket=int(data["ticket"]), valid_ms=data["valid_ms"]),
    ),
    "joints": ("/dashboard/joint_degrees", lambda data: JointState(**data)),
    "gait": ("/gait/state", lambda data: GaitState(**data)),
    "gait_defaults": ("/gait/defaults", lambda data: GaitSettings(**data)),
    "joypad": ("/joypad/state", lambda data: JoypadState(**data)),
    "pose_source": ("/pose_source", lambda data: String(data=data["text"])),
    "log": ("/dashboard/log", log_message),
    "track": ("/dashboard/track", track_message),
    "obstacles": ("/dashboard/obstacles", lambda data: DashboardObstacles(**data)),
    "gyro": ("/d455/gyro/sample", lambda data: Imu(angular_velocity=Vector3(**data))),
    "accel": ("/d455/accel/sample", lambda data: Imu(linear_acceleration=Vector3(**data))),
}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--fixtures", type=pathlib.Path, required=True)
    parser.add_argument("--seconds", type=float, default=float("inf"))
    arguments = parser.parse_args()

    rclpy.init()
    node = rclpy.create_node("publish_sample")
    pictures = []
    for topic, file in PICTURES:
        jpeg = (arguments.fixtures / file).read_bytes()
        publisher = node.create_publisher(CompressedImage, topic, 1)
        pictures.append((publisher, CompressedImage(format="jpeg", data=jpeg)))
    samples = []
    for name, (topic, to_message) in SAMPLES.items():
        frame = json.loads((arguments.fixtures / f"{name}.json").read_text(encoding="utf-8"))
        message = to_message(frame["data"])
        samples.append((node.create_publisher(type(message), topic, 10), message))

    heard_at = None
    started_at = time.monotonic()
    while heard_at is None or time.monotonic() - heard_at < arguments.seconds:
        if heard_at is None and pictures[0][0].get_subscription_count():
            heard_at = time.monotonic()
        if heard_at is None and time.monotonic() - started_at > WAIT_S:
            print("publish_sample: FAILED: nobody subscribed", file=sys.stderr)
            return 1
        for publisher, picture in pictures:
            picture.header.stamp = node.get_clock().now().to_msg()
            publisher.publish(picture)
        for publisher, message in samples:
            publisher.publish(message)
        time.sleep(PERIOD_S)
    return 0


if __name__ == "__main__":
    sys.exit(main())

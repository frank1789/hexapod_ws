#!/usr/bin/env python3
"""Play the robot for the viewer: a picture, a text and a status, through ROS.

    publish_sample.py --picture sample.jpg               until it is stopped
    publish_sample.py --picture sample.jpg --seconds 3   for so long after somebody listens

Exits with 1 when nobody subscribed.
"""

import argparse
import pathlib
import sys
import time

import rclpy
from hexapod_msgs.msg import DashboardStatus
from sensor_msgs.msg import CompressedImage
from std_msgs.msg import String

PERIOD_S = 0.1
WAIT_S = 45.0
TEXT = "ARMED\n\nTRIPOD\n"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--picture", type=pathlib.Path, required=True)
    parser.add_argument("--seconds", type=float, default=float("inf"))
    arguments = parser.parse_args()

    rclpy.init()
    node = rclpy.create_node("publish_sample")
    pictures = node.create_publisher(CompressedImage, "/dashboard/color/compressed", 1)
    texts = node.create_publisher(String, "/dashboard/hud", 10)
    states = node.create_publisher(DashboardStatus, "/dashboard/status", 10)
    picture = CompressedImage(format="jpeg", data=arguments.picture.read_bytes())

    heard_at = None
    started_at = time.monotonic()
    while heard_at is None or time.monotonic() - heard_at < arguments.seconds:
        if heard_at is None and pictures.get_subscription_count():
            heard_at = time.monotonic()
        if heard_at is None and time.monotonic() - started_at > WAIT_S:
            print("publish_sample: FAILED: nobody subscribed", file=sys.stderr)
            return 1
        picture.header.stamp = node.get_clock().now().to_msg()
        pictures.publish(picture)
        texts.publish(String(data=TEXT))
        states.publish(DashboardStatus())
        time.sleep(PERIOD_S)
    return 0


if __name__ == "__main__":
    sys.exit(main())

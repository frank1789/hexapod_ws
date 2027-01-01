#!/usr/bin/env python3
"""Record some pictures of the depth camera of the robot, which has to stand still.

Needs ROS. tools/splat/capture.sh runs it in the container of the station. It reads topics and
nothing else, for as long as it takes to have them, and ends with 1 and the reason if something
is missing or unknown; then there is no recording. See doc/splat-from-camera.md.
"""

import argparse
import sys
import time

import rclpy
from camera_recording import Collector, RecordingError
from rclpy.executors import ExternalShutdownException
from rclpy.node import Node
from rclpy.parameter import Parameter
from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy, qos_profile_sensor_data
from realsense2_camera_msgs.msg import Extrinsics
from sensor_msgs.msg import CameraInfo, Image, Imu

GRAVITY_SAMPLES = 50


def topics_of(camera, with_gravity):
    """Say what is read, by the name the sheet gives it."""
    topics = {
        "depth": f"{camera}/depth/image_rect_raw",
        "depth_info": f"{camera}/depth/camera_info",
        "colour": f"{camera}/color/image_raw",
        "colour_info": f"{camera}/color/camera_info",
        "depth_to_colour": f"{camera}/extrinsics/depth_to_color",
    }
    if with_gravity:
        topics["acceleration"] = f"{camera}/accel/sample"
        topics["depth_to_accelerometer"] = f"{camera}/extrinsics/depth_to_accel"
    return topics


def listen(collector, topics, timeout_s):
    """Fill the collector, or raise with what did not arrive in time."""
    once_for_all = QoSProfile(
        depth=1,
        reliability=ReliabilityPolicy.RELIABLE,
        durability=DurabilityPolicy.TRANSIENT_LOCAL,
    )
    kinds = {
        "depth": (Image, qos_profile_sensor_data),
        "depth_info": (CameraInfo, qos_profile_sensor_data),
        "colour": (Image, qos_profile_sensor_data),
        "colour_info": (CameraInfo, qos_profile_sensor_data),
        "depth_to_colour": (Extrinsics, once_for_all),
        "acceleration": (Imu, qos_profile_sensor_data),
        "depth_to_accelerometer": (Extrinsics, once_for_all),
    }
    node = Node(
        "hexapod_splat_capture",
        enable_rosout=False,
        start_parameter_services=False,
        # Otherwise it offers a service of its own to the graph of the robot.
        parameter_overrides=[Parameter("start_type_description_service", value=False)],
    )
    try:
        for name, topic in topics.items():
            kind, qos = kinds[name]
            node.create_subscription(kind, topic, getattr(collector, f"add_{name}"), qos)
        end = time.monotonic() + timeout_s
        while collector.missing():
            if time.monotonic() > end:
                missing = "; ".join(collector.missing())
                raise RecordingError(f"after {timeout_s:g} s there is still missing: {missing}")
            rclpy.spin_once(node, timeout_sec=0.1)
    finally:
        node.destroy_node()


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", help="a new folder for the recording")
    parser.add_argument("--camera", default="/d455", help="what the topics begin with")
    parser.add_argument("--pictures", type=int, default=30, help="of depth, and of colour")
    parser.add_argument("--timeout", type=float, default=15.0, help="in seconds")
    parser.add_argument(
        "--without-gravity",
        action="store_true",
        help="leave the accelerometer out, for a camera started without its IMU",
    )
    options = parser.parse_args()
    topics = topics_of(options.camera, not options.without_gravity)
    samples = 0 if options.without_gravity else GRAVITY_SAMPLES
    rclpy.init()
    try:
        collector = Collector(options.pictures, samples)
        began = time.monotonic()
        listen(collector, topics, options.timeout)
        print(f"heard everything in {time.monotonic() - began:.1f} s", file=sys.stderr)
        collector.write(options.folder, topics)
    except (RecordingError, OSError) as error:
        print(f"capture_recording: {error}", file=sys.stderr)
        return 1
    except (KeyboardInterrupt, ExternalShutdownException):
        print("capture_recording: stopped, nothing was written", file=sys.stderr)
        return 1
    finally:
        rclpy.try_shutdown()
    return 0


if __name__ == "__main__":
    sys.exit(main())

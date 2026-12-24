# -*- coding: utf-8 -*-
"""Launch Intel RealSense D455 depth camera for hexapod robot.

The camera launch is designed to gracefully handle the case where the camera
is not connected. If the camera is missing, a warning is logged but the launch
continues without crashing ROS.
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, LogInfo
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    """Generate launch description for RealSense D455 camera."""

    # Declare launch arguments
    enable_camera_arg = DeclareLaunchArgument(
        "enable_camera",
        default_value="true",
        description="Enable RealSense D455 camera. Set to false to skip camera launch.",
    )

    enable_rgb_arg = DeclareLaunchArgument(
        "enable_rgb", default_value="true", description="Enable RGB camera stream"
    )

    enable_depth_arg = DeclareLaunchArgument(
        "enable_depth", default_value="true", description="Enable depth camera stream"
    )

    enable_imu_arg = DeclareLaunchArgument(
        "enable_imu",
        default_value="true",
        description="Enable the accelerometer and gyroscope, combined on <camera_name>/imu",
    )

    camera_name_arg = DeclareLaunchArgument(
        "camera_name", default_value="d455", description="Camera name prefix for topics"
    )

    # RealSense camera node - only launch if enable_camera is true
    realsense_camera = Node(
        condition=IfCondition(LaunchConfiguration("enable_camera")),
        package="realsense2_camera",
        executable="realsense2_camera_node",
        name=LaunchConfiguration("camera_name"),
        namespace="",
        parameters=[
            {
                "enable_color": LaunchConfiguration("enable_rgb"),
                "enable_depth": LaunchConfiguration("enable_depth"),
                "enable_infra1": False,
                "enable_infra2": False,
                # These two are depth_module.profile and rgb_camera.profile in
                # realsense2_camera up to 4.51. This image ships a later one, where
                # the old names are accepted, never read, and silently do nothing:
                # `ros2 param get /d455 rgb_camera.profile` answers "Parameter not
                # set" while the camera streams 1280x720, its default, rather than
                # the 640x480 asked for here. The depth line looked as if it worked
                # only because 848x480x30 happens to be the default too.
                "depth_module.depth_profile": "848x480x30",
                "rgb_camera.color_profile": "640x480x30",
                "align_depth.enable": True,
                # On the Raspberry Pi OS kernel these work only with librealsense
                # built for the RSUSB backend, which docker/Dockerfile does. With the
                # packaged library the node logs "IMU is disabled" and carries on.
                "enable_gyro": LaunchConfiguration("enable_imu"),
                "enable_accel": LaunchConfiguration("enable_imu"),
                # 1 puts the latest accelerometer value in every gyroscope message, so
                # that one sensor_msgs/msg/Imu carries both. Not 2, interpolation: the
                # IMU sometimes pauses, and the one run with wrong accelerations used
                # 2 and had such a pause. See doc/vision.md.
                "unite_imu_method": 1,
                "initial_reset": True,
            }
        ],
        output="screen",
        # ROS will restart the node if it crashes, but won't fail the entire system
        respawn=False,
        respawn_delay=2.0,
    )

    camera_disabled_info = LogInfo(
        condition=IfCondition(LaunchConfiguration("enable_camera")),
        msg="Launching Intel RealSense D455 camera...",
    )

    return LaunchDescription(
        [
            enable_camera_arg,
            enable_rgb_arg,
            enable_depth_arg,
            enable_imu_arg,
            camera_name_arg,
            camera_disabled_info,
            realsense_camera,
        ]
    )

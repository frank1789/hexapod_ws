# -*- coding: utf-8 -*-
"""Make the two pictures of the camera light enough for the dashboard.

The camera publishes what the sensor gives it and nothing else: 640x480 colour
at 28 MB/s and 848x480 depth at 24 MB/s. A viewer on a slow link cannot take
either. This runs where the viewer connects, next to the dashboard, and turns
them into two topics it can:

    /d455/color/image_raw       ->  dashboard/color/compressed   JPEG, every picture
    /d455/depth/image_rect_raw  ->  dashboard/depth_preview      16UC1, a quarter of
                                                                 the pixels, 5 Hz

With the depth preview goes `dashboard/obstacles`, for the viewer to draw over
it: the place and the distance of each part of the depth picture with
something nearer than `obstacle_distance_m`. It lies over the depth
preview, not over the colour picture, and it is not a map.

All subscribe to the camera only while somebody subscribes to them, so a
dashboard nobody looks at pulls no picture off the robot.

The colour side is `republish` of `image_transport` with the compressed plugin;
the depth side is `hexapod_depth_preview_node` of this package, because the
plugin cannot write sixteen bits as JPEG and a PNG of every depth picture costs
more than this machine has.
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "color_topic",
                default_value="/d455/color/image_raw",
                description="the colour picture of the camera",
            ),
            DeclareLaunchArgument(
                "color_jpeg_quality",
                default_value="80",
                description="JPEG quality of the colour preview, 1 to 100",
            ),
            DeclareLaunchArgument(
                "depth_topic",
                default_value="/d455/depth/image_rect_raw",
                description="the depth picture of the camera, 16UC1 in millimetres",
            ),
            DeclareLaunchArgument(
                "depth_rate_hz",
                default_value="5.0",
                description="depth pictures a second that reach the dashboard",
            ),
            DeclareLaunchArgument(
                "depth_decimation",
                default_value="2",
                description="one depth pixel in so many, each way (1 keeps them all)",
            ),
            DeclareLaunchArgument(
                "obstacle_distance_m",
                default_value="0.6",
                description="a part of the depth picture nearer than this is an obstacle, metres",
            ),
            Node(
                package="image_transport",
                executable="republish",
                name="color_preview",
                output="screen",
                respawn=True,
                respawn_delay=2.0,
                parameters=[
                    {
                        "in_transport": "raw",
                        "out_transport": "compressed",
                        "out.compressed.jpeg_quality": ParameterValue(
                            LaunchConfiguration("color_jpeg_quality"), value_type=int
                        ),
                    }
                ],
                remappings=[
                    ("in", LaunchConfiguration("color_topic")),
                    ("out/compressed", "dashboard/color/compressed"),
                ],
            ),
            Node(
                package="hexapod_perception",
                executable="hexapod_depth_preview_node",
                name="depth_preview",
                output="screen",
                respawn=True,
                respawn_delay=2.0,
                parameters=[
                    {
                        "input_topic": LaunchConfiguration("depth_topic"),
                        "output_topic": "dashboard/depth_preview",
                        "rate_hz": ParameterValue(
                            LaunchConfiguration("depth_rate_hz"), value_type=float
                        ),
                        "decimation": ParameterValue(
                            LaunchConfiguration("depth_decimation"), value_type=int
                        ),
                        "obstacle_topic": "dashboard/obstacles",
                        "obstacle_distance_m": ParameterValue(
                            LaunchConfiguration("obstacle_distance_m"), value_type=float
                        ),
                    }
                ],
            ),
        ]
    )

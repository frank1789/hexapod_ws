# -*- coding: utf-8 -*-
"""Make the pictures of the camera light enough for the dashboard.

The camera publishes what the sensor gives it and nothing else: 640x480 colour
at 28 MB/s, 848x480 depth at 24 MB/s, and infrared of that size at 12 MB/s if
it is on. A viewer on a slow link cannot take any. This runs where the viewer
connects, next to the dashboard, and turns them into topics it can:

    /d455/color/image_raw          ->  dashboard/color/compressed     JPEG, every picture
    /d455/depth/image_rect_raw     ->  dashboard/depth/compressed     JPEG in false colour,
                                                                      laid over the colour
                                                                      picture, a quarter of
                                                                      its pixels, 5 Hz
    /d455/infra1/image_rect_raw    ->  dashboard/infrared/compressed  JPEG, laid over the
                                                                      colour picture by the
                                                                      depth, the same pixels,
                                                                      5 Hz
    /d455/depth/image_rect_raw     ->  dashboard/depth_preview        16UC1, millimetres,
                                                                      the same pixels as
                                                                      the coloured, 5 Hz

The two lenses sit 6 cm apart and see other fields. With `depth_alignment`, on by
default, the depth is turned into what the colour lens would have seen of it, out of the
calibration the camera publishes: /d455/depth/camera_info, /d455/color/camera_info and
/d455/extrinsics/depth_to_color. **Until all three have come there is no depth and there
are no obstacles**, and the log says which is missing. Off, both are as the depth lens
saw them. `depth_topic` must be the raw depth: what the camera node aligned itself is
refused while this is on.

The infrared picture comes from the lens the depth is computed in. Each of its pixels goes
where the depth of the same pixel, in the picture with the same stamp, goes. **Violet is no
depth, so no place**, and it comes as often as the depth, whatever `infrared_rate_hz` allows.
Off, it is grey, without holes, as its lens saw it, 10 Hz.

The colours of the depth run from dark blue at `depth_near_m` over cyan and
yellow to dark red at `depth_far_m` and beyond. **Black is no data.** The
gateway tells the viewer the two distances for its legend, so it has to be
started with the same ones: hexapod.launch.py does that.

With the depth preview goes `dashboard/obstacles`, for the viewer to draw over
it: the place and the distance of each part of the depth picture with
something nearer than `obstacle_distance_m`. It lies over the depth preview, so over
the colour picture while that is aligned, and it is not a map.

All subscribe to the camera only while somebody subscribes to them, so a
dashboard nobody looks at pulls no picture off the robot.

`hexapod_depth_preview_node` of this package makes the depth and the infrared
small, slow and coloured, and `republish` of `image_transport` makes the JPEG,
one process a picture. JPEG and not PNG: of the coloured depth at this size a
JPEG of quality 80 took 1.1 ms and 15 kB, a PNG 6.8 ms and 32 kB (one core of a
LattePanda 3 Delta).
"""

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def _as_jpeg(name, source, topic, quality):
    """Republish a raw picture as `<topic>/compressed`, while somebody reads that."""
    return Node(
        package="image_transport",
        executable="republish",
        name=name,
        output="screen",
        respawn=True,
        respawn_delay=2.0,
        parameters=[
            {
                "in_transport": "raw",
                "out_transport": "compressed",
                "out.compressed.jpeg_quality": ParameterValue(
                    LaunchConfiguration(quality), value_type=int
                ),
            }
        ],
        remappings=[("in", source), ("out/compressed", f"{topic}/compressed")],
    )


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
                "depth_alignment",
                default_value="true",
                description="lay the depth, the obstacles and the infrared over the colour picture",
            ),
            DeclareLaunchArgument(
                "depth_rate_hz",
                default_value="5.0",
                description="depth pictures a second that reach the dashboard",
            ),
            DeclareLaunchArgument(
                "depth_decimation",
                default_value="2",
                description="one pixel of depth and infrared in so many, each way (1: all)",
            ),
            DeclareLaunchArgument(
                "depth_near_m",
                default_value="0.3",
                description="drawn at the near end of the colours, dark blue, metres",
            ),
            DeclareLaunchArgument(
                "depth_far_m",
                default_value="4.0",
                description="drawn at the far end of the colours, dark red, metres",
            ),
            DeclareLaunchArgument(
                "depth_jpeg_quality",
                default_value="80",
                description="JPEG quality of the coloured depth, 1 to 100",
            ),
            DeclareLaunchArgument(
                "infrared_topic",
                default_value="/d455/infra1/image_rect_raw",
                description="the infrared picture the depth is computed from, mono8",
            ),
            DeclareLaunchArgument(
                "infrared_rate_hz",
                default_value="10.0",
                description="infrared pictures a second that reach the dashboard, at most; "
                "aligned, not more than depth_rate_hz",
            ),
            DeclareLaunchArgument(
                "infrared_jpeg_quality",
                default_value="80",
                description="JPEG quality of the infrared picture, 1 to 100",
            ),
            DeclareLaunchArgument(
                "obstacle_distance_m",
                default_value="0.6",
                description="a part of the depth picture nearer than this is an obstacle, metres",
            ),
            _as_jpeg(
                "color_preview",
                LaunchConfiguration("color_topic"),
                "dashboard/color",
                "color_jpeg_quality",
            ),
            _as_jpeg("depth_layer", "dashboard/depth", "dashboard/depth", "depth_jpeg_quality"),
            _as_jpeg(
                "infrared_layer",
                "dashboard/infrared",
                "dashboard/infrared",
                "infrared_jpeg_quality",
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
                        "depth_alignment": ParameterValue(
                            LaunchConfiguration("depth_alignment"), value_type=bool
                        ),
                        "output_topic": "dashboard/depth_preview",
                        "colour_topic": "dashboard/depth",
                        "near_m": ParameterValue(
                            LaunchConfiguration("depth_near_m"), value_type=float
                        ),
                        "far_m": ParameterValue(
                            LaunchConfiguration("depth_far_m"), value_type=float
                        ),
                        "infrared_input_topic": LaunchConfiguration("infrared_topic"),
                        "infrared_topic": "dashboard/infrared",
                        "infrared_rate_hz": ParameterValue(
                            LaunchConfiguration("infrared_rate_hz"), value_type=float
                        ),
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

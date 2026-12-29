# -*- coding: utf-8 -*-
"""Serve the camera topics over RTSP, HLS and WebRTC.

This starts one process: MediaMTX. It listens, and on the first viewer it runs
`hexapod-stream` for the path being requested, which subscribes to the topic and
feeds an ffmpeg. Nothing encodes until somebody watches.

    rtsp://<host>:8554/color     rtsp://<host>:8554/depth
    http://<host>:8889/color/    http://<host>:8889/depth/     (browser)

The camera is a separate switch. Starting this without `with_camera:=true`
brings the server up over topics that nobody publishes: the paths exist, and a
viewer asking for one gets a command that finds no images and gives up. That is
a deliberate ordering rather than an error to guard against — the server is
cheap, and it means the camera can come and go underneath it.

ffmpeg is told how many pictures a second to expect, and dates them by that. So
`depth_profile` and `color_profile` have to be those the camera was started with,
here on the station too: with another rate the video runs too fast or too slow, and
the stream node warns. A profile the camera does not have ends the launch.
HEXAPOD_STREAM_FPS, when it is set, goes before both.

The service runs on the host's network, so the ports of config/mediamtx.yml
are ports of the machine.
"""

import importlib.util
import os
from pathlib import Path

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, ExecuteProcess, OpaqueFunction
from launch.conditions import IfCondition
from launch.substitutions import LaunchConfiguration


def _camera_profiles():
    """Load the profiles from the file beside this one, which is in no Python package."""
    path = Path(__file__).with_name("camera_profiles.py")
    spec = importlib.util.spec_from_file_location("camera_profiles", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


profiles_of_camera = _camera_profiles()


def stream_rates(depth_profile, color_profile, fps):
    """Give the variables config/mediamtx.yml hands to ffmpeg, one for each path."""
    rates = {
        "HEXAPOD_STREAM_DEPTH_FPS": profiles_of_camera.rate_of(
            profiles_of_camera.checked_depth(depth_profile)
        ),
        "HEXAPOD_STREAM_COLOR_FPS": profiles_of_camera.rate_of(
            profiles_of_camera.checked_color(color_profile)
        ),
    }
    return dict.fromkeys(rates, fps) if fps else rates


def _start_server(context):
    config = os.path.join(
        get_package_share_directory("hexapod_perception"),
        "config",
        "mediamtx.yml",
    )

    rates = stream_rates(
        LaunchConfiguration("depth_profile").perform(context),
        LaunchConfiguration("color_profile").perform(context),
        os.environ.get("HEXAPOD_STREAM_FPS", ""),
    )
    return [
        ExecuteProcess(
            cmd=["mediamtx", config],
            name="mediamtx",
            output="screen",
            additional_env=rates,
            # The server holds no state worth preserving and the streams it
            # serves are re-created on demand, so restarting it is always
            # safe and always the right answer.
            respawn=True,
            respawn_delay=2.0,
        )
    ]


def generate_launch_description():
    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "with_streaming",
                default_value="true",
                description="start the RTSP server for the camera topics",
            ),
            DeclareLaunchArgument(
                "depth_profile",
                default_value="848x480x30",
                description="the profile the camera sends its depth in, for the rate of the video",
            ),
            DeclareLaunchArgument(
                "color_profile",
                default_value="640x480x30",
                description="the same for the colour picture",
            ),
            OpaqueFunction(
                function=_start_server,
                condition=IfCondition(LaunchConfiguration("with_streaming")),
            ),
        ]
    )

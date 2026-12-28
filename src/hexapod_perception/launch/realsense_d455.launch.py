# -*- coding: utf-8 -*-
"""Launch Intel RealSense D455 depth camera for hexapod robot.

The camera launch is designed to gracefully handle the case where the camera
is not connected. If the camera is missing, a warning is logged but the launch
continues without crashing ROS.
"""

from typing import List

from launch import LaunchDescription
from launch.actions import (
    DeclareLaunchArgument,
    EmitEvent,
    LogInfo,
    OpaqueFunction,
    RegisterEventHandler,
)
from launch.conditions import IfCondition
from launch.event_handlers import OnProcessExit
from launch.events import Shutdown
from launch.substitutions import LaunchConfiguration, PythonExpression
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.actions import Node

# The presets of the depth, by the numbers realsense2_camera 4.59.2 lists for a D455 in
# `ros2 param describe /d455 depth_module.visual_preset`. It also lists 0, Custom: that is what
# the camera reports as it starts, and AS_IS leaves it there.
AS_IS = "as_is"
DEPTH_PRESETS = {
    "default": 1,
    "hand": 2,
    "high_accuracy": 3,
    "high_density": 4,
    "medium_density": 5,
    "edge_enhancement": 7,
}

# The profiles of each stream, width x height x pictures a second: those realsense2_camera 4.59.2
# lists for a D455 on USB 3 in `ros2 param describe /d455 depth_module.depth_profile` and
# `rgb_camera.color_profile`. The node answers one it does not know with a line in the log and
# its own default, so it is refused here.


def _profiles(rates_of):
    return {f"{size}x{rate}" for size, rates in rates_of.items() for rate in rates}


DEPTH_PROFILES = _profiles(
    {
        "1280x720": (5, 15, 30),
        "848x480": (5, 15, 30, 60, 90),
        "848x100": (100,),
        "640x480": (5, 15, 30, 60, 90),
        "640x360": (5, 15, 30, 60, 90),
        "480x270": (5, 15, 30, 60, 90),
        "424x240": (5, 15, 30, 60, 90),
        "256x144": (90,),
    }
)
# The infrared is the picture the depth is computed from, and has to have its profile. Tried on
# 28 December 2026: asked for another rate the camera gave the depth at that of the infrared, 30
# instead of 15, while the node logged 15; asked for another size it gave no infrared at all.
INFRARED_PROFILES = DEPTH_PROFILES - {"256x144x90"}
COLOR_PROFILES = _profiles(
    {
        "1280x800": (5, 10, 15, 30),
        "1280x720": (5, 10, 15, 30),
        "848x480": (5, 15, 30, 60),
        "640x480": (5, 15, 30, 60),
        "640x360": (5, 15, 30, 60, 90),
        "480x270": (5, 15, 30, 60, 90),
        "424x240": (5, 15, 30, 60, 90),
    }
)


def _by_size(profile):
    return [int(number) for number in profile.split("x")]


def _checked(argument, profile, known):
    if profile not in known:
        names = ", ".join(sorted(known, key=_by_size))
        raise ValueError(f"{argument} is '{profile}', not one of: {names}")
    return profile


def profile_parameters(depth, color, with_infrared):
    """Give the parameters of the camera node that set the size and the rate of each stream."""
    parameters = {
        "depth_module.depth_profile": _checked("depth_profile", depth, DEPTH_PROFILES),
        "rgb_camera.color_profile": _checked("color_profile", color, COLOR_PROFILES),
    }
    if with_infrared:
        parameters["depth_module.infra_profile"] = _checked(
            "depth_profile with the infrared on", depth, INFRARED_PROFILES
        )
    return parameters


def preset_parameters(name):
    """Give the parameters of the camera node that set a depth preset; none for AS_IS."""
    if name == AS_IS:
        return {}
    if name not in DEPTH_PRESETS:
        known = ", ".join([AS_IS, *DEPTH_PRESETS])
        raise ValueError(f"depth_preset is '{name}', not one of: {known}")
    # The node declares it as an integer and refuses text.
    return {"depth_module.visual_preset": DEPTH_PRESETS[name]}


def _start_camera(context):
    """Start the camera node with the preset and the profiles asked for."""

    def given(name):
        return LaunchConfiguration(name).perform(context)

    with_infrared = IfCondition(LaunchConfiguration("enable_infrared")).evaluate(context)
    # These are depth_module.profile and rgb_camera.profile in realsense2_camera
    # up to 4.51. This image ships a later one, where the old names are accepted,
    # never read, and silently do nothing: `ros2 param get /d455 rgb_camera.profile`
    # answers "Parameter not set" while the camera streams 1280x720, its default,
    # rather than the 640x480 asked for here. The depth line looked as if it worked
    # only because 848x480x30 happens to be the default too.
    profiles = profile_parameters(given("depth_profile"), given("color_profile"), with_infrared)
    camera = Node(
        package="realsense2_camera",
        executable="realsense2_camera_node",
        name=LaunchConfiguration("camera_name"),
        namespace="",
        parameters=[
            {
                "enable_color": LaunchConfiguration("enable_rgb"),
                "enable_depth": LaunchConfiguration("enable_depth"),
                "enable_infra1": LaunchConfiguration("enable_infrared"),
                "enable_infra2": False,
                # Named in both cases, never left to the default. Where the
                # kernel has the HID sensor drivers (an x86 PC, not Raspberry
                # Pi OS) the node opens the motion module unasked; without
                # write access to its IIO files it then gives up the whole
                # camera with "Failed to open scan_element", colour and depth
                # included. enable_imu:=true needs that access: compose.imu.yaml.
                "enable_gyro": LaunchConfiguration("enable_imu"),
                "enable_accel": LaunchConfiguration("enable_imu"),
                **profiles,
                # Off unless asked for. Aligning warps every depth picture onto
                # the colour one inside this node, on the machine that holds the
                # camera, whether or not anybody reads the result.
                "align_depth.enable": LaunchConfiguration("align_depth"),
                "initial_reset": True,
                **preset_parameters(given("depth_preset")),
            }
        ],
        output="screen",
        # ROS will restart the node if it crashes, but won't fail the entire system
        respawn=False,
        respawn_delay=2.0,
    )
    return [camera]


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
        default_value="false",
        description="Publish the gyroscope and the accelerometer (needs access to the IIO files)",
    )

    align_depth_arg = DeclareLaunchArgument(
        "align_depth",
        default_value="false",
        description="Also publish depth warped onto the colour picture (costs CPU here)",
    )

    enable_infrared_arg = DeclareLaunchArgument(
        "enable_infrared",
        default_value="false",
        description="Publish the left infrared picture, which is what the depth is computed from",
    )

    depth_preset_arg = DeclareLaunchArgument(
        "depth_preset",
        default_value=AS_IS,
        description="How the camera computes the depth: " + ", ".join([AS_IS, *DEPTH_PRESETS]),
    )

    depth_profile_arg = DeclareLaunchArgument(
        "depth_profile",
        default_value="848x480x30",
        description="Width x height x pictures a second of the depth and of the infrared "
        "picture, one the camera lists",
    )

    color_profile_arg = DeclareLaunchArgument(
        "color_profile",
        default_value="640x480x30",
        description="The same for the colour picture",
    )

    watchdog_timeout_arg = DeclareLaunchArgument(
        "watchdog_timeout_s",
        default_value="0",
        description="End this whole launch when the camera, once streaming, is silent "
        "for so many seconds; 0 leaves the watchdog out",
    )

    camera_name_arg = DeclareLaunchArgument(
        "camera_name", default_value="d455", description="Camera name prefix for topics"
    )

    # A function, because a preset that is left as it is must not be given to the node at all,
    # and a wrong name has to end the launch.
    realsense_camera = OpaqueFunction(
        function=_start_camera, condition=IfCondition(LaunchConfiguration("enable_camera"))
    )

    # The camera can stop delivering while its node stays up and says nothing:
    # seen on 27 December 2026, forty-nine minutes of silence after two
    # "Incomplete video frame detected". Nothing in the node recovers from it,
    # and a restart, which resets the device, does. The watchdog exits when
    # pictures that were arriving stop, on either stream, and its exit ends the launch, so that
    # whatever supervises it starts the camera again: `restart:` in compose.
    #
    # It ends *everything* this launch started. That is right for the camera
    # service, which runs nothing else, and wrong next to the servos, which is
    # why it is off unless a timeout is given.
    watchdog = Node(
        condition=IfCondition(
            PythonExpression(["float('", LaunchConfiguration("watchdog_timeout_s"), "') > 0"])
        ),
        package="hexapod_perception",
        executable="hexapod_camera_watchdog_node",
        name="camera_watchdog",
        output="screen",
        parameters=[
            {
                # Both streams: the colour has stopped while the depth went on.
                "topics": ParameterValue(
                    [
                        "['/",
                        LaunchConfiguration("camera_name"),
                        "/depth/camera_info', '/",
                        LaunchConfiguration("camera_name"),
                        "/color/camera_info']",
                    ],
                    value_type=List[str],
                ),
                "timeout_s": ParameterValue(
                    LaunchConfiguration("watchdog_timeout_s"), value_type=float
                ),
            }
        ],
    )
    restart_on_stall = RegisterEventHandler(
        OnProcessExit(
            target_action=watchdog,
            on_exit=[EmitEvent(event=Shutdown(reason="the camera watchdog exited"))],
        )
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
            align_depth_arg,
            enable_infrared_arg,
            depth_preset_arg,
            depth_profile_arg,
            color_profile_arg,
            watchdog_timeout_arg,
            camera_name_arg,
            camera_disabled_info,
            realsense_camera,
            watchdog,
            restart_on_stall,
        ]
    )

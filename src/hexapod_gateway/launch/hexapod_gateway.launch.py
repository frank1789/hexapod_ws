"""Serve the dashboard to viewers: a web page and a WebSocket, on one TCP port.

A viewer on a private network or on Tailscale can also arm the robot, stop it and change its
walk. It can never send a pose. HEXAPOD_GATEWAY_COMMANDS=false takes all of that away.

HEXAPOD_GATEWAY_ADDRESS, HEXAPOD_GATEWAY_PORT, HEXAPOD_GATEWAY_HOSTS (names, with commas
between them), HEXAPOD_GATEWAY_COMMANDS and HEXAPOD_GATEWAY_POINTS_FILE (a point cloud of the
room, none by default) win over config/gateway.yaml.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def _names(raw):
    return [name.strip() for name in raw.split(",")]


def _as_bool(text):
    lowered = text.strip().lower()
    if lowered in ("1", "true", "yes", "on"):
        return True
    if lowered in ("0", "false", "no", "off"):
        return False
    raise ValueError("it is neither true nor false")


# Environment variable -> (parameter name, how to read it).
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_GATEWAY_ADDRESS": ("address", str),
    "HEXAPOD_GATEWAY_PORT": ("port", int),
    "HEXAPOD_GATEWAY_HOSTS": ("allowed_hosts", _names),
    "HEXAPOD_GATEWAY_COMMANDS": ("allow_commands", _as_bool),
    "HEXAPOD_GATEWAY_POINTS_FILE": ("points_file", str),
}


def environment_overrides():
    """Collect the overrides; a variable that cannot be read is an error."""
    overrides = {}
    for variable, (parameter, convert) in _ENVIRONMENT_OVERRIDES.items():
        raw = os.environ.get(variable, "")
        if raw == "":
            continue
        try:
            overrides[parameter] = convert(raw)
        except ValueError as error:
            raise ValueError(f"{variable}={raw!r} could not be read: {error}") from error
    return overrides


def generate_launch_description():
    parameters = os.path.join(
        get_package_share_directory("hexapod_gateway"), "config", "gateway.yaml"
    )
    of_the_preview = {
        name: ParameterValue(LaunchConfiguration(name), value_type=kind)
        for name, kind in (
            ("depth_near_m", float),
            ("depth_far_m", float),
            ("depth_alignment", bool),
        )
    }
    return LaunchDescription(
        [
            # The gateway only passes them on: camera_preview.launch.py is what draws with them.
            DeclareLaunchArgument(
                "depth_near_m",
                default_value="0.3",
                description="the near end of the colours of the depth layer, metres",
            ),
            DeclareLaunchArgument(
                "depth_far_m",
                default_value="4.0",
                description="the far end of the colours of the depth layer, metres",
            ),
            DeclareLaunchArgument(
                "depth_alignment",
                default_value="true",
                description="whether the preview lays the depth over the colour picture",
            ),
            Node(
                package="hexapod_gateway",
                executable="hexapod_gateway_node",
                name="hexapod_gateway",
                output="screen",
                respawn=True,
                respawn_delay=2.0,
                parameters=[parameters, of_the_preview, environment_overrides()],
            ),
        ]
    )

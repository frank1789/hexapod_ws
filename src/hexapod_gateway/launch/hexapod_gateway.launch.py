"""Serve the dashboard to viewers: a web page and a WebSocket, on one TCP port.

The gateway only listens to the robot. It offers no topic, no service and no action, and
throws away what a viewer sends, so it is not a second way to move the robot.

HEXAPOD_GATEWAY_ADDRESS, HEXAPOD_GATEWAY_PORT and HEXAPOD_GATEWAY_HOSTS (names, with commas
between them) win over config/gateway.yaml.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def _names(raw):
    return [name.strip() for name in raw.split(",")]


# Environment variable -> (parameter name, how to read it).
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_GATEWAY_ADDRESS": ("address", str),
    "HEXAPOD_GATEWAY_PORT": ("port", int),
    "HEXAPOD_GATEWAY_HOSTS": ("allowed_hosts", _names),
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
    return LaunchDescription(
        [
            Node(
                package="hexapod_gateway",
                executable="hexapod_gateway_node",
                name="hexapod_gateway",
                output="screen",
                respawn=True,
                respawn_delay=2.0,
                parameters=[parameters, environment_overrides()],
            ),
        ]
    )

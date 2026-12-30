"""Write down what happens on the ROS graph of the robot, to files and for the viewer.

It listens, and publishes dashboard/log for the panel of the viewer: nothing else. See
doc/logging.md for what is in the files and tools/robot_log/robot_log.py for reading them.

The files go to HEXAPOD_LOGGER_DIRECTORY, or to ~/.ros/hexapod_log. HEXAPOD_LOGGER_TOTAL_MB and
HEXAPOD_LOGGER_DATA_RATE_HZ win over config/logger.yaml.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node

# Environment variable -> (parameter name, how to read it).
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_LOGGER_TOTAL_MB": ("total_mb", int),
    "HEXAPOD_LOGGER_DATA_RATE_HZ": ("data_rate_hz", float),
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
        get_package_share_directory("hexapod_logger"), "config", "logger.yaml"
    )
    directory = os.environ.get("HEXAPOD_LOGGER_DIRECTORY") or os.path.expanduser(
        "~/.ros/hexapod_log"
    )
    return LaunchDescription(
        [
            Node(
                package="hexapod_logger",
                executable="hexapod_logger_node",
                name="hexapod_logger",
                output="screen",
                respawn=True,
                respawn_delay=5.0,
                parameters=[parameters, {"directory": directory}, environment_overrides()],
            ),
        ]
    )

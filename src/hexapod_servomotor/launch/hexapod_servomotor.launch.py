"""Launch the servomotor node alone, with the parameters from config/.

The three values worth changing between runs can come from the environment, which
is how docker compose configures the container: a HEXAPOD_SERVO_* variable listed
below wins over the matching entry in servoconfiguration.yaml.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node

# Environment variable -> (parameter name, how to read it).
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_SERVO_WRITE_INTERVAL_MS": ("stream_write_interval_ms", int),
    "HEXAPOD_SERVO_MIN_WRITE_INTERVAL_MS": ("min_write_interval_ms", int),
    "HEXAPOD_SERVO_MAX_JOINT_SPEED_DEG_S": ("max_joint_speed_deg_s", float),
}


def environment_overrides():
    """Collect the parameter overrides the environment asks for.

    A variable that is set but cannot be read is an error: continuing with the
    file value would run the robot on a configuration nobody asked for.
    """
    overrides = {}
    for variable, (parameter, convert) in _ENVIRONMENT_OVERRIDES.items():
        raw = os.environ.get(variable)
        if raw is None or raw == "":
            continue
        try:
            overrides[parameter] = convert(raw)
        except ValueError as error:
            raise ValueError(f"{variable}={raw!r} could not be read: {error}") from error
    return overrides


def generate_launch_description():
    parameters = os.path.join(
        get_package_share_directory("hexapod_servomotor"),
        "config",
        "servoconfiguration.yaml",
    )

    return LaunchDescription(
        [
            Node(
                package="hexapod_servomotor",
                executable="hexapod_servomotor_node",
                name="servomotors_node",
                output="screen",
                respawn=True,
                # The node exits on any I2C failure, by design. Without a delay
                # a board that does not answer — unpowered, unplugged, wrong
                # address — is retried about four times a second for as long as
                # the container runs, which floods the log and hammers the bus.
                # A restarted node moves nothing until the robot is armed again.
                respawn_delay=2.0,
                parameters=[parameters, environment_overrides()],
            ),
        ]
    )

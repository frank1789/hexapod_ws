"""Start the remapper of the joypad alone, with the parameters from config/.

Two of them can come from the environment, which is how docker compose hands them to the container:
the signs of the tilt, so that one that turns out wrong needs a restart and no new image.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node

# Environment variable -> parameter, a whole number each. The node refuses anything but 1 and -1.
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_JOYPAD_TILT_ROLL_SIGN": "tilt_roll_sign",
    "HEXAPOD_JOYPAD_TILT_PITCH_SIGN": "tilt_pitch_sign",
}


def environment_overrides():
    """Collect the parameters the environment gives; a variable that cannot be read is an error."""
    overrides = {}
    for variable, parameter in _ENVIRONMENT_OVERRIDES.items():
        raw = os.environ.get(variable)
        if not raw:
            continue
        try:
            overrides[parameter] = int(raw)
        except ValueError:
            raise ValueError(f"{variable}={raw!r} is not a whole number") from None
    return overrides


def generate_launch_description():
    parameters = os.path.join(
        get_package_share_directory("hexapod_joypad"), "config", "joypad.yaml"
    )
    return LaunchDescription(
        [
            Node(
                package="hexapod_joypad",
                executable="hexapod_joypad_node",
                name="controller_node",
                output="screen",
                parameters=[parameters, environment_overrides()],
            ),
        ]
    )

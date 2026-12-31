"""Start the remapper of the joypad alone, with the parameters from config/.

Two of them can come from the environment, which is how docker compose hands them to the container:
the signs of the tilt, so that one that turns out wrong needs a restart and no new image.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.logging import get_logger
from launch_ros.actions import Node

# Environment variable -> parameter, a whole number each. For anything but 1 and -1 the node
# leaves the tilt out and says so.
_ENVIRONMENT_OVERRIDES = {
    "HEXAPOD_JOYPAD_TILT_ROLL_SIGN": "tilt_roll_sign",
    "HEXAPOD_JOYPAD_TILT_PITCH_SIGN": "tilt_pitch_sign",
}


def environment_overrides():
    """Collect the parameters the environment gives.

    What is no number reaches the node as 0, which switches the tilt off with an error in the log.
    As text it would not: beside the number of joypad.yaml rcl drops it without a word. And an error
    here would end the launch, and the button that stops the robot with it.
    """
    overrides = {}
    for variable, parameter in _ENVIRONMENT_OVERRIDES.items():
        raw = os.environ.get(variable)
        if not raw:
            continue
        try:
            overrides[parameter] = int(raw)
        except ValueError:
            get_logger("hexapod_joypad").error(f"{variable}={raw!r} is not a whole number")
            overrides[parameter] = 0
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

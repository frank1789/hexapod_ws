"""Start the walking cycle: joypad/state in, gait/state out. It moves no servo."""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    parameters = os.path.join(get_package_share_directory("hexapod_gait"), "config", "gait.yaml")
    return LaunchDescription(
        [
            Node(
                package="hexapod_gait",
                executable="hexapod_gait_node",
                name="hexapod_gait",
                output="screen",
                parameters=[parameters],
            ),
        ]
    )

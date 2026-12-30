"""Work out the angles of the walk: gait/state in, gait/joint_angles out. It moves no servo.

The bridge takes them only when it was started with walk_from_gait, and passes them on only
while the robot is armed.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    joints = os.path.join(get_package_share_directory("hexapod_model"), "config", "joints.yaml")
    return LaunchDescription(
        [
            Node(
                package="hexapod_model",
                executable="hexapod_model_node",
                name="hexapod_model",
                output="screen",
                parameters=[joints],
            ),
        ]
    )

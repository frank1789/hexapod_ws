"""Publish what a viewer of the robot needs: the model, its joints and its state.

    robot_state_publisher ──▶ /tf, /tf_static, /robot_description
    hexapod_dashboard     ──▶ joint_states, dashboard/joint_degrees,
                              dashboard/hud, dashboard/status,
                              dashboard/track, dashboard/footholds,
                              /tf (gait_odom ──▶ gait_base)

The track, the feet and their two frames are what the walk counted from its
steps: neither a plan nor a measurement, and joined to no frame of the URDF.

Both only publish, and neither listens on a TCP port. Viewers
connect to `hexapod_gateway`, which reads these topics and alone passes on what a
viewer may command. Nothing here offers `joint_command` or the arming of the
motion gate.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node


def generate_launch_description():
    urdf_path = os.path.join(
        get_package_share_directory("hexapod_description"), "urdf", "Hexapod.urdf"
    )
    with open(urdf_path, "r", encoding="utf-8") as urdf_file:
        robot_description = urdf_file.read()
    parameters = os.path.join(
        get_package_share_directory("hexapod_dashboard"), "config", "dashboard.yaml"
    )
    # The signs the walk is commanded with, so that a pose is shown as it was meant.
    joints = os.path.join(get_package_share_directory("hexapod_model"), "config", "joints.yaml")

    return LaunchDescription(
        [
            Node(
                package="robot_state_publisher",
                executable="robot_state_publisher",
                name="robot_state_publisher",
                output="screen",
                respawn=True,
                parameters=[{"robot_description": robot_description}],
            ),
            Node(
                package="hexapod_dashboard",
                executable="hexapod_dashboard_node",
                name="hexapod_dashboard",
                output="screen",
                respawn=True,
                parameters=[parameters, joints],
            ),
        ]
    )

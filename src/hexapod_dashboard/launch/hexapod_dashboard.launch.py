"""Serve the robot to Foxglove: the model, its joints, the overlay and the bridge.

    robot_state_publisher ──▶ /tf, /tf_static, /robot_description
    hexapod_dashboard     ──▶ joint_states, dashboard/joint_degrees,
                              dashboard/hud, dashboard/status,
                              dashboard/track, dashboard/footholds,
                              /tf (gait_odom ──▶ gait_base)
    foxglove_bridge       ──▶ ws://<robot>:8765

The track, the feet and their two frames are what the walk counted from its
steps: neither a plan nor a measurement, and joined to no frame of the URDF.

The bridge is started read-only. Its defaults let a viewer publish on any topic
and call any service, and on this robot that includes `joint_command` and the
arming of the motion gate: a dashboard must not be a second way to move it.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import EnvironmentVariable, LaunchConfiguration
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue


def generate_launch_description():
    port = LaunchConfiguration("port")
    address = LaunchConfiguration("address")

    urdf_path = os.path.join(
        get_package_share_directory("hexapod_description"), "urdf", "Hexapod.urdf"
    )
    with open(urdf_path, "r", encoding="utf-8") as urdf_file:
        robot_description = urdf_file.read()
    parameters = os.path.join(
        get_package_share_directory("hexapod_dashboard"), "config", "dashboard.yaml"
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "port",
                default_value=EnvironmentVariable("HEXAPOD_DASHBOARD_PORT", default_value="8765"),
                description="port the Foxglove bridge listens on",
            ),
            DeclareLaunchArgument(
                "address",
                default_value=EnvironmentVariable(
                    "HEXAPOD_DASHBOARD_ADDRESS", default_value="0.0.0.0"
                ),
                description="address the Foxglove bridge binds",
            ),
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
                parameters=[parameters],
            ),
            Node(
                package="foxglove_bridge",
                executable="foxglove_bridge",
                name="foxglove_bridge",
                output="screen",
                respawn=True,
                parameters=[
                    {
                        "port": ParameterValue(port, value_type=int),
                        "address": address,
                        # No clientPublish, services or parameters: see above.
                        # assets lets the viewer fetch the meshes of the URDF.
                        "capabilities": ["connectionGraph", "assets"],
                        # A never-matching pattern, as the bridge's own launch
                        # file writes an empty list.
                        "client_topic_whitelist": ["(?!)"],
                        "service_whitelist": ["(?!)"],
                        "param_whitelist": ["(?!)"],
                    }
                ],
            ),
        ]
    )

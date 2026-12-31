"""Bring up the whole robot: joystick, remapper, walking cycle, ZeroMQ bridge and servos.

This is the launch file the container runs. The chain it starts is:

    joy_node ──▶ hexapod_joypad ──┐
                                  ├──▶ hexapod_bridge ──▶ hexapod_servomotor
    Maya / Blender ──ZeroMQ───────┘        (start arms, playstation stops)

Every part can be left out, because every part depends on hardware that may not
be attached or wanted: `with_servos:=false` drops the I2C boards,
`with_joypad:=false` the joystick, `with_camera:=false` the depth camera,
`with_gait:=false` the walking cycle, and `with_bridge:=false` the animation
link. Nothing here fails because a device is missing — a node that needs one
either is not started or exits and is respawned.

The camera defaults to off. It is the only part whose absence is the normal
case rather than the exception, and starting it costs USB bandwidth and CPU
that the rest of the stack would rather have.

`with_imu:=true` adds the gyroscope and the accelerometer of the camera. It is
off by default: the camera node needs write access to the IIO files of the
kernel for it, which the container has only with `compose.imu.yaml`, and
without that access the camera does not start at all.

`with_aligned_depth:=true` makes the camera node also publish depth warped
onto the colour picture. It is off by default: the camera sends what the sensor
gives it, and whoever needs the two pictures registered asks for it.
`with_infrared:=true` adds the left infrared picture, off by default as well.

`depth_preset:=high_density` sets how the camera computes the depth. `as_is`,
the default, leaves that to the camera. The names are in realsense_d455.launch.py.

`depth_profile:=848x480x15` and `color_profile` set the size and the rate of the
pictures, by the profiles the camera lists; the infrared has that of the depth. The
streaming is given them too, for the rate of its video. An unknown one ends the launch.

`camera_watchdog_s:=15` ends this launch when the camera, having streamed, has
been silent for fifteen seconds, so that the container is restarted and the
camera reset. It ends everything started here, the servos included: it is 0,
off, by default, and only the service that runs the camera alone sets it.

`with_streaming:=true` adds an RTSP server over the camera topics, for Frigate,
Home Assistant or a browser. It is off by default and it needs the camera: on
its own it serves paths whose topics nobody publishes.

`with_dashboard:=true` publishes what a viewer needs: the model, its joints,
the lines of text for the picture of the camera, the status and the way walked.
It is off by default and opens no TCP port.

`with_gateway:=true` serves that dashboard to viewers, a browser or the Godot
application, on TCP port 8090. It is off by default and asks for no password. A
viewer on a private network can also arm the robot, stop it and set its walk,
unless HEXAPOD_GATEWAY_COMMANDS is false.

`with_logger:=true` writes down what happens on the ROS graph, to files under
HEXAPOD_LOGGER_DIRECTORY, and publishes the last lines for the viewer. It is off by
default, listens only, and belongs on the station.

`with_preview:=true` turns the two pictures of the camera into topics light
enough for that dashboard. It belongs on the station, not on the robot,
and it reads the camera only while somebody watches. `depth_near_m` and
`depth_far_m` are the ends of the colours the depth is drawn in, given to the
preview and to the gateway, which tells the viewers. The preview lays the depth and the
infrared over the colour picture; `depth_alignment:=false` leaves both as their lens saw them.
`depth_topic` is the depth it reads, raw and not aligned by the camera node.

None of the last six has to run where the servos are. compose.yaml starts this
file once per service, each with its own switches: the legs and the camera on
the robot, streaming and the dashboard on the computer that has the power for
them.

The remapper of the joypad, the bridge and the servos are included from their
own launch files rather than declared again here, so the environment overrides
docker compose relies on are defined in one place only.
"""

import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, IncludeLaunchDescription
from launch.conditions import IfCondition
from launch.launch_description_sources import PythonLaunchDescriptionSource
from launch.substitutions import LaunchConfiguration, NotSubstitution, PathJoinSubstitution
from launch_ros.actions import Node
from launch_ros.parameter_descriptions import ParameterValue
from launch_ros.substitutions import FindPackageShare

# What Docker gives a container nobody gave any, which is also what it makes of 0.
DEFAULT_CPU_SHARES = 1024


def _cpu_shares(name, value):
    try:
        shares = int(value)
    except ValueError:
        raise ValueError(f"{name} is '{value}', not a whole number") from None
    return shares or DEFAULT_CPU_SHARES


def check_cpu_shares(environment):
    """Refuse to start legs that the camera would outrank.

    compose.yaml hands both weights to the `motion` service alone, so this says nothing anywhere
    else. It is here because this runs at every start on the robot, after .env was edited by hand.
    """
    names = ("HEXAPOD_MOTION_CPU_SHARES", "HEXAPOD_CAMERA_CPU_SHARES")
    if not all(environment.get(name) for name in names):
        return
    motion, camera = (_cpu_shares(name, environment[name]) for name in names)
    if motion < camera:
        raise ValueError(
            f"{names[0]} is {motion}, below {names[1]}, {camera}: "
            "the camera would get the processor before the legs"
        )


def generate_launch_description():
    check_cpu_shares(os.environ)
    device_id = LaunchConfiguration("device_id")
    deadzone = LaunchConfiguration("deadzone")
    with_servos = LaunchConfiguration("with_servos")
    with_joypad = LaunchConfiguration("with_joypad")
    with_bridge = LaunchConfiguration("with_bridge")
    with_gait = LaunchConfiguration("with_gait")
    walk_from_gait = LaunchConfiguration("walk_from_gait")
    with_camera = LaunchConfiguration("with_camera")
    with_streaming = LaunchConfiguration("with_streaming")
    with_imu = LaunchConfiguration("with_imu")
    with_dashboard = LaunchConfiguration("with_dashboard")
    with_gateway = LaunchConfiguration("with_gateway")
    with_logger = LaunchConfiguration("with_logger")
    with_aligned_depth = LaunchConfiguration("with_aligned_depth")
    with_preview = LaunchConfiguration("with_preview")
    with_infrared = LaunchConfiguration("with_infrared")
    depth_preset = LaunchConfiguration("depth_preset")
    # The streaming takes the rate of its video from the same two.
    stream_profiles = {
        "depth_profile": LaunchConfiguration("depth_profile"),
        "color_profile": LaunchConfiguration("color_profile"),
    }
    depth_range = {
        "depth_near_m": LaunchConfiguration("depth_near_m"),
        "depth_far_m": LaunchConfiguration("depth_far_m"),
    }
    # Asked of the preview, which does it, and told to the viewers by the gateway.
    depth_alignment = {"depth_alignment": LaunchConfiguration("depth_alignment")}
    camera_watchdog_s = LaunchConfiguration("camera_watchdog_s")

    # Resolved when the include runs rather than now, unlike the two paths
    # below: with with_camera:=false the condition is false, the substitution
    # is never evaluated, and hexapod_perception need not be installed at all.
    camera_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_perception"), "launch", "realsense_d455.launch.py"]
    )
    streaming_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_perception"), "launch", "camera_streaming.launch.py"]
    )

    preview_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_perception"), "launch", "camera_preview.launch.py"]
    )

    dashboard_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_dashboard"), "launch", "hexapod_dashboard.launch.py"]
    )

    gateway_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_gateway"), "launch", "hexapod_gateway.launch.py"]
    )

    logger_launch = PathJoinSubstitution(
        [FindPackageShare("hexapod_logger"), "launch", "hexapod_logger.launch.py"]
    )

    controller_launch = os.path.join(
        get_package_share_directory("hexapod_joypad"),
        "launch",
        "controller_node.launch.py",
    )
    bridge_launch = os.path.join(
        get_package_share_directory("hexapod_bridge"),
        "launch",
        "hexapod_bridge.launch.py",
    )
    gait_launch = os.path.join(
        get_package_share_directory("hexapod_gait"),
        "launch",
        "hexapod_gait.launch.py",
    )
    model_launch = os.path.join(
        get_package_share_directory("hexapod_model"),
        "launch",
        "hexapod_model.launch.py",
    )
    servo_launch = os.path.join(
        get_package_share_directory("hexapod_servomotor"),
        "launch",
        "hexapod_servomotor.launch.py",
    )

    return LaunchDescription(
        [
            DeclareLaunchArgument(
                "device_id",
                default_value="0",
                description="index of the joystick device (/dev/input/js<N>)",
            ),
            DeclareLaunchArgument(
                "deadzone",
                default_value="0.1",
                description="amount of the thumbstick range treated as neutral",
            ),
            DeclareLaunchArgument(
                "with_servos",
                default_value="true",
                description="start the servomotor node (needs the I2C hardware)",
            ),
            DeclareLaunchArgument(
                "with_joypad",
                default_value="true",
                description="start the joystick driver and the remapper",
            ),
            DeclareLaunchArgument(
                "with_bridge",
                default_value="true",
                description="start the ZeroMQ bridge that receives animation poses",
            ),
            DeclareLaunchArgument(
                "with_gait",
                default_value="true",
                description="start the walking cycle, which by itself moves the rig and no servo",
            ),
            DeclareLaunchArgument(
                "walk_from_gait",
                default_value="false",
                description="let the walk move the robot, once armed, when Maya sends no poses "
                "(needs with_gait and with_bridge)",
            ),
            DeclareLaunchArgument(
                "with_camera",
                default_value="false",
                description="start the RealSense D455 (needs the camera on USB 3)",
            ),
            DeclareLaunchArgument(
                "with_imu",
                default_value="false",
                description="publish the IMU of the camera (needs with_camera, compose.imu.yaml)",
            ),
            DeclareLaunchArgument(
                "with_aligned_depth",
                default_value="false",
                description="also publish depth aligned to colour (needs with_camera)",
            ),
            DeclareLaunchArgument(
                "with_infrared",
                default_value="false",
                description="also publish the left infrared picture (needs with_camera)",
            ),
            DeclareLaunchArgument(
                "depth_preset",
                default_value="as_is",
                description="how the camera computes the depth, by the names of "
                "realsense_d455.launch.py (needs with_camera)",
            ),
            DeclareLaunchArgument(
                "depth_profile",
                default_value="848x480x30",
                description="width x height x pictures a second of the depth and the infrared "
                "(with_camera, and with_streaming, which needs the rate)",
            ),
            DeclareLaunchArgument(
                "color_profile",
                default_value="640x480x30",
                description="the same for the colour picture (with_camera, with_streaming)",
            ),
            DeclareLaunchArgument(
                "depth_near_m",
                default_value="0.3",
                description="where the colours of the depth begin, metres (with_preview, "
                "and with_gateway, which tells the viewers)",
            ),
            DeclareLaunchArgument(
                "depth_far_m",
                default_value="4.0",
                description="where the colours of the depth end, metres",
            ),
            DeclareLaunchArgument(
                "depth_alignment",
                default_value="true",
                description="lay the depth, the obstacles and the infrared over the colour picture "
                "(with_preview, and with_gateway, which tells the viewers)",
            ),
            DeclareLaunchArgument(
                "depth_topic",
                default_value="/d455/depth/image_rect_raw",
                description="the depth picture the preview reads, 16UC1 (with_preview)",
            ),
            DeclareLaunchArgument(
                "camera_watchdog_s",
                default_value="0",
                description="end this launch when the camera, once streaming, is silent for "
                "so many seconds; 0 is off, and it must stay off where the servos run",
            ),
            DeclareLaunchArgument(
                "with_preview",
                default_value="false",
                description="publish light copies of the camera pictures for the dashboard",
            ),
            DeclareLaunchArgument(
                "with_streaming",
                default_value="false",
                description="serve the camera topics over RTSP (needs with_camera)",
            ),
            DeclareLaunchArgument(
                "with_dashboard",
                default_value="false",
                description="publish the model, the status and the walk for a viewer",
            ),
            DeclareLaunchArgument(
                "with_gateway",
                default_value="false",
                description="serve the dashboard to viewers on a TCP port, and take their commands",
            ),
            DeclareLaunchArgument(
                "with_logger",
                default_value="false",
                description="write down what happens on the ROS graph, to files and for a viewer",
            ),
            Node(
                package="joy",
                executable="joy_node",
                name="joy_node",
                respawn=True,
                condition=IfCondition(with_joypad),
                parameters=[
                    {
                        # A LaunchConfiguration substitutes to a string, so the
                        # target type has to be stated explicitly.
                        "device_id": ParameterValue(device_id, value_type=int),
                        "deadzone": ParameterValue(deadzone, value_type=float),
                        "autorepeat_rate": 20.0,
                    }
                ],
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(controller_launch),
                condition=IfCondition(with_joypad),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(bridge_launch),
                launch_arguments={
                    "walk_from_gait": walk_from_gait,
                    "without_servos": NotSubstitution(with_servos),
                }.items(),
                condition=IfCondition(with_bridge),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(gait_launch),
                condition=IfCondition(with_gait),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(model_launch),
                condition=IfCondition(walk_from_gait),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(servo_launch),
                condition=IfCondition(with_servos),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(camera_launch),
                launch_arguments={
                    "enable_imu": with_imu,
                    "align_depth": with_aligned_depth,
                    "enable_infrared": with_infrared,
                    "depth_preset": depth_preset,
                    "watchdog_timeout_s": camera_watchdog_s,
                    **stream_profiles,
                }.items(),
                condition=IfCondition(with_camera),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(streaming_launch),
                launch_arguments=stream_profiles.items(),
                condition=IfCondition(with_streaming),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(preview_launch),
                launch_arguments={
                    "depth_topic": LaunchConfiguration("depth_topic"),
                    **depth_range,
                    **depth_alignment,
                }.items(),
                condition=IfCondition(with_preview),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(dashboard_launch),
                condition=IfCondition(with_dashboard),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(gateway_launch),
                launch_arguments={**depth_range, **depth_alignment}.items(),
                condition=IfCondition(with_gateway),
            ),
            IncludeLaunchDescription(
                PythonLaunchDescriptionSource(logger_launch),
                condition=IfCondition(with_logger),
            ),
        ]
    )

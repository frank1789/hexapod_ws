"""What the camera node and the watchdog are started with, from the launch arguments."""

import importlib.util
from pathlib import Path

from launch import LaunchContext
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch_ros.actions import Node
from launch_ros.utilities import evaluate_parameters
import pytest

LAUNCH_FILE = Path(__file__).resolve().parents[1] / "launch" / "realsense_d455.launch.py"
PRESET = "depth_module.visual_preset"


def load():
    spec = importlib.util.spec_from_file_location("realsense_d455", LAUNCH_FILE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def started(**arguments):
    """Give each node the launch would start, by its executable, with its parameters. Starts nothing."""
    context = LaunchContext()
    context.launch_configurations.update(arguments)
    entities = load().generate_launch_description().entities
    for entity in entities:
        if isinstance(entity, DeclareLaunchArgument):
            entity.execute(context)
    nodes = {}
    for entity in entities:
        if not isinstance(entity, OpaqueFunction):
            continue
        for node in entity.execute(context):
            if isinstance(node, Node):
                # Private, and the only way to see them without starting the node.
                given = evaluate_parameters(context, node._Node__parameters)
                nodes[node.node_executable] = {k: v for some in given for k, v in some.items()}
    return nodes


def camera_parameters(**arguments):
    return started(**arguments)["realsense2_camera_node"]


def test_the_camera_is_left_as_it_is_unless_asked():
    parameters = camera_parameters()
    assert PRESET not in parameters
    # The others still arrive.
    assert parameters["depth_module.depth_profile"] == "848x480x30"
    assert parameters["enable_infra1"] is False


@pytest.mark.parametrize(
    ("name", "number"),
    [
        ("default", 1),
        ("hand", 2),
        ("high_accuracy", 3),
        ("high_density", 4),
        ("medium_density", 5),
        ("edge_enhancement", 7),
    ],
)
def test_a_preset_is_the_number_the_camera_node_lists(name, number):
    value = camera_parameters(depth_preset=name)[PRESET]
    assert value == number
    # The node refuses any other type: the camera would then run without the preset.
    assert type(value) is int


@pytest.mark.parametrize("name", ["", "4", "High Density", "high-density", "HIGH_DENSITY", "dense"])
def test_a_name_that_is_none_ends_the_launch(name):
    with pytest.raises(ValueError, match="high_density"):
        camera_parameters(depth_preset=name)


DEPTH = "depth_module.depth_profile"
INFRARED = "depth_module.infra_profile"
COLOR = "rgb_camera.color_profile"


@pytest.mark.parametrize("profile", ["848x480x15", "1280x720x5", "848x100x100", "256x144x90"])
def test_a_profile_the_camera_lists_reaches_it(profile):
    parameters = camera_parameters(depth_profile=profile)
    assert parameters[DEPTH] == profile
    assert type(parameters[DEPTH]) is str
    # Off, the infrared is not asked for a profile it has not.
    assert INFRARED not in parameters


def test_the_infrared_has_the_profile_of_the_depth():
    on = {"enable_infrared": "true", "depth_profile": "848x480x15"}
    assert camera_parameters(**on)[INFRARED] == "848x480x15"
    # The one profile of the depth the infrared has not.
    with pytest.raises(ValueError, match="with the infrared on is '256x144x90'"):
        camera_parameters(enable_infrared="true", depth_profile="256x144x90")


@pytest.mark.parametrize("argument", ["depth_profile", "color_profile"])
@pytest.mark.parametrize(
    # The camera node takes the last two and streams its own default.
    "profile",
    ["", "15", "848x480", "848x480x29", "848X480X30", "848x480x30 ", "848,480,30", "0x0x0"],
)
def test_a_profile_that_is_none_ends_the_launch(argument, profile):
    with pytest.raises(ValueError, match=f"{argument} is '{profile}', not one of: "):
        camera_parameters(**{argument: profile})


def test_the_streams_do_not_share_their_profiles():
    assert camera_parameters(color_profile="1280x800x10")[COLOR] == "1280x800x10"
    with pytest.raises(ValueError, match="depth_profile"):
        camera_parameters(depth_profile="1280x800x10")
    with pytest.raises(ValueError, match="color_profile"):
        camera_parameters(color_profile="848x480x90")


WATCHDOG = "hexapod_camera_watchdog_node"


@pytest.mark.parametrize("switch", ["true", "True", "1"])
def test_the_watchdog_watches_the_gyroscope_with_the_imu(switch):
    parameters = started(watchdog_timeout_s="15", enable_imu=switch)[WATCHDOG]
    assert list(parameters["topics"]) == ["/d455/depth/camera_info", "/d455/color/camera_info"]
    assert list(parameters["imu_topics"]) == ["/d455/gyro/sample"]
    assert parameters["timeout_s"] == 15.0
    assert type(parameters["timeout_s"]) is float


def test_without_the_imu_the_watchdog_watches_the_pictures_alone():
    parameters = started(watchdog_timeout_s="15")[WATCHDOG]
    assert list(parameters["topics"]) == ["/d455/depth/camera_info", "/d455/color/camera_info"]
    assert "imu_topics" not in parameters


def test_the_watchdog_follows_the_name_of_the_camera():
    parameters = started(watchdog_timeout_s="15", enable_imu="true", camera_name="front")[WATCHDOG]
    assert list(parameters["topics"]) == ["/front/depth/camera_info", "/front/color/camera_info"]
    assert list(parameters["imu_topics"]) == ["/front/gyro/sample"]


# It ends everything the launch started, so it has to be asked for, with the IMU as well.
def test_there_is_no_watchdog_unless_asked():
    assert WATCHDOG not in started(enable_imu="true")
    assert WATCHDOG not in started(watchdog_timeout_s="0", enable_imu="true")

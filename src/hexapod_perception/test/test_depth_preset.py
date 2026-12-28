"""The preset of the depth, from the launch argument to the parameter of the camera node."""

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


def camera_parameters(**arguments):
    """Give what the camera node would be started with, and start nothing."""
    context = LaunchContext()
    context.launch_configurations.update(arguments)
    entities = load().generate_launch_description().entities
    for entity in entities:
        if isinstance(entity, DeclareLaunchArgument):
            entity.execute(context)
    (camera,) = [
        node
        for entity in entities
        if isinstance(entity, OpaqueFunction)
        for node in entity.execute(context)
        if isinstance(node, Node)
    ]
    # Private, and the only way to see them without starting the node.
    parameters = {}
    for given in evaluate_parameters(context, camera._Node__parameters):
        parameters.update(given)
    return parameters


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

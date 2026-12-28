"""What hexapod.launch.py starts for its switches, and what reaches the nodes. Nothing is started.

The launch files of the other packages are read from this workspace, not from what is
installed, so a change to one of them is seen before it is built.
"""

import importlib.util
from pathlib import Path

from ament_index_python import packages
from launch import LaunchContext
from launch.actions import ExecuteLocal
from launch_ros.actions import Node
from launch_ros.substitutions import find_package
from launch_ros.utilities import evaluate_parameters
import pytest

SOURCES = Path(__file__).resolve().parents[2]
SWITCHES = [
    "with_servos",
    "with_joypad",
    "with_bridge",
    "with_gait",
    "with_camera",
    "with_streaming",
    "with_preview",
    "with_dashboard",
    "with_gateway",
]
ALL_OFF = dict.fromkeys(SWITCHES, "false")


@pytest.fixture(autouse=True)
def from_the_workspace(monkeypatch):
    def share(package, *_):
        return str(SOURCES / package)

    monkeypatch.setattr(packages, "get_package_share_directory", share)
    monkeypatch.setattr(find_package, "get_package_share_directory", share)


def processes_of(entities, context):
    """Go through what launch would go through, and stop short of every process."""
    found = []
    for entity in entities:
        if getattr(entity, "condition", None) and not entity.condition.evaluate(context):
            continue
        if isinstance(entity, Node):
            # Private, and the only way to see them without starting the node.
            parameters = {}
            for given in evaluate_parameters(context, entity._Node__parameters):
                if isinstance(given, dict):
                    parameters.update(given)
            found.append((entity.node_executable, parameters))
        elif isinstance(entity, ExecuteLocal):
            found.append(("not a node", {}))
        else:
            found += processes_of(entity.visit(context) or [], context)
    return found


def started(**arguments):
    path = SOURCES / "hexapod_bridge" / "launch" / "hexapod.launch.py"
    spec = importlib.util.spec_from_file_location("hexapod_launch", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    context = LaunchContext()
    context.launch_configurations.update(arguments)
    return processes_of(module.generate_launch_description().entities, context)


def parameters_of(executable, nodes):
    (parameters,) = [given for name, given in nodes if name == executable]
    return parameters


def test_with_everything_off_nothing_is_started():
    assert started(**ALL_OFF) == []


@pytest.mark.parametrize("switch", SWITCHES)
def test_each_switch_starts_something(switch):
    assert started(**{**ALL_OFF, switch: "true"})


def test_the_ends_of_the_colours_reach_who_draws_and_who_tells():
    nodes = started(
        **{**ALL_OFF, "with_preview": "true", "with_gateway": "true"},
        depth_near_m="0.5",
        depth_far_m="2.5",
    )
    preview = parameters_of("hexapod_depth_preview_node", nodes)
    assert (preview["near_m"], preview["far_m"]) == (0.5, 2.5)
    gateway = parameters_of("hexapod_gateway_node", nodes)
    assert (gateway["depth_near_m"], gateway["depth_far_m"]) == (0.5, 2.5)


def test_the_preset_reaches_the_camera():
    camera = {**ALL_OFF, "with_camera": "true"}
    preset = "depth_module.visual_preset"
    nodes = started(**camera, depth_preset="high_density")
    assert parameters_of("realsense2_camera_node", nodes)[preset] == 4
    assert preset not in parameters_of("realsense2_camera_node", started(**camera))
    with pytest.raises(ValueError, match="high_density"):
        started(**camera, depth_preset="dense")

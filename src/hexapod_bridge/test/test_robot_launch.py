"""What hexapod.launch.py starts for its switches, and what reaches the nodes. Nothing is started.

The launch files of the other packages are read from this workspace, not from what is
installed, so a change to one of them is seen before it is built.
"""

import importlib.util
from pathlib import Path
import re

from ament_index_python import packages
from launch import LaunchContext
from launch.actions import ExecuteLocal
from launch.utilities import perform_substitutions
from launch_ros.actions import Node
from launch_ros.substitutions import find_package
from launch_ros.utilities import evaluate_parameters
import pytest
import yaml

SOURCES = Path(__file__).resolve().parents[2]
SWITCHES = [
    "with_servos",
    "with_joypad",
    "with_bridge",
    "with_gait",
    "walk_from_gait",
    "with_camera",
    "with_streaming",
    "with_preview",
    "with_dashboard",
    "with_gateway",
    "with_logger",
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
                    continue
                for node in yaml.safe_load(Path(given).read_text()).values():
                    parameters.update(node["ros__parameters"])
            found.append((entity.node_executable, parameters))
        elif isinstance(entity, ExecuteLocal):
            # What it is started with, in place of the parameters it has not.
            environment = {
                perform_substitutions(context, name): perform_substitutions(context, value)
                for name, value in entity.process_description.additional_env or []
            }
            found.append(("not a node", environment))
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


def test_the_walk_is_no_source_of_poses_unless_asked():
    def bridge(nodes):
        return parameters_of("hexapod_bridge_node", nodes)["walk_from_gait"]

    legs = {**ALL_OFF, "with_bridge": "true", "with_gait": "true"}
    del legs["walk_from_gait"]
    nodes = started(**legs)
    assert bridge(nodes) is False
    assert "hexapod_model_node" not in [name for name, _ in nodes]
    nodes = started(**legs, walk_from_gait="true")
    assert bridge(nodes) is True
    assert "hexapod_model_node" in [name for name, _ in nodes]


def test_the_joypad_has_its_sensor_and_the_signs_of_the_environment(monkeypatch):
    """A sign that turns out wrong is set in .env, so it has to reach the node."""

    def joypad():
        return parameters_of("hexapod_joypad_node", started(**{**ALL_OFF, "with_joypad": "true"}))

    given = joypad()
    assert "Motion Sensors" in given["motion_sensor_name"]
    assert (given["tilt_roll_sign"], given["tilt_pitch_sign"]) == (1, 1)
    # As compose.yaml has it when nobody set one.
    monkeypatch.setenv("HEXAPOD_JOYPAD_TILT_ROLL_SIGN", "")
    monkeypatch.setenv("HEXAPOD_JOYPAD_TILT_PITCH_SIGN", "-1")
    given = joypad()
    assert (given["tilt_roll_sign"], given["tilt_pitch_sign"]) == (1, -1)
    monkeypatch.setenv("HEXAPOD_JOYPAD_TILT_ROLL_SIGN", "left")
    # The node switches the tilt off for it. An error here would take the stop button along.
    assert joypad()["tilt_roll_sign"] == 0


@pytest.mark.parametrize("with_servos", ["true", "false", None])
def test_the_bridge_is_told_when_no_servo_node_is_started(with_servos):
    """Poses with worked-out signs hang on it, so a robot with servos must never say so."""
    given = {**ALL_OFF, "with_bridge": "true", "with_servos": with_servos}
    if with_servos is None:
        del given["with_servos"]
    nodes = started(**given)
    without = parameters_of("hexapod_bridge_node", nodes)["without_servos"]
    assert without is (with_servos == "false")
    assert without is ("hexapod_servomotor_node" not in [name for name, _ in nodes])


def test_a_bridge_started_alone_does_not_claim_to_be_without_servos():
    config = yaml.safe_load((SOURCES / "hexapod_bridge" / "config" / "bridge.yaml").read_text())
    assert config["/**"]["ros__parameters"]["without_servos"] is False
    launch = (SOURCES / "hexapod_bridge" / "launch" / "hexapod_bridge.launch.py").read_text()
    assert re.search(r'"without_servos",\s+default_value="false"', launch)


def test_who_commands_the_walk_and_who_shows_it_read_the_same_signs():
    nodes = started(**{**ALL_OFF, "walk_from_gait": "true", "with_dashboard": "true"})
    signs = [
        parameters_of(executable, nodes)["joint_signs"]
        for executable in ("hexapod_model_node", "hexapod_dashboard_node")
    ]
    assert signs[0] == signs[1]
    # The viewer turns its model by dashboard/joint_degrees, from before the signs.
    assert signs[0] == [1.0] * 18, "change axis_of() in robot_model.gd as well, then this test"


def test_compose_leaves_the_walk_off_unless_told():
    compose = (SOURCES.parent / "compose.yaml").read_text()
    motion = compose.split("container_name: hexapod-motion\n")[1].split("container_name:")[0]
    assert '- "walk_from_gait:=${HEXAPOD_WALK_FROM_GAIT:-false}"' in motion
    script = (SOURCES.parent / "scripts" / "configure-machine.sh").read_text()
    assert "HEXAPOD_WALK_FROM_GAIT" not in script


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


PREVIEW = {**ALL_OFF, "with_preview": "true", "with_gateway": "true"}


@pytest.mark.parametrize(("given", "expected"), [({}, True), ({"depth_alignment": "false"}, False)])
def test_the_alignment_reaches_who_does_it_and_who_tells(given, expected):
    nodes = started(**PREVIEW, **given)
    for executable in ("hexapod_depth_preview_node", "hexapod_gateway_node"):
        assert parameters_of(executable, nodes)["depth_alignment"] is expected


def test_the_preview_reads_the_depth_it_is_told_to():
    def read(**given):
        return parameters_of("hexapod_depth_preview_node", started(**PREVIEW, **given))

    assert read()["input_topic"] == "/d455/depth/image_rect_raw"
    assert read(depth_topic="/other")["input_topic"] == "/other"


def test_compose_hands_the_dashboard_the_alignment_and_the_depth():
    compose = (SOURCES.parent / "compose.yaml").read_text()
    dashboard = compose.split("container_name: hexapod-dashboard\n")[1].split("container_name:")[0]
    assert '- "depth_alignment:=${HEXAPOD_DEPTH_ALIGNMENT:-true}"' in dashboard
    assert '- "depth_topic:=${HEXAPOD_DEPTH_TOPIC:-/d455/depth/image_rect_raw}"' in dashboard


def test_the_logger_writes_where_it_is_told_and_within_its_limits(monkeypatch):
    def logger():
        nodes = started(**{**ALL_OFF, "with_logger": "true"})
        return parameters_of("hexapod_logger_node", nodes)

    assert logger()["total_mb"] == 1000
    monkeypatch.setenv("HEXAPOD_LOGGER_DIRECTORY", "/somewhere")
    monkeypatch.setenv("HEXAPOD_LOGGER_TOTAL_MB", "300")
    monkeypatch.setenv("HEXAPOD_LOGGER_DATA_RATE_HZ", "5")
    given = logger()
    assert (given["directory"], given["total_mb"], given["data_rate_hz"]) == (
        "/somewhere",
        300,
        5.0,
    )
    monkeypatch.setenv("HEXAPOD_LOGGER_TOTAL_MB", "a lot")
    with pytest.raises(ValueError, match="HEXAPOD_LOGGER_TOTAL_MB"):
        logger()


def test_compose_mounts_the_folder_the_logger_writes_to():
    """Written anywhere else, the log would go with the container."""
    compose = yaml.safe_load((SOURCES.parent / "compose.yaml").read_text())["services"]
    (volume,) = compose["dashboard"]["volumes"]
    directory = compose["dashboard"]["environment"]["HEXAPOD_LOGGER_DIRECTORY"]
    assert volume == "${HEXAPOD_LOG_DIR:-./robot_logs}:" + directory
    others = [name for name, service in compose.items() if "with_logger" in str(service["command"])]
    assert others == ["dashboard"], "one logger on the graph is enough"


def test_no_package_is_configured_from_outside_src():
    """The image is built from src/ alone, and a path that leaves it ends the build there."""
    lists = {path.parent.name: path.read_text() for path in SOURCES.glob("*/CMakeLists.txt")}
    assert "hexapod_logger" in lists
    assert [package for package, text in lists.items() if "../../" in text] == []


def test_the_preset_reaches_the_camera():
    camera = {**ALL_OFF, "with_camera": "true"}
    preset = "depth_module.visual_preset"
    nodes = started(**camera, depth_preset="high_density")
    assert parameters_of("realsense2_camera_node", nodes)[preset] == 4
    assert preset not in parameters_of("realsense2_camera_node", started(**camera))
    with pytest.raises(ValueError, match="high_density"):
        started(**camera, depth_preset="dense")


DEPTH = "depth_module.depth_profile"
INFRARED = "depth_module.infra_profile"
COLOR = "rgb_camera.color_profile"
CAMERA = {**ALL_OFF, "with_camera": "true"}


def test_the_profiles_reach_the_camera():
    asked = {
        "with_infrared": "true",
        "depth_profile": "848x480x15",
        "color_profile": "424x240x5",
    }
    given = parameters_of("realsense2_camera_node", started(**{**CAMERA, **asked}))
    assert (given[DEPTH], given[INFRARED], given[COLOR]) == (
        "848x480x15",
        "848x480x15",
        "424x240x5",
    )


def test_the_profiles_nobody_set_are_those_of_before():
    given = parameters_of("realsense2_camera_node", started(**CAMERA))
    assert (given[DEPTH], given[COLOR]) == ("848x480x30", "640x480x30")
    assert INFRARED not in given
    given = parameters_of("realsense2_camera_node", started(**CAMERA, with_infrared="true"))
    assert given[INFRARED] == "848x480x30"


@pytest.mark.parametrize("name", ["depth_profile", "color_profile"])
def test_an_unknown_profile_ends_the_launch(name):
    with pytest.raises(ValueError, match=f"{name} is '848x480x29'.*848x480x30"):
        started(**CAMERA, **{name: "848x480x29"})


def test_the_streaming_dates_its_video_by_the_rate_of_the_camera(monkeypatch):
    monkeypatch.delenv("HEXAPOD_STREAM_FPS", raising=False)
    streaming = {**ALL_OFF, "with_streaming": "true"}

    def rates(**given):
        ((_, environment),) = started(**streaming, **given)
        return environment

    assert rates() == {"HEXAPOD_STREAM_DEPTH_FPS": "30", "HEXAPOD_STREAM_COLOR_FPS": "30"}
    assert rates(depth_profile="848x480x15", color_profile="640x480x5") == {
        "HEXAPOD_STREAM_DEPTH_FPS": "15",
        "HEXAPOD_STREAM_COLOR_FPS": "5",
    }
    # What the camera refuses, the station refuses: 25 a second is no rate it has.
    with pytest.raises(ValueError, match="depth_profile is '848x480x25'.*848x480x30"):
        rates(depth_profile="848x480x25")
    with pytest.raises(ValueError, match="color_profile is '640x480x90'"):
        rates(color_profile="640x480x90")
    # Set by hand it still goes first, as doc/camera-streaming.md says.
    monkeypatch.setenv("HEXAPOD_STREAM_FPS", "25")
    assert set(rates(depth_profile="848x480x15").values()) == {"25"}


def test_the_server_is_told_every_variable_its_commands_use():
    config = (SOURCES / "hexapod_perception" / "config" / "mediamtx.yml").read_text()
    ((_, environment),) = started(**{**ALL_OFF, "with_streaming": "true"})
    assert set(re.findall(r"\$\{(\w+)\}", config)) == set(environment)


def test_compose_hands_every_service_the_profiles_it_needs():
    compose = (SOURCES.parent / "compose.yaml").read_text()
    for name, default in [("depth", "848x480x30"), ("color", "640x480x30")]:
        line = f'- "{name}_profile:=${{HEXAPOD_{name.upper()}_PROFILE:-{default}}}"'
        assert compose.count(line) == 2


def test_the_camera_never_outranks_the_legs():
    """Both in one slice, and the legs at the most Docker takes: see doc/docker.md."""
    compose = (SOURCES.parent / "compose.yaml").read_text()
    motion, camera = (
        compose.split(f"container_name: hexapod-{name}\n")[1].split("container_name:")[0]
        for name in ("motion", "camera")
    )
    parent = 'cgroup_parent: "${HEXAPOD_CGROUP_PARENT:-hexapod.slice}"'
    assert parent in motion and parent in camera
    shares = r"cpu_shares: \$\{HEXAPOD_%s_CPU_SHARES:-(\d+)\}"
    assert int(re.search(shares % "MOTION", motion)[1]) == 262144
    assert int(re.search(shares % "CAMERA", camera)[1]) < 262144


@pytest.mark.parametrize(
    ("motion", "camera", "starts"),
    [
        ("262144", "10240", True),
        ("10240", "10240", True),
        ("10239", "10240", False),
        # 0 is what Docker takes for 1024.
        ("0", "10240", False),
        ("1000", "0", False),
        (None, "10240", True),
        # Not from compose.yaml, which puts its default in place of both.
        ("1", None, True),
        ("1", "", True),
    ],
)
def test_legs_below_the_camera_do_not_start(monkeypatch, motion, camera, starts):
    for name, value in (("MOTION", motion), ("CAMERA", camera)):
        monkeypatch.delenv(f"HEXAPOD_{name}_CPU_SHARES", raising=False)
        if value is not None:
            monkeypatch.setenv(f"HEXAPOD_{name}_CPU_SHARES", value)
    if starts:
        started(**ALL_OFF)
        return
    with pytest.raises(ValueError, match="before the legs"):
        started(**ALL_OFF)


@pytest.mark.parametrize("name", ["HEXAPOD_MOTION_CPU_SHARES", "HEXAPOD_CAMERA_CPU_SHARES"])
@pytest.mark.parametrize("value", ["many", "1024.5", " "])
def test_shares_that_are_no_number_are_named(monkeypatch, name, value):
    monkeypatch.setenv("HEXAPOD_MOTION_CPU_SHARES", "262144")
    monkeypatch.setenv("HEXAPOD_CAMERA_CPU_SHARES", "10240")
    monkeypatch.setenv(name, value)
    with pytest.raises(ValueError, match=f"{name} is '{value}', not a whole number"):
        started(**ALL_OFF)


def test_compose_hands_the_legs_both_weights_to_compare():
    compose = (SOURCES.parent / "compose.yaml").read_text()
    motion = compose.split("container_name: hexapod-motion\n")[1].split("container_name:")[0]
    for name in ("MOTION", "CAMERA"):
        # The same default as the weight itself, or the comparison is of something else.
        weight = re.search(rf"cpu_shares: (\$\{{HEXAPOD_{name}_CPU_SHARES:-\d+\}})", compose)[1]
        assert f'HEXAPOD_{name}_CPU_SHARES: "{weight}"' in motion

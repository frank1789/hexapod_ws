"""Checks on the URDF model that need neither a robot nor a running ROS graph.

The model refers to its meshes through ``package://`` URIs, and a launch file
refers to the model by name. Both are strings: nothing verifies them until
something tries to display the robot, which is how a launch file pointing at a
URDF that did not exist survived in the repository for a long time.

SPDX-License-Identifier: MIT
Copyright (c) 2021-2026 Francesco Argentieri
"""

import xml.etree.ElementTree as ElementTree
from pathlib import Path

import numpy
import yaml

PACKAGE_ROOT = Path(__file__).resolve().parents[1]
URDF = PACKAGE_ROOT / "urdf" / "Hexapod.urdf"
RVIZ_CONFIG = PACKAGE_ROOT / "rviz" / "hexapod.rviz"
MESH_PREFIX = "package://hexapod_description/"


def test_urdf_file_exists():
    assert URDF.is_file(), f"{URDF} is missing"


def test_urdf_parses():
    root = ElementTree.parse(URDF).getroot()
    assert root.tag == "robot"
    assert root.get("name"), "the robot element carries no name"


def test_model_has_links_and_joints():
    root = ElementTree.parse(URDF).getroot()
    assert len(root.findall("link")) > 0, "the model declares no link"
    assert len(root.findall("joint")) > 0, "the model declares no joint"


def test_every_joint_refers_to_declared_links():
    root = ElementTree.parse(URDF).getroot()
    links = {link.get("name") for link in root.findall("link")}

    for joint in root.findall("joint"):
        for end in ("parent", "child"):
            element = joint.find(end)
            assert element is not None, f"joint {joint.get('name')} has no {end}"
            link = element.get("link")
            assert link in links, f"joint {joint.get('name')} refers to unknown link {link}"


def test_every_mesh_exists():
    root = ElementTree.parse(URDF).getroot()
    missing = []

    for mesh in root.iter("mesh"):
        filename = mesh.get("filename", "")
        assert filename.startswith(MESH_PREFIX), f"unexpected mesh URI: {filename}"
        relative = filename[len(MESH_PREFIX) :]
        if not (PACKAGE_ROOT / relative).is_file():
            missing.append(relative)

    assert not missing, f"meshes referenced but not present: {missing}"


def test_launch_file_points_at_the_real_model():
    launch_file = PACKAGE_ROOT / "launch" / "display.launch.py"
    assert launch_file.is_file(), "display.launch.py is missing"
    assert URDF.name in launch_file.read_text(
        encoding="utf-8"
    ), f"display.launch.py does not mention {URDF.name}"


def test_rviz_configuration_exists_and_is_launched():
    """The launch file names an RViz configuration; check it is really there.

    Same failure mode as the URDF above: the name is a string that nothing
    verifies until someone starts RViz and gets an empty scene.
    """
    launch_file = PACKAGE_ROOT / "launch" / "display.launch.py"
    assert RVIZ_CONFIG.is_file(), f"{RVIZ_CONFIG} is missing"
    assert RVIZ_CONFIG.name in launch_file.read_text(
        encoding="utf-8"
    ), f"display.launch.py does not mention {RVIZ_CONFIG.name}"


def test_rviz_configuration_matches_the_model():
    """The Fixed Frame has to be a link the URDF declares.

    RViz draws nothing at all when the Fixed Frame does not exist, and says so
    only in a panel nobody has open. Its default is "map", which this model does
    not have.
    """
    configuration = yaml.safe_load(RVIZ_CONFIG.read_text(encoding="utf-8"))
    fixed_frame = configuration["Visualization Manager"]["Global Options"]["Fixed Frame"]

    root = ElementTree.parse(URDF).getroot()
    links = {link.get("name") for link in root.findall("link")}
    assert fixed_frame in links, f"Fixed Frame {fixed_frame!r} is not a link of the model"


def test_rviz_fixed_frame_reaches_every_link_that_is_drawn():
    """Being a link is not enough: the Fixed Frame has to be a frame that is published.

    ``robot_state_publisher`` sends no transform for a ``floating`` joint, so a link held by
    one is cut off from its parent. The Fixed Frame was ``root_jnt``, which holds the body
    that way: every lookup failed and RViz drew the model in a heap at the origin. A link
    with a ``<visual>`` must be joined to the Fixed Frame by joints of another type.
    """
    configuration = yaml.safe_load(RVIZ_CONFIG.read_text(encoding="utf-8"))
    fixed_frame = configuration["Visualization Manager"]["Global Options"]["Fixed Frame"]

    root = ElementTree.parse(URDF).getroot()
    neighbours = {link.get("name"): set() for link in root.findall("link")}
    for joint in root.findall("joint"):
        if joint.get("type") == "floating":
            continue
        parent = joint.find("parent").get("link")
        child = joint.find("child").get("link")
        neighbours[parent].add(child)
        neighbours[child].add(parent)

    reached = set()
    pending = [fixed_frame]
    while pending:
        link = pending.pop()
        if link not in reached:
            reached.add(link)
            pending.extend(neighbours[link])

    drawn = {link.get("name") for link in root.findall("link") if link.find("visual") is not None}
    assert drawn, "no link of the model has a visual"
    cut_off = sorted(drawn - reached)
    assert not cut_off, f"no transform joins Fixed Frame {fixed_frame!r} to {cut_off}"


def test_links_and_joints_form_one_tree():
    """One root, one parent for every other link, and no name used twice.

    ``urdfdom`` refuses a model that breaks any of these, and then nothing starts.
    """
    root = ElementTree.parse(URDF).getroot()
    links = [link.get("name") for link in root.findall("link")]
    joints = [joint.get("name") for joint in root.findall("joint")]
    assert len(links) == len(set(links)), "a link name is used twice"
    assert len(joints) == len(set(joints)), "a joint name is used twice"

    children = [joint.find("child").get("link") for joint in root.findall("joint")]
    assert len(children) == len(set(children)), "a link has two parents"
    roots = set(links) - set(children)
    assert len(roots) == 1, f"the model needs exactly one root link, found {sorted(roots)}"
    # One root, and one joint above every other link: a cycle is impossible.
    assert len(joints) == len(links) - 1


def test_every_revolute_joint_has_an_axis_and_limits():
    """The URDF specification requires all four limits of a revolute joint."""
    root = ElementTree.parse(URDF).getroot()
    revolute = [joint for joint in root.findall("joint") if joint.get("type") == "revolute"]
    assert len(revolute) == 18, "the robot has eighteen servos"

    for joint in revolute:
        name = joint.get("name")
        axis = joint.find("axis")
        assert axis is not None, f"joint {name} has no axis"
        length = numpy.linalg.norm([float(value) for value in axis.get("xyz").split()])
        assert abs(length - 1.0) < 1e-9, f"the axis of joint {name} is not a unit vector"

        limit = joint.find("limit")
        assert limit is not None, f"joint {name} has no limit"
        for key in ("lower", "upper", "effort", "velocity"):
            assert limit.get(key) is not None, f"joint {name} has no {key} limit"
        lower, upper = float(limit.get("lower")), float(limit.get("upper"))
        assert lower < upper, f"joint {name} has no travel between its limits"


def test_every_material_is_defined_once():
    root = ElementTree.parse(URDF).getroot()
    defined = [material.get("name") for material in root.findall("material")]
    assert len(defined) == len(set(defined)), "a material is defined twice"

    for link in root.findall("link"):
        for material in link.iter("material"):
            used = material.get("name")
            if len(material) == 0:
                assert used in defined, f"link {link.get('name')} uses undefined material {used}"


def test_every_link_has_a_mass_a_real_body_can_have():
    """No link may carry an inertia that no distribution of mass produces.

    Twelve of them did: the tensors were typed in as placeholders, and their largest
    principal moment exceeded the sum of the other two. A physics engine either refuses such a
    model or integrates it into nonsense. The values are now derived from the meshes by
    ``hexapod_convert inertia``; this keeps a hand edit from undoing that.
    """
    root = ElementTree.parse(URDF).getroot()
    impossible = []

    for link in root.findall("link"):
        name = link.get("name")
        inertial = link.find("inertial")
        assert inertial is not None, f"link {name} has no inertial"
        if float(inertial.find("mass").get("value")) <= 0.0:
            impossible.append(f"{name}: mass is not positive")
            continue
        entry = {key: float(value) for key, value in inertial.find("inertia").attrib.items()}
        tensor = numpy.array(
            [
                [entry["ixx"], entry["ixy"], entry["ixz"]],
                [entry["ixy"], entry["iyy"], entry["iyz"]],
                [entry["ixz"], entry["iyz"], entry["izz"]],
            ]
        )
        smallest, middle, largest = numpy.linalg.eigvalsh(tensor)
        if smallest <= 0.0 or smallest + middle < largest * (1.0 - 1e-9):
            impossible.append(f"{name}: principal moments {smallest}, {middle}, {largest}")

    assert not impossible, f"links no real body can be: {impossible}"

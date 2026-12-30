# -*- coding: utf-8 -*-
"""Work out rig_mapping.worked_out.json, for a robot without servos. Nothing is measured.

    python3 make_worked_out_mapping.py            # writes the file next to this one
    python3 make_worked_out_mapping.py --check    # only says whether it is up to date

It reads four files of the repository, and nothing else:

    src/hexapod_viewer/model/Hexy.fbx              the rig as exported: where each _FS_jnt is at
                                                   rest, its angle, and the hinge it turns about
    src/hexapod_description/urdf/Hexapod.urdf      the same of each joint of the robot at 0 rad
    src/hexapod_model/src/joint_map.cc             which motor turns which joint of the URDF
    src/hexapod_model/config/joints.yaml           which way each servo turns it

A motor gets the joint of the rig that has its hinge in the same place, x ahead. Its sign is
whether the two turn the same way, times that of joints.yaml. Both rest in the same shape, so the
reference is the angle of the rig at rest, and the 90 degrees of the servo that are 0 rad. If the
hinges or the shapes do not agree the program ends and writes nothing.

THIS PROVES NOTHING ABOUT THE REAL ROBOT. The 3D robot of the dashboard is shown by the same
table, so a sign that is wrong there cancels out.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import struct
import sys
import xml.etree.ElementTree as ElementTree
from collections import namedtuple

import hexapod_link_core as core

# cspell:ignore Kaydara QQQB IIIB calcsize

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = os.path.join(HERE, "..", "..", "src")
FBX = os.path.join(SOURCES, "hexapod_viewer", "model", "Hexy.fbx")
URDF = os.path.join(SOURCES, "hexapod_description", "urdf", "Hexapod.urdf")
JOINT_MAP = os.path.join(SOURCES, "hexapod_model", "src", "joint_map.cc")
SIGNS = os.path.join(SOURCES, "hexapod_model", "config", "joints.yaml")

BODY = "Body_01_FS_jnt"
HINGE_AXES = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}
SERVO_AT_ZERO = 90.0  # kRestRadians of hexapod_model
#: How far, in cm, two hinges or a foot may be from each other and still be the same.
SAME_PLACE = 0.2

#: At rest, in cm and in the axes of the rig, seen from the body: a point of the hinge, the
#: direction it turns about, and the angle the rig reads there. The URDF has no angle.
Hinge = namedtuple("Hinge", "place axis angle", defaults=(None,))


# ------------------------------------------------------------------- matrices
# 4x4 as lists of rows, for column vectors.
def multiply(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def transform(place, angles):
    """Turn about the fixed x, then y, then z, in degrees, and move."""
    (cx, cy, cz), (sx, sy, sz) = (
        [f(math.radians(a)) for a in angles] for f in (math.cos, math.sin)
    )
    return [
        [cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, place[0]],
        [sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, place[1]],
        [-sy, cy * sx, cy * cx, place[2]],
        [0.0, 0.0, 0.0, 1.0],
    ]


def place_of(matrix):
    return tuple(matrix[row][3] for row in range(3))


def direction(matrix, vector):
    return tuple(sum(matrix[r][c] * vector[c] for c in range(3)) for r in range(3))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def distance_to_line(point, place, axis):
    """From a point to the line through ``place`` along ``axis``, a direction of length 1."""
    offset = [a - b for a, b in zip(point, place)]
    return math.sqrt(max(0.0, dot(offset, offset) - dot(offset, axis) ** 2))


# --------------------------------------------------------------------- the rig
def _fbx_nodes(data):
    """The nodes of a binary FBX as ``(name, values, children)``. Arrays are left out."""
    if not data.startswith(b"Kaydara FBX Binary  \x00"):
        raise core.LinkError("the model is not a binary FBX")
    wide = struct.unpack_from("<I", data, 23)[0] >= 7500
    head = struct.Struct("<QQQB" if wide else "<IIIB")
    numbers = {"Y": "<h", "C": "<b", "I": "<i", "F": "<f", "D": "<d", "L": "<q"}

    def read(at):
        end, count, _, length = head.unpack_from(data, at)
        at += head.size
        if not end:
            return None, at
        name, values = data[at : at + length].decode("latin1"), []
        at += length
        for _ in range(count):
            kind = chr(data[at])
            at += 1
            if kind in numbers:
                values.append(struct.unpack_from(numbers[kind], data, at)[0])
                at += struct.calcsize(numbers[kind])
            elif kind in "SR":
                size = struct.unpack_from("<I", data, at)[0]
                text = data[at + 4 : at + 4 + size]
                values.append(text.decode("utf-8", "replace") if kind == "S" else None)
                at += 4 + size
            else:
                values.append(None)
                at += 12 + struct.unpack_from("<I", data, at + 8)[0]
        children = []
        while at < end:
            child, at = read(at)
            if child:
                children.append(child)
        return (name, values, children), end

    nodes, at = [], 27
    while True:
        node, at = read(at)
        if node is None:
            return nodes
        nodes.append(node)


def rig_transforms(path=FBX):
    """``{joint: (its parent or None, its transform in the parent)}`` of the export, at rest."""
    with open(path, "rb") as handle:
        sections = {name: children for name, _, children in _fbx_nodes(handle.read())}
    models = {}
    for name, values, children in sections["Objects"]:
        if name != "Model":
            continue
        found = {
            entry[1][0]: entry[1][4:]
            for child in children
            if child[0] == "Properties70"
            for entry in child[2]
        }
        turned = [found.get(key, (0.0,) * 3) for key in ("PreRotation", "PostRotation")]
        if any(map(any, turned)) or found.get("RotationOrder", (0,))[0]:
            raise core.LinkError("%s of the model turns in a way not known here" % values[1])
        local = transform(
            found.get("Lcl Translation", (0.0,) * 3), found.get("Lcl Rotation", (0.0,) * 3)
        )
        models[values[0]] = values[1].split("\0")[0], local
    parents = {
        values[1]: values[2]
        for _, values, _ in sections["Connections"]
        if values[0] == "OO" and values[1] in models and values[2] in models
    }
    return {
        name: (models[parents[key]][0] if key in parents else None, local)
        for key, (name, local) in models.items()
    }


def rig_hinges(transforms):
    """``{attribute the panel reads: Hinge}``."""

    def from_body(joint):
        parent, local = transforms[joint]
        if joint == BODY or parent is None:
            return transform((0, 0, 0), (0, 0, 0))
        return multiply(from_body(parent), local)

    hinges = {}
    for joint, (_, local) in transforms.items():
        match = re.fullmatch(r"[LR]_\w+_Leg_(coxa|femur|tibia)_FS_jnt", joint)
        if not match:
            continue
        axis = HINGE_AXES[match.group(1)]
        matrix = from_body(joint)
        as_maya = [local[row][column] for column in range(4) for row in range(4)]
        hinges["%s.%s" % (joint, axis)] = Hinge(
            place_of(matrix),
            direction(matrix, (0, 1, 0) if axis == "rotateY" else (0, 0, 1)),
            core.hinge_angle(as_maya, axis),
        )
    return hinges


# ------------------------------------------------------------------- the robot
def in_rig(vector):
    """From the axes of the URDF, x ahead, y left, z up, to those of the rig, y up."""
    return vector[0], vector[2], -vector[1]


def urdf_transforms(path=URDF):
    """``{joint: (parent link, its transform there, its axis)}``.

    A joint and its link share a name.
    """
    joints = {}
    for joint in ElementTree.parse(path).getroot().findall("joint"):
        origin, axis = joint.find("origin"), joint.find("axis")
        place, turned = (
            [float(number) for number in origin.get(key).split()] for key in ("xyz", "rpy")
        )
        joints[joint.get("name")] = (
            joint.find("parent").get("link"),
            transform([100.0 * p for p in place], [math.degrees(a) for a in turned]),
            (
                tuple(float(number) for number in axis.get("xyz").split())
                if axis is not None
                else None
            ),
        )
    return joints


def urdf_hinge(joints, name):
    def from_body(joint):
        if joint not in joints:
            return transform((0, 0, 0), (0, 0, 0))
        parent, local, _ = joints[joint]
        return multiply(from_body(parent), local)

    matrix = from_body(name)
    return Hinge(in_rig(place_of(matrix)), in_rig(direction(matrix, joints[name][2])))


def motors_and_signs(joint_map=JOINT_MAP, signs=SIGNS):
    """``{motor: (joint of the URDF, +1 or -1)}``, from the one table of each."""
    with open(joint_map, encoding="utf-8") as handle:
        pairs = re.findall(r'\.motor = "(\w+)", \.joint = "(\w+)"', handle.read())
    with open(signs, encoding="utf-8") as handle:
        listed = re.search(r"^\s*joint_signs:\s*\[([^\]]*)\]", handle.read(), re.MULTILINE)
    numbers = [float(number) for number in listed.group(1).split(",")] if listed else []
    if len(numbers) != len(pairs) or {motor for motor, _ in pairs} != set(core.MOTORS):
        raise core.LinkError("joint_map.cc and joints.yaml do not name the 18 motors")
    if any(number not in (1.0, -1.0) for number in numbers):
        raise core.LinkError("joints.yaml: a sign is +1 or -1")
    return {motor: (joint, int(sign)) for (motor, joint), sign in zip(pairs, numbers)}


# ----------------------------------------------------------------- the mapping
def work_out(hinges, joints, motors):
    """The mapping, or a refusal that names the motor whose joints do not agree."""
    mapping = {
        "_warning": "WORKED OUT, NOT MEASURED. The signs and references come from the export of "
        "the rig and from the robot's own table, so that the 3D robot of the dashboard looks like "
        "the rig. They prove nothing about the real robot, and are only for one without a servo "
        "node. Written by make_worked_out_mapping.py: do not edit.",
        "_worked_out": True,
        # For a panel from before this file, which knows no other way to refuse it.
        "_local_only": True,
    }
    for motor in core.MOTORS:
        name, sign = motors[motor]
        wanted, segment = urdf_hinge(joints, name), name.split("_")[-2]
        nearest, attribute = min(
            (distance_to_line(hinge.place, wanted.place, wanted.axis), attribute)
            for attribute, hinge in hinges.items()
            if "_%s_FS_jnt" % segment in attribute
        )
        hinge = hinges[attribute]
        same_way = dot(hinge.axis, wanted.axis)
        if nearest > SAME_PLACE or abs(same_way) < 0.999:
            raise core.LinkError("%s: the rig has no joint like %s" % (motor, name), joint=motor)
        if segment == "tibia":
            foot = in_rig(place_of(joints[name.replace("tibia", "foot")][1]))
            check_rest(motor, hinges, attribute, foot)
        mapping[motor] = {
            "attribute": attribute,
            "sign": sign * (1 if same_way > 0 else -1),
            "rig_reference": round(hinge.angle, 3),
            "servo_reference": SERVO_AT_ZERO,
        }
        if segment == "coxa":  # so that the panel finds the leg, whatever its name in the scene
            mapping[motor]["place"] = [round(hinge.place[at], 2) + 0.0 for at in (0, 2)]
    if len({mapping[motor]["attribute"] for motor in core.MOTORS}) != len(core.MOTORS):
        raise core.LinkError("two motors got the same joint of the rig")
    return mapping


def check_rest(motor, hinges, tibia, foot):
    """The robot at 0 rad has to stand as the rig does at rest, or 90 degrees is no reference."""
    angle = math.radians(
        sum(
            hinges[tibia.replace("tibia", segment)].angle  # both turn about the same axis
            for segment in ("femur", "tibia")
        )
    )
    place, axis = hinges[tibia].place, hinges[tibia].axis
    out = (axis[2], 0.0, -axis[0])  # level, square to the hinge, away from the body
    if dot(out, place) < 0:
        out = tuple(-x for x in out)
    shin = tuple(math.cos(angle) * o + math.sin(angle) * up for o, up in zip(out, (0, 1, 0)))
    if distance_to_line(foot, place, shin) > SAME_PLACE:
        raise core.LinkError("%s: the rig and the URDF do not rest alike" % motor, joint=motor)


def text_of(mapping):
    return json.dumps(mapping, indent=2) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="write nothing, fail if out of date")
    arguments = parser.parse_args()
    text = text_of(work_out(rig_hinges(rig_transforms()), urdf_transforms(), motors_and_signs()))
    path = os.path.join(HERE, core.WORKED_OUT_FILE)
    if arguments.check:
        with open(path, encoding="utf-8") as handle:
            current = handle.read() == text
        print("%s is %s" % (core.WORKED_OUT_FILE, "up to date" if current else "OUT OF DATE"))
        return 0 if current else 1
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)
    print("wrote", core.WORKED_OUT_FILE)
    return 0


if __name__ == "__main__":
    sys.exit(main())

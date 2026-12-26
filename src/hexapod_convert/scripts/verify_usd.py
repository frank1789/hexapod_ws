#!/usr/bin/env python3
"""Check a layer written by ``hexapod_convert usd`` against the URDF, with OpenUSD itself.

    python3 -m venv /tmp/usd && /tmp/usd/bin/pip install usd-core numpy
    /tmp/usd/bin/python verify_usd.py Hexapod.urdf Hexapod.usda

The converter writes USD as text without any USD library, so this is the independent reader:
OpenUSD opens the layer, composes it, and every pose, mass, joint frame, axis and limit is
compared with what this script works out from the URDF on its own. It exits 1 on a difference.
"""

import math
import sys
import xml.etree.ElementTree as ElementTree

import numpy
from pxr import Usd, UsdGeom, UsdPhysics

#: Single precision is what USD stores: about seven digits.
TOLERANCE = 2e-6
AXES = {"X": (1.0, 0.0, 0.0), "Y": (0.0, 1.0, 0.0), "Z": (0.0, 0.0, 1.0)}


def numbers(text, default):
    return numpy.array([float(part) for part in (text or default).split()])


def frame(origin):
    """The 4x4 of a URDF ``<origin>``, column vectors: rpy turns about fixed x, then y, then z."""
    xyz = numbers(origin.get("xyz") if origin is not None else None, "0 0 0")
    roll, pitch, yaw = numbers(origin.get("rpy") if origin is not None else None, "0 0 0")
    about_x = [[1, 0, 0], [0, math.cos(roll), -math.sin(roll)], [0, math.sin(roll), math.cos(roll)]]
    about_y = [
        [math.cos(pitch), 0, math.sin(pitch)],
        [0, 1, 0],
        [-math.sin(pitch), 0, math.cos(pitch)],
    ]
    about_z = [[math.cos(yaw), -math.sin(yaw), 0], [math.sin(yaw), math.cos(yaw), 0], [0, 0, 1]]
    matrix = numpy.identity(4)
    matrix[:3, :3] = numpy.array(about_z) @ numpy.array(about_y) @ numpy.array(about_x)
    matrix[:3, 3] = xyz
    return matrix


def turn(quaternion):
    """The 3x3 of a Gf quaternion."""
    w, (x, y, z) = quaternion.GetReal(), quaternion.GetImaginary()
    return numpy.array(
        [
            [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
            [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
            [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
        ]
    )


class Check:
    def __init__(self):
        self.done, self.failed = 0, []

    def close(self, what, got, wanted, tolerance=TOLERANCE):
        self.done += 1
        worst = float(numpy.max(numpy.abs(numpy.asarray(got) - numpy.asarray(wanted))))
        if not worst <= tolerance:
            self.failed.append("%s: off by %.3g" % (what, worst))

    def true(self, what, condition):
        self.done += 1
        if not condition:
            self.failed.append(what)


def world(prim):
    """Where a prim is in the world, column vectors. Gf matrices are for row vectors."""
    matrix = UsdGeom.Xformable(prim).ComputeLocalToWorldTransform(Usd.TimeCode.Default())
    return numpy.array(matrix).T


def main(urdf_file, usd_file):
    robot = ElementTree.parse(urdf_file).getroot()
    stage = Usd.Stage.Open(usd_file)
    check = Check()
    check.true("the stage has a default prim", stage.GetDefaultPrim().IsValid())
    check.true("z is up", UsdGeom.GetStageUpAxis(stage) == "Z")
    check.close("the unit is the metre", UsdGeom.GetStageMetersPerUnit(stage), 1.0, 0.0)
    check.close("and the kilogram", UsdPhysics.GetStageKilogramsPerUnit(stage), 1.0, 0.0)

    joints = {joint.get("name"): joint for joint in robot.findall("joint")}
    above = {joint.find("child").get("link"): joint for joint in joints.values()}

    def placed(link):
        """The frame of a link in the world, from the URDF alone."""
        joint = above.get(link)
        if joint is None:
            return numpy.identity(4)
        return placed(joint.find("parent").get("link")) @ frame(joint.find("origin"))

    prims = {}
    for prim in stage.Traverse():
        if prim.GetTypeName() == "Xform" and prim.GetPath().HasPrefix(
            stage.GetDefaultPrim().GetPath().AppendChild("Geometry")
        ):
            prims[prim.GetName()] = prim
    for link in robot.findall("link"):
        name = link.get("name")
        check.true("link %s is in the stage" % name, name in prims)
        if name not in prims:
            continue
        prim = prims[name]
        check.close("pose of %s" % name, world(prim), placed(name))
        inertial = link.find("inertial")
        if not prim.HasAPI(UsdPhysics.RigidBodyAPI) or inertial is None:
            continue
        mass = UsdPhysics.MassAPI(prim)
        tilt = frame(inertial.find("origin"))
        entry = {key: float(value) for key, value in inertial.find("inertia").attrib.items()}
        written = numpy.array(
            [
                [entry["ixx"], entry["ixy"], entry["ixz"]],
                [entry["ixy"], entry["iyy"], entry["iyz"]],
                [entry["ixz"], entry["iyz"], entry["izz"]],
            ]
        )
        wanted = tilt[:3, :3] @ written @ tilt[:3, :3].T
        axes = turn(mass.GetPrincipalAxesAttr().Get())
        got = axes @ numpy.diag(mass.GetDiagonalInertiaAttr().Get()) @ axes.T
        check.close(
            "mass of %s" % name, mass.GetMassAttr().Get(), float(inertial.find("mass").get("value"))
        )
        check.close("centre of mass of %s" % name, mass.GetCenterOfMassAttr().Get(), tilt[:3, 3])
        check.close("inertia of %s" % name, got, wanted, TOLERANCE * numpy.max(numpy.abs(wanted)))

    hinges = 0
    for prim in stage.Traverse():
        if not prim.IsA(UsdPhysics.RevoluteJoint):
            continue
        hinges += 1
        name = prim.GetName()
        joint, usd = joints[name], UsdPhysics.RevoluteJoint(prim)
        ends = []
        for body, position, rotation in (
            (usd.GetBody0Rel(), usd.GetLocalPos0Attr(), usd.GetLocalRot0Attr()),
            (usd.GetBody1Rel(), usd.GetLocalPos1Attr(), usd.GetLocalRot1Attr()),
        ):
            local = numpy.identity(4)
            local[:3, :3] = turn(rotation.Get())
            local[:3, 3] = position.Get()
            ends.append(world(stage.GetPrimAtPath(body.GetTargets()[0])) @ local)
        check.close("the two ends of %s meet" % name, ends[0], ends[1])
        child = placed(joint.find("child").get("link"))
        axis = numbers(joint.find("axis").get("xyz"), "1 0 0")
        check.close(
            "axis of %s" % name,
            ends[1][:3, :3] @ numpy.array(AXES[usd.GetAxisAttr().Get()]),
            child[:3, :3] @ (axis / numpy.linalg.norm(axis)),
        )
        limit = joint.find("limit")
        for attribute, key in (
            (usd.GetLowerLimitAttr(), "lower"),
            (usd.GetUpperLimitAttr(), "upper"),
        ):
            check.close(
                "%s limit of %s" % (key, name),
                attribute.Get(),
                math.degrees(float(limit.get(key))),
                1e-4,
            )
    wanted_hinges = sum(
        joint.get("type") in ("revolute", "continuous") for joint in joints.values()
    )
    check.true("%d hinges, the URDF has %d" % (hinges, wanted_hinges), hinges == wanted_hinges)

    meshes = 0
    for prim in stage.Traverse():
        if prim.IsA(UsdGeom.Mesh):
            meshes += 1
            mesh = UsdGeom.Mesh(prim)
            points, indices = mesh.GetPointsAttr().Get(), mesh.GetFaceVertexIndicesAttr().Get()
            check.true(
                "mesh %s has its points" % prim.GetPath(),
                bool(points) and bool(indices) and max(indices) < len(points),
            )
    wanted_meshes = len(robot.findall(".//mesh"))
    check.true("%d meshes, the URDF has %d" % (meshes, wanted_meshes), meshes == wanted_meshes)

    roots = [str(p.GetPath()) for p in stage.Traverse() if p.HasAPI(UsdPhysics.ArticulationRootAPI)]
    print("articulation roots: %s" % ", ".join(roots))
    print("%d checks, %d failed" % (check.done, len(check.failed)))
    for failure in check.failed:
        print("FAILED " + failure)
    return 1 if check.failed else 0


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(main(sys.argv[1], sys.argv[2]))

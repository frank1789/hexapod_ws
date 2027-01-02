# -*- coding: utf-8 -*-
"""Everything the link reads from and writes to the Maya scene. Main thread only.

Angles are read from the FS joints (``L_Front_Leg_femur_FS_jnt``), which follow IK
and FK alike. Only controls (``_ctrl``) are ever written: the rig drives its joints.
"""

from __future__ import annotations

import math

import hexapod_link_core as core
import hexapod_link_gait as gait

LEGS = tuple(
    "%s_%s_Leg" % (side, position) for side in ("L", "R") for position in ("Front", "Mid", "Back")
)
#: The axis each segment turns about, in joint order.
HINGE_AXES = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}
#: Carries the whole robot, feet included. The walk moves it.
WALK_CONTROL = "Base_main_secondary_ctrl"
#: What the coxae hang on.
BODY_JOINT = "Body_01_FS_jnt"
#: Follows it: where the robot is in the world.
BASE_JOINT = "Base_main_FS_jnt"
#: How far apart, in cm, the rig and the robot may rest the same foot.
SAME_REST = 0.5


class Rig:
    @staticmethod
    def _require(node):
        import maya.cmds as cmds

        if not cmds.objExists(node):
            raise core.LinkError("%s is not in this scene" % node)

    @staticmethod
    def require_units():
        """getAttr and setAttr use the scene's units; the link assumes these."""
        import maya.cmds as cmds

        angle, length = cmds.currentUnit(query=True, angle=True), cmds.currentUnit(
            query=True, linear=True
        )
        if angle != "deg" or length != "cm":
            raise core.LinkError(
                "the scene works in %s and %s, the link needs deg and cm "
                "(Preferences > Settings > Working Units)" % (angle, length)
            )

    def _hinge(self, attribute):
        """Angle of one FS joint, as evaluated now."""
        import maya.cmds as cmds

        joint, axis = attribute.split(".")
        self._require(joint)
        try:
            return core.hinge_angle(cmds.getAttr(joint + ".matrix"), axis)
        except core.LinkError as error:
            raise core.LinkError("%s: %s" % (joint, error))

    def read_joints(self):
        """Angles of the 18 FS joints in degrees, by name. Needs no mapping: for display."""
        self.require_units()
        return {
            "%s_%s_FS_jnt" % (leg, segment): self._hinge("%s_%s_FS_jnt.%s" % (leg, segment, axis))
            for leg in LEGS
            for segment, axis in HINGE_AXES.items()
        }

    def read_pose(self, mapping):
        """Angles of the FS joints, as evaluated now, converted to servo angles."""
        self.require_units()
        values = {}
        for motor in core.MOTORS:
            attribute = mapping[motor]["attribute"]
            try:
                values[attribute] = self._hinge(attribute)
            except core.LinkError as error:
                raise core.LinkError(str(error), joint=motor)
        return core.build_pose(mapping, values)

    def read_leg_places(self):
        """Where each coxa is on the body, as ``{leg: (x, z)}`` in cm. No pose changes it."""
        import maya.api.OpenMaya as om
        import maya.cmds as cmds

        self.require_units()
        self._require(BODY_JOINT)
        to_body = om.MMatrix(cmds.getAttr(BODY_JOINT + ".worldInverseMatrix[0]"))
        places = {}
        for leg in LEGS:
            coxa = leg + "_coxa_FS_jnt"
            if not cmds.objExists(coxa):
                found = cmds.ls("*_coxa_FS_jnt", recursive=True) or ["none"]
                raise core.LinkError(
                    "%s is not in this scene. Coxae found: %s. Open the scene of the robot, not "
                    "referenced under another name" % (coxa, ", ".join(sorted(found)))
                )
            matrix = om.MMatrix(cmds.getAttr(coxa + ".worldMatrix[0]")) * to_body
            places[leg] = matrix.getElement(3, 0), matrix.getElement(3, 2)
        return places

    def read_place(self):
        """Where the base is in the world, as ``(x, z, heading)`` in cm and degrees."""
        import maya.cmds as cmds

        self.require_units()
        self._require(BASE_JOINT)
        m = cmds.getAttr(BASE_JOINT + ".worldMatrix[0]")
        return m[12], m[14], math.degrees(math.atan2(-m[2], m[0]))

    def reach_errors(self):
        """Distance from each foot to its IK target. Legs in FK have no target."""
        import maya.cmds as cmds

        errors = {}
        for leg in LEGS:
            tip, target, switch = (
                leg + "_tip_jnt",
                leg + "_ik_tip_ctrl",
                leg + "_ik_fk_switch_ctrl.ik_fk_switch",
            )
            for node in (tip, target, switch):
                self._require(node)
            if cmds.getAttr(switch) > 0.0:
                continue
            a = cmds.xform(tip, query=True, worldSpace=True, translation=True)
            b = cmds.xform(target, query=True, worldSpace=True, translation=True)
            errors[leg] = math.dist(a, b)
        return errors

    def move(self, layout, inputs, elapsed, speed=1.0, tilt=None):
        """Move the body. It stays where it is if a leg cannot reach that far.

        :param tilt: the :class:`core.TiltMode` the body leans by. Nobody can let go of a tilt as
            of a stick, so it holds up nothing else: the other moves go first and alone

        Returns the legs that blocked it.
        """
        self.require_units()
        current = self._read_body(layout)
        leaning = tilt is not None and tilt.begin(layout, inputs, current)
        changed = core.integrate(layout, inputs, current, elapsed, speed, leaning)
        blocked = self._write(changed, current) if changed else []
        return sorted({*blocked, *self._lean(layout, elapsed, speed, tilt)}) if leaning else blocked

    def _read_body(self, layout):
        import maya.cmds as cmds

        current = {}
        for axis in layout["axes"]:
            self._require(axis["attribute"])
            current[axis["attribute"]] = cmds.getAttr(axis["attribute"])
        return current

    def _lean(self, layout, elapsed, speed, tilt):
        """One step towards the tilt. Returns the legs that held it, even if a part of it went."""
        current, held = self._read_body(layout), []
        for changed in tilt.leans(layout, current, elapsed, speed):
            blocked = self._write(changed, current)
            held = held or blocked
            if not blocked:
                break
        tilt.arrived(self._read_body(layout), elapsed)
        return held

    def follow(self, follower, walk, elapsed):
        """Walk as the robot does. The rig stays as it is if a leg cannot reach that far.

        Each foot of the walk moves the leg that stands in its place, whatever its name.
        Returns the legs that blocked it.
        """
        import maya.api.OpenMaya as om
        import maya.cmds as cmds

        self.require_units()
        walk = gait.on_rig(walk, self.read_leg_places())
        place = [WALK_CONTROL + channel for channel in (".translateX", ".translateZ", ".rotateY")]
        self._require(WALK_CONTROL)
        to_base = om.MMatrix(cmds.getAttr(WALK_CONTROL + ".worldInverseMatrix[0]"))
        current = {attribute: cmds.getAttr(attribute) for attribute in place}
        rests, feet, axes = {}, {}, {}
        for leg in LEGS:
            control = leg + "_ik_tip_ctrl"
            self._require(control)
            frame = om.MMatrix(cmds.getAttr(control + ".parentMatrix[0]")) * to_base
            axes[leg] = [[frame.getElement(row, col) for col in range(3)] for row in range(3)]
            rests[leg] = frame.getElement(3, 0), 0.0, frame.getElement(3, 2)
            local = cmds.getAttr(control + ".translate")[0]
            current.update(zip((control + ".translate" + c for c in "XYZ"), local))
            feet[leg] = tuple(
                rests[leg][c] + sum(local[r] * axes[leg][r][c] for r in range(3)) for c in range(3)
            )
        if not walk.walking:
            for leg, foot in walk.feet.items():
                if math.dist(foot, rests[leg]) > SAME_REST:
                    raise core.LinkError(
                        "%s rests at (%.1f, %.1f) cm in the rig and at (%.1f, %.1f) on the robot. "
                        "Correct rest_x and rest_y in gait.yaml"
                        % (leg, rests[leg][0], rests[leg][2], foot[0], foot[2])
                    )

        step = follower.follow(walk, feet, elapsed)
        if step is None:
            return []
        for leg in LEGS:
            switch = leg + "_ik_fk_switch_ctrl.ik_fk_switch"
            self._require(switch)
            if cmds.getAttr(switch) > 0.0:
                raise core.LinkError("%s is in FK. Set %s to 0 to walk" % (leg, switch))
        changed = dict(zip(place, gait.compose(tuple(current[a] for a in place), step.moved)))
        for leg, foot in step.feet.items():
            offset = [a - b for a, b in zip(foot, rests[leg])]
            for axis, name in zip(axes[leg], "XYZ"):
                changed["%s_ik_tip_ctrl.translate%s" % (leg, name)] = sum(
                    a * b for a, b in zip(axis, offset)
                )
        blocked = self._write(changed, current)
        if blocked:  # joined again at the next walk: half a step cannot be skipped
            follower.forget()
        return blocked

    def _write(self, changed, current):
        """Set the controls, or put them back whole if a leg cannot follow."""
        import maya.cmds as cmds

        before = self.reach_errors()
        cmds.undoInfo(stateWithoutFlush=False)  # keep the undo queue clean
        try:
            for attribute, value in changed.items():
                cmds.setAttr(attribute, value)
            blocked = core.legs_out_of_reach(before, self.reach_errors())
            if blocked:  # back to the last valid pose, whole
                for attribute in changed:
                    cmds.setAttr(attribute, current[attribute])
        finally:
            cmds.undoInfo(stateWithoutFlush=True)
        return blocked

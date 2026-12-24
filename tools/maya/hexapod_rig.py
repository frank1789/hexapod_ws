# -*- coding: utf-8 -*-
"""Everything the link reads from and writes to the Maya scene. Main thread only.

Angles are read from the FS joints (``L_Front_Leg_femur_FS_jnt``), which follow IK
and FK alike. Only controls (``_ctrl``) are ever written: the rig drives its joints.
"""

from __future__ import annotations

import math

import hexapod_link_core as core

LEGS = tuple(
    "%s_%s_Leg" % (side, position) for side in ("L", "R") for position in ("Front", "Mid", "Back")
)
#: The axis each segment turns about, in joint order.
HINGE_AXES = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}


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

    def move(self, layout, inputs, elapsed, speed=1.0):
        """Move the body, or leave it alone. Returns the legs that blocked it."""
        import maya.cmds as cmds

        self.require_units()
        current = {}
        for axis in layout["axes"]:
            self._require(axis["attribute"])
            current[axis["attribute"]] = cmds.getAttr(axis["attribute"])
        changed = core.integrate(layout, inputs, current, elapsed, speed)
        if not changed:
            return []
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

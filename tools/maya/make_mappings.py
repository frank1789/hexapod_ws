# -*- coding: utf-8 -*-
"""Write rig_mapping.json (real, unmeasured) and rig_mapping.test.json (invented)."""

import json
import os

import hexapod_link_core as core

HERE = os.path.dirname(os.path.abspath(__file__))
# A, B, C are the robot's front, middle and back legs (the word of the owner, 20 Dec 2026). The
# front is taken to be +X, as in the walk, in the 3D robot and in the names of the rig since
# 29 Dec 2026. Nobody has checked on the robot that the motors A are at the end it walks to.
# If they are not, turn by half a turn: A with C and L with R as well. A with C alone mirrors it.
LEGS = {"A": "front", "B": "mid", "C": "back"}
#: What each FS joint reads at rest, in degrees, in the export of 29 Dec 2026.
COXA_REST = {
    "L_front": 60.013,
    "L_mid": 90.0,
    "L_back": 120.013,
    "R_front": -60.0,
    "R_mid": -90.0,
    "R_back": -120.0,
}
REST = {"femur": 0.004, "tibia": -93.68}
AXIS = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}


def entries(fill):
    out = {}
    for side in ("L", "R"):
        for leg, along in LEGS.items():
            position = "%s_%s" % (side, along)
            for segment, axis in AXIS.items():
                name = core.LEG_NAMES[position]
                entry = {"attribute": "%s_%s_FS_jnt.%s" % (name, segment, axis)}
                entry.update(fill)
                if fill["sign"] is not None:  # the test mapping: rest pose = 90 degrees
                    entry["rig_reference"] = REST.get(segment, COXA_REST[position])
                if segment == "coxa":  # the panel finds the leg by it, whatever its name
                    entry["place"] = list(core.LEG_PLACES[position])
                out["%s_%s%s" % (side, segment, leg)] = entry
    return out


real = {
    "_comment": "servo = servo_reference + sign * (rig - rig_reference), rig being the "
    "angle of the FS joint about its hinge. "
    "sign, rig_reference and servo_reference are measured on the "
    "robot: null until then, and the link refuses to send."
}
real.update(entries({"sign": None, "rig_reference": None, "servo_reference": None}))

test = {
    "_warning": "INVENTED VALUES FOR LOCAL TESTS ONLY. UNFIT FOR THE ROBOT: "
    "signs and references were never measured. Never use with "
    "any address other than 127.0.0.1.",
    "_local_only": True,
}  # enforced by hexapod_link_core.check_destination
test.update(entries({"sign": 1, "rig_reference": None, "servo_reference": 90.0}))

for name, data in (("rig_mapping.json", real), ("rig_mapping.test.json", test)):
    with open(os.path.join(HERE, name), "w", encoding="utf-8", newline="\n") as handle:
        json.dump(data, handle, indent=2)
        handle.write("\n")
    print("wrote", name, sum(not key.startswith("_") for key in data), "motors")

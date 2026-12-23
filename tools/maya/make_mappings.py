# -*- coding: utf-8 -*-
"""Write rig_mapping.json (real, unmeasured) and rig_mapping.test.json (invented)."""

import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
# A, B, C are the robot's front, middle and back legs (confirmed by the user, 20 Dec
# 2026). The R side of the rig is the L side turned by 180 degrees, not mirrored, so
# L_Front and R_Front are diagonal. With L on the robot's left the front is at -X:
# the R names are right and the L ones are swapped.
LEGS = {"L": {"A": "Back", "B": "Mid", "C": "Front"}, "R": {"A": "Front", "B": "Mid", "C": "Back"}}
#: What each FS joint reads at rest, in degrees (measured in the scene, 23 Dec 2026).
COXA_REST = {
    "L_Front": -60.0,
    "L_Mid": -90.0,
    "L_Back": 240.0,
    "R_Front": 120.013,
    "R_Mid": 90.0,
    "R_Back": 60.013,
}
REST = {"femur": 0.004, "tibia": -93.68}
AXIS = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}


def entries(fill):
    out = {}
    for side in ("L", "R"):
        for leg, position in LEGS[side].items():
            for segment, axis in AXIS.items():
                entry = {"attribute": "%s_%s_Leg_%s_FS_jnt.%s" % (side, position, segment, axis)}
                entry.update(fill)
                if fill["sign"] is not None:  # the test mapping: rest pose = 90 degrees
                    entry["rig_reference"] = REST.get(
                        segment, COXA_REST["%s_%s" % (side, position)]
                    )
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

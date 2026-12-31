"""The body of the walk moves as the one of the Maya panel: the same numbers, controls and curve.

gait.yaml is the authority for the robot. The panel cannot read it, since it runs on a workstation
without this workspace, so it has its own copy in link_config.json and this holds the two together.
"""

import json
from pathlib import Path

import pytest
import yaml

PACKAGE = Path(__file__).resolve().parents[1]
PANEL = PACKAGE.parents[1] / "tools" / "maya" / "link_config.json"
GAIT = yaml.safe_load((PACKAGE / "config" / "gait.yaml").read_text())["/**"]["ros__parameters"]
CONFIG = json.loads(PANEL.read_text())
AXES = {axis["attribute"]: axis for axis in CONFIG["layout"]["axes"]}


@pytest.mark.parametrize(
    "attribute, terms, rate, least, most",
    [
        # The rig counts in cm. Its +X is ahead and its +Z the right, the y of the walk the left.
        (
            "translateX",
            {"Up": 1.0, "Down": -1.0},
            100 * GAIT["body_shift_rate"],
            -100 * GAIT["body_shift_max"],
            100 * GAIT["body_shift_max"],
        ),
        (
            "translateZ",
            {"Right": 1.0, "Left": -1.0},
            100 * GAIT["body_shift_rate"],
            -100 * GAIT["body_shift_max"],
            100 * GAIT["body_shift_max"],
        ),
        (
            "translateY",
            {"R2": 1.0, "L2": -1.0},
            100 * GAIT["body_height_rate"],
            100 * GAIT["body_height_min"],
            100 * GAIT["body_height_max"],
        ),
        (
            "rotateY",
            {"L1": 1.0, "R1": -1.0},
            GAIT["body_yaw_rate_deg_s"],
            -GAIT["body_yaw_max_deg"],
            GAIT["body_yaw_max_deg"],
        ),
        (
            "rotateZ",
            {"R3.y": 1.0},
            GAIT["body_tilt_rate_deg_s"],
            -GAIT["body_tilt_max_deg"],
            GAIT["body_tilt_max_deg"],
        ),
        (
            "rotateX",
            {"R3.x": -1.0},
            GAIT["body_tilt_rate_deg_s"],
            -GAIT["body_tilt_max_deg"],
            GAIT["body_tilt_max_deg"],
        ),
    ],
)
def test_a_move_of_the_body_is_the_same_in_both(attribute, terms, rate, least, most):
    axis = AXES["Body_01_ctrl." + attribute]
    # What JoypadDrive::ReadBody does with these controls is held by test_body_moves.cpp.
    assert axis["terms"] == terms
    assert axis["rate"] == pytest.approx(rate)
    assert axis["min"] == pytest.approx(least)
    assert axis["max"] == pytest.approx(most)
    assert axis.get("rest", 0.0) == 0.0


def test_the_sticks_answer_the_same_in_both():
    assert CONFIG["dead_zone"] == GAIT["dead_zone"]
    assert CONFIG["stick_curve"] == GAIT["stick_curve"]
    assert CONFIG["y_sign"] == 1
    assert 1000 * CONFIG["silence_timeout_s"] == GAIT["joypad_timeout_ms"]


def test_select_is_the_one_control_that_differs():
    """Select recentres the panel and makes the robot follow the tilt of the joypad.

    So the owner decided on 30 December 2026. Whoever changes the panel changes doc/gait.md,
    tools/maya/README.md and TODO.md with it, which say so.
    """
    assert CONFIG["layout"]["reset_button"] == "Select"

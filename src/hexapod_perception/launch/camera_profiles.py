# -*- coding: utf-8 -*-
"""The sizes and rates the D455 has, for the launch files that ask it for one or stream it.

Not a launch file. realsense_d455.launch.py and camera_streaming.launch.py load it from the
directory they are in, so the camera and the streaming refuse the same words.
"""

# The profiles of each stream, width x height x pictures a second: those realsense2_camera 4.59.2
# lists for a D455 on USB 3 in `ros2 param describe /d455 depth_module.depth_profile` and
# `rgb_camera.color_profile`. The node answers one it does not know with a line in the log and
# its own default, so it is refused here.


def _profiles(rates_of):
    return {f"{size}x{rate}" for size, rates in rates_of.items() for rate in rates}


DEPTH_PROFILES = _profiles(
    {
        "1280x720": (5, 15, 30),
        "848x480": (5, 15, 30, 60, 90),
        "848x100": (100,),
        "640x480": (5, 15, 30, 60, 90),
        "640x360": (5, 15, 30, 60, 90),
        "480x270": (5, 15, 30, 60, 90),
        "424x240": (5, 15, 30, 60, 90),
        "256x144": (90,),
    }
)
# The infrared is the picture the depth is computed from, and has to have its profile. Tried on
# 28 December 2026: asked for another rate the camera gave the depth at that of the infrared, 30
# instead of 15, while the node logged 15; asked for another size it gave no infrared at all.
INFRARED_PROFILES = DEPTH_PROFILES - {"256x144x90"}
COLOR_PROFILES = _profiles(
    {
        "1280x800": (5, 10, 15, 30),
        "1280x720": (5, 10, 15, 30),
        "848x480": (5, 15, 30, 60),
        "640x480": (5, 15, 30, 60),
        "640x360": (5, 15, 30, 60, 90),
        "480x270": (5, 15, 30, 60, 90),
        "424x240": (5, 15, 30, 60, 90),
    }
)


def _by_size(profile):
    return [int(number) for number in profile.split("x")]


def _checked(argument, profile, known):
    if profile not in known:
        names = ", ".join(sorted(known, key=_by_size))
        raise ValueError(f"{argument} is '{profile}', not one of: {names}")
    return profile


def checked_depth(profile):
    """Give back a profile of the depth, or raise ValueError with those there are."""
    return _checked("depth_profile", profile, DEPTH_PROFILES)


def checked_infrared(profile):
    """Give back a profile of the depth that the infrared has as well, or raise ValueError."""
    return _checked("depth_profile with the infrared on", profile, INFRARED_PROFILES)


def checked_color(profile):
    """Give back a profile of the colour picture, or raise ValueError with those there are."""
    return _checked("color_profile", profile, COLOR_PROFILES)


def rate_of(profile):
    """Give the pictures a second of a profile, as text."""
    return profile.split("x")[2]

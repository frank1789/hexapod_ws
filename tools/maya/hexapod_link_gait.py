# -*- coding: utf-8 -*-
"""The walking cycle: which feet move, where to, and how far the base goes. No Maya.

Three feet carry the robot while the other three step, then they change over. A foot
on the ground keeps its place in the world: the base moves over it.

Lengths are cm. Places on the ground are ``(x, z, heading)``, the heading in degrees as
Maya's rotateY counts it: positive to the left, seen from above. Feet are
``(x, height, z)`` offsets from their rest position, along the axes of the base, whose
+X is ahead.
"""

from __future__ import annotations

import math
from collections import namedtuple

import hexapod_link_core as core

#: Feet that step together: the two ends of one side and the middle of the other.
#: By the names of the rig, whose left legs have front and back swapped.
TRIPODS = (
    ("L_Front_Leg", "L_Back_Leg", "R_Mid_Leg"),
    ("R_Front_Leg", "R_Back_Leg", "L_Mid_Leg"),
)

#: ``progress`` runs from 0 to 1 while ``tripod`` steps; ``heights`` is where it started.
State = namedtuple("State", "walking tripod progress heights")
IDLE = State(False, 0, 0.0, {})

#: A step lasts between half and twice its time at full speed.
QUICKEST, SLOWEST = 2.0, 0.5
#: Fastest a stepping foot crosses the ground, in multiples of the walking speed. It
#: matters when the stick is reversed late in a step: the foot then lands short.
FOOT_SPEED = 4.0
AT_REST = 1e-6


def compose(place, moved):
    """Where ``place`` ends up after a movement seen from it."""
    angle = math.radians(place[2])
    c, s = math.cos(angle), math.sin(angle)
    x, z, turned = moved
    return place[0] + x * c + z * s, place[1] - x * s + z * c, place[2] + turned


def relative(start, place):
    """``place`` as seen from ``start``. The opposite of :func:`compose`."""
    angle = math.radians(start[2])
    c, s = math.cos(angle), math.sin(angle)
    x, z = place[0] - start[0], place[1] - start[1]
    return x * c - z * s, x * s + z * c, math.remainder(place[2] - start[2], 360.0)


def _time_inside(x, z, vx, vz, radius):
    """Seconds before a foot moving over the ground leaves the circle of its step."""
    a = vx * vx + vz * vz
    if a == 0.0:
        return math.inf
    b = x * vx + z * vz
    root = b * b - a * (x * x + z * z - radius * radius)
    return max(0.0, (math.sqrt(root) - b) / a) if root > 0.0 else 0.0


def _movement(ahead, aside, turn, seconds):
    """Movement of the base along the arc of constant speeds (cm/s) and turn (rad/s)."""
    angle = turn * seconds
    if abs(angle) < 1e-9:
        return ahead * seconds, aside * seconds, math.degrees(angle)
    along, across = math.sin(angle) / turn, (1.0 - math.cos(angle)) / turn
    return ahead * along + aside * across, aside * along - ahead * across, math.degrees(angle)


def _drive(terms, inputs):
    total = sum(float(k) * inputs.get(name, 0.0) for name, k in terms.items())
    return min(max(total, -1.0), 1.0)


def advance(state, feet, rests, settings, inputs, elapsed, pace=1.0):
    """Walk for ``elapsed`` seconds. Changes nothing it is given.

    Without input a walk that has begun goes on until every foot is down at rest.

    :param feet: ``{leg: (x, height, z)}`` from the rest position
    :param rests: ``{leg: (x, z)}``, the rest positions seen from the base
    :param settings: the ``walk`` section of the joypad settings
    :param pace: the rig speed. It changes how fast the steps are, not how long
    :return: ``(state, feet, movement of the base)``
    """
    speed, aside = (_drive(settings[way], inputs) for way in ("forward", "sideways"))
    top = settings["speed"] * pace / max(1.0, math.hypot(speed, aside))
    speed, aside = speed * top, aside * top
    turn = _drive(settings["turn"], inputs) * math.radians(settings["turn_speed"]) * pace
    moving = bool(speed or aside or turn)
    base = (0.0, 0.0, 0.0)
    if not (moving or state.walking):
        return state, feet, base
    feet = dict(feet)
    _, tripod, progress, heights = state
    if not state.walking:
        tripod, progress = 0, 0.0
        heights = {leg: feet[leg][1] for leg in TRIPODS[tripod]}

    length, normal = settings["step_length"], settings["speed"] / settings["step_length"] * pace
    # How the ground runs under each foot, seen from the base.
    ground = {leg: (-speed - turn * z, -aside + turn * x) for leg, (x, z) in rests.items()}
    fastest = max(math.hypot(*v) for v in ground.values())
    # Feet come down half a stride ahead, to pass their rest position half way.
    ahead = min(length / fastest, 1.0 / (SLOWEST * normal)) / 2.0 if moving else 0.0

    left = max(0.0, min(float(elapsed), core.MAX_STEP_SECONDS))
    while left > 1e-12:
        swinging = TRIPODS[tripod]
        rate, slowed = normal, 1.0
        if moving:  # step in time for the feet on the ground, or make the base wait
            inside = min(
                _time_inside(feet[leg][0], feet[leg][2], *ground[leg], length / 2.0)
                for leg in TRIPODS[1 - tripod]
            )
            needed = (1.0 - progress) / inside if inside > 0.0 else math.inf
            rate = min(max(needed, SLOWEST * normal), QUICKEST * normal)
            slowed = min(1.0, rate / needed)
        seconds = min(left, (1.0 - progress) / rate)
        left -= seconds
        after = min(1.0, progress + rate * seconds)
        landing = after > 1.0 - 1e-9

        moved = _movement(speed * slowed, aside * slowed, turn * slowed, seconds)
        base = compose(base, moved)
        for leg in TRIPODS[1 - tripod]:
            x, height, z = feet[leg]
            here = (rests[leg][0] + x, rests[leg][1] + z, 0.0)
            x, z, _ = relative(moved, here)
            feet[leg] = (x - rests[leg][0], height, z - rests[leg][1])

        eased, eased_after = (p * p * (3.0 - 2.0 * p) for p in (progress, after))
        # The share of the way still to go, so that a new target never makes a foot jump.
        share = 1.0 if landing else (eased_after - eased) / (1.0 - eased)
        for leg in swinging:
            x, _, z = feet[leg]
            to_x, to_z = -ground[leg][0] * ahead, -ground[leg][1] * ahead
            way_x, way_z = (to_x - x) * share, (to_z - z) * share
            way, longest = math.hypot(way_x, way_z), FOOT_SPEED * settings["speed"] * pace * seconds
            if way > longest:
                way_x, way_z = way_x * longest / way, way_z * longest / way
            height = heights[leg] * (1.0 - eased_after)
            height += settings["step_height"] * math.sin(math.pi * after) ** 2
            feet[leg] = (x + way_x, 0.0 if landing else height, z + way_z)
        progress = after
        if landing:
            tripod, progress = 1 - tripod, 0.0
            heights = {leg: feet[leg][1] for leg in TRIPODS[tripod]}
            if not moving and all(math.hypot(*foot) < AT_REST for foot in feet.values()):
                return IDLE, feet, base
    return State(True, tripod, progress, heights), feet, base

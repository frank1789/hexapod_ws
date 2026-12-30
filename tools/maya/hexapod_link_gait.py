# -*- coding: utf-8 -*-
"""Follows the walk of the robot. No Maya.

The walking cycle runs on the Raspberry Pi, in ``src/hexapod_gait``: it chooses the
gait and says where the base and the six feet are. This module reads its messages and
says how to move a rig that may stand somewhere else.

Lengths are cm. Places on the ground are ``(x, z, heading)``, the heading in degrees as
Maya's rotateY counts it: positive to the left, seen from above. Feet are
``(x, height, z)`` seen from the base, whose +X is ahead.
"""

from __future__ import annotations

import json
import math
import re
from collections import namedtuple

import hexapod_link_core as core

GAIT_SCHEMA = 1
#: In the order in which L3 pressed in goes through them.
GAITS = ("tripod", "ripple", "wave")
#: How fast a foot in the air gives up the place where a person had put it, in cm/s.
RETURN_SPEED = 10.0

#: One decoded message. ``feet`` go by the names of the walk, as ``L_front``, until
#: :func:`on_rig` gives them to the legs of a scene. ``step`` is how long and how high a
#: step is, and ``step_range`` the least and the most of each. ``servos`` is what the robot
#: says of its servo node: ``absent``, ``present`` or ``unknown``. All three are ``None`` from a
#: robot whose software is from before them.
Walk = namedtuple(
    "Walk",
    "seq gait selected speed walking base feet step step_range servos",
    defaults=(None, None, None),
)
#: What to do to the rig: how far the base goes, and where the feet are after it.
Step = namedtuple("Step", "moved feet")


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


def endpoints(joypad):
    """Where the walk arrives and where its settings go: the two ports after the joypad's."""
    match = re.fullmatch(r"(tcp://.+):(\d+)", joypad)
    if not match or not 1 <= int(match.group(2)) <= 65533:
        raise core.LinkError("%r is not tcp://host:port" % (joypad,))
    host, port = match.group(1), int(match.group(2))
    return "%s:%d" % (host, port + 1), "%s:%d" % (host, port + 2)


def encode_settings(gait, speed, step=(None, None)):
    """Ask for a gait, for the speed of the steps, and for their length and height.

    ``None`` leaves the gait, the length or the height as it is.
    """
    message = {"schema": GAIT_SCHEMA, "type": "gait_settings", "speed": speed}
    if gait is not None:
        message["gait"] = gait
    for name, size in zip(("step_length", "step_height"), step):
        if size is not None:
            message[name] = round(size / 100.0, 6)
    return json.dumps(message)


def missing_step(asked, step):
    """What of ``asked`` the robot does not have yet, as it says itself in ``step``."""
    return tuple(
        None if size is None or (step and abs(size - step[index]) < 1e-3) else size
        for index, size in enumerate(asked)
    )


def _numbers(values, count, what):
    if not isinstance(values, list) or len(values) != count:
        raise core.LinkError("%s must be %d numbers" % (what, count))
    return [core.number(value, what) for value in values]


def _step(message):
    """The step and its range, or twice ``None`` when the robot says nothing of either."""
    names = ("step_length", "step_height")
    if not any(name in message for name in names):
        return None, None

    def size(name):
        metres = core.number(message.get(name), name)
        if metres <= 0.0:
            raise core.LinkError("%s is not above zero" % name)
        return round(100.0 * metres, 4)

    ends = tuple((size(name + "_min"), size(name + "_max")) for name in names)
    return tuple(size(name) for name in names), ends


def decode_gait(payload):
    """Decode one message of the walk, refusing anything malformed."""
    try:
        text = payload.decode("utf-8") if isinstance(payload, bytes) else payload
        message = json.loads(text)
    except ValueError:
        raise core.LinkError("the walk is not JSON")
    if not isinstance(message, dict) or message.get("type") != "gait":
        raise core.LinkError("the walk is not a gait message")
    if message.get("schema") != GAIT_SCHEMA:
        raise core.LinkError("unknown gait schema %r" % (message.get("schema"),))
    seq, walking, feet = message.get("seq"), message.get("walking"), message.get("feet")
    if isinstance(seq, bool) or not isinstance(seq, int):
        raise core.LinkError("seq is not an integer")
    for key in ("gait", "selected"):
        if message.get(key) not in GAITS:
            raise core.LinkError("%s is %r, not a known gait" % (key, message.get(key)))
    speed = core.number(message.get("speed"), "speed")
    if speed <= 0.0:
        raise core.LinkError("speed is not above zero")
    if not isinstance(walking, bool) or not isinstance(feet, dict):
        raise core.LinkError("walking must be true or false, and feet a JSON object")
    ahead, left, yaw = _numbers(message.get("base"), 3, "base")
    placed = {}
    for name in core.LEG_PLACES:
        x, y, z = _numbers(feet.get(name), 3, "foot " + name)
        placed[name] = (100.0 * x, 100.0 * z, -100.0 * y)
    base = (100.0 * ahead, -100.0 * left, math.degrees(yaw))
    servos = message.get("servos")
    return Walk(
        seq,
        message["gait"],
        message["selected"],
        speed,
        walking,
        base,
        placed,
        *_step(message),
        servos if isinstance(servos, str) else None,
    )


def on_rig(walk, places):
    """The same walk with each foot under the name of the leg of the rig that stands there.

    :param places: ``{leg: (x, z)}`` of the coxae in the scene, seen from the body
    :raises LinkError: for a rig whose legs cannot be told
    """
    legs = core.legs_by_place(places)
    return walk._replace(feet={leg: walk.feet[position] for position, leg in legs.items()})


class Follower:
    """Turns the walk of the robot into movements of a rig that stands anywhere.

    It joins a walk only at its beginning: a rig that is switched on, or that could not
    follow, waits until the robot stands.
    """

    def __init__(self):
        self._last, self._by_hand = None, {}
        #: True while the robot walks and the rig does not follow.
        self.waiting = False

    @property
    def following(self):
        """True in the middle of a walk."""
        return self._last is not None and self._last.walking

    def forget(self):
        self._last, self._by_hand, self.waiting = None, {}, False

    def follow(self, walk, feet, elapsed):
        """Follow one message.

        :param feet: ``{leg: (x, height, z)}`` of the rig now, seen from its base
        :return: a :class:`Step`, or ``None`` when the rig stays as it is
        """
        last = self._last
        if last is not None and walk.seq < last.seq:  # the robot started again, from zero
            last = None
        if last is None or not (last.walking or walk.walking):
            self.waiting = last is None and walk.walking
            self._last, self._by_hand = None if self.waiting else walk, {}
            return None
        if not last.walking:
            self._by_hand = {
                leg: tuple(a - b for a, b in zip(feet[leg], last.feet[leg])) for leg in walk.feet
            }
        moved = relative(last.base, walk.base)
        for leg, (x, height, z) in self._by_hand.items():
            if walk.feet[leg][1] > 0.0:  # in the air: give the difference up
                size = math.hypot(x, height, z)
                keep = max(0.0, 1.0 - RETURN_SPEED * elapsed / size) if size else 0.0
                self._by_hand[leg] = (x * keep, height * keep, z * keep)
            else:  # it stands: the difference stays put too
                x, z, _ = relative((0.0, 0.0, moved[2]), (x, z, 0.0))
                self._by_hand[leg] = (x, height, z)
        self._last = walk
        return Step(
            moved,
            {
                leg: tuple(a + b for a, b in zip(foot, self._by_hand[leg]))
                for leg, foot in walk.feet.items()
            },
        )

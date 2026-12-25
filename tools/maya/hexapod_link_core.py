# -*- coding: utf-8 -*-
"""Maya-free half of the hexapod link: joypad decoding and angle conversion.

Nothing here imports ``maya`` or ``zmq``, so it runs under any Python 3 and is
covered by ``test_hexapod_link_core.py``.
"""

from __future__ import annotations

import json
import math
import os
import re

JOYPAD_SCHEMA = 1
STICKS = ("L3", "R3")
TRIGGERS = ("L2", "R2")
BUTTONS = (
    "Cross",
    "Circle",
    "Triangle",
    "Square",
    "L1",
    "R1",
    "L3",  # the sticks pressed in; how they lean is L3.x, L3.y, R3.x and R3.y
    "R3",
    "Select",
    "Start",
    "Playstation",
    "Up",
    "Down",
    "Left",
    "Right",
)
#: Handled by the Raspberry Pi itself. Never bound to anything here: Start would
#: energise the robot at the same time as it moved the rig.
RESERVED_BUTTONS = {"Playstation": "STOP", "Start": "arming the robot"}

#: How far a foot may be from its IK target, in cm, before the leg counts as
#: out of reach. At rest the error is 0.0; solver noise stays near 0.0001.
REACH_TOLERANCE = 0.05

MOTORS = tuple(
    "%s_%s%s" % (side, segment, leg)
    for side in ("L", "R")
    for leg in ("A", "B", "C")
    for segment in ("coxa", "femur", "tibia")
)
MIN_SERVO, MAX_SERVO = 0.0, 180.0
MAPPING_FIELDS = ("attribute", "sign", "rig_reference", "servo_reference")

#: Longest step the joypad integration accepts. A stalled Maya must not turn
#: into one large jump of the rig when it wakes up.
MAX_STEP_SECONDS = 0.1


class LinkError(ValueError):
    """A refusal that names the joint (or input) responsible."""

    def __init__(self, message, joint=None):
        super().__init__(message)
        self.joint = joint


def _number(value, what):
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise LinkError("%s is %r, not a number" % (what, value))
    if not math.isfinite(value):
        raise LinkError("%s is not finite" % what)
    return float(value)


# --------------------------------------------------------------- joypad side
def decode_joypad(payload, y_sign=1.0):
    """Decode one joypad message. The only place that knows the wire format.

    :param payload: ``bytes`` or ``str`` holding one JSON object
    :param y_sign: +1 or -1, applied to both sticks' y (its sign is unconfirmed)
    :return: ``{"seq", "sticks": {name: (x, y)}, "triggers": {name: v},
        "buttons": {name: 0|1}}``
    :raises LinkError: on anything malformed. Nothing is guessed or repaired.
    """
    if isinstance(payload, (bytes, bytearray)):
        try:
            payload = bytes(payload).decode("utf-8")
        except UnicodeDecodeError:
            raise LinkError("joypad message is not UTF-8")
    try:
        # json accepts NaN and Infinity by default; refuse them at the source.
        message = json.loads(payload, parse_constant=lambda name: float("nan"))
    except (TypeError, ValueError):
        raise LinkError("joypad message is not JSON")
    if not isinstance(message, dict):
        raise LinkError("joypad message is not a JSON object")
    if message.get("schema") != JOYPAD_SCHEMA or isinstance(message.get("schema"), bool):
        raise LinkError("unknown joypad schema %r" % (message.get("schema"),))
    if message.get("type") != "joypad":
        raise LinkError("message type is %r, not 'joypad'" % (message.get("type"),))
    if y_sign not in (1, -1, 1.0, -1.0):
        raise LinkError("y_sign must be +1 or -1")

    sticks_in, triggers_in = message.get("sticks"), message.get("triggers")
    buttons_in = message.get("buttons", {})
    if (
        not isinstance(sticks_in, dict)
        or not isinstance(triggers_in, dict)
        or not isinstance(buttons_in, dict)
    ):
        raise LinkError("sticks, triggers and buttons must be JSON objects")

    sticks = {}
    for name in STICKS:
        pair = sticks_in.get(name)
        if not isinstance(pair, (list, tuple)) or len(pair) != 2:
            raise LinkError("stick %s must be [x, y]" % name)
        x, y = _number(pair[0], name + ".x"), _number(pair[1], name + ".y")
        if abs(x) > 1.0 or abs(y) > 1.0:
            raise LinkError("stick %s is outside -1..1" % name)
        sticks[name] = (x, y * float(y_sign))
    triggers = {}
    for name in TRIGGERS:
        value = _number(triggers_in.get(name), "trigger " + name)
        if not 0.0 <= value <= 1.0:
            raise LinkError("trigger %s is outside 0..1" % name)
        triggers[name] = value
    buttons = {}
    for name in BUTTONS:  # a button the sender leaves out is not pressed
        value = buttons_in.get(name, 0)
        if value not in (0, 1) or isinstance(value, float) and not value.is_integer():
            raise LinkError("button %s is %r, not 0 or 1" % (name, value))
        buttons[name] = int(value)

    seq = message.get("seq")
    if seq is not None and (isinstance(seq, bool) or not isinstance(seq, int)):
        raise LinkError("seq is not an integer")
    return {"seq": seq, "sticks": sticks, "triggers": triggers, "buttons": buttons}


def stick_curve(config):
    """Read the exponent of the stick curve from the joypad settings, or refuse it."""
    curve = config.get("stick_curve", 2.0)
    if isinstance(curve, bool) or not isinstance(curve, (int, float)) or not 1 <= curve <= 5:
        raise LinkError("stick_curve must be a number from 1 to 5, not %r" % (curve,))
    return float(curve)


def apply_dead_zone(x, y, dead_zone=0.25, curve=1.0):
    """Radial dead zone, then the speed multiplier: 0 at its edge and 1 at the rim.

    :param curve: exponent of the multiplier. 1 grows evenly; higher values stay
        close to 0 for longer, for fine movements
    """
    magnitude = math.hypot(x, y)
    if magnitude < dead_zone or magnitude == 0.0:
        return 0.0, 0.0
    scale = min(1.0, (magnitude - dead_zone) / (1.0 - dead_zone)) ** curve / magnitude
    return x * scale, y * scale


def joypad_inputs(state, dead_zone=0.25, curve=1.0):
    """Flatten a decoded state to ``{"L3.x": .., "L2": .., "Cross": ..}``."""
    inputs = {}
    for name, (x, y) in state["sticks"].items():
        inputs[name + ".x"], inputs[name + ".y"] = apply_dead_zone(x, y, dead_zone, curve)
    inputs.update(state["triggers"])
    inputs.update({name: float(v) for name, v in state["buttons"].items()})
    return inputs


#: What the joypad asks of the walking cycle, and the numbers that shape it.
WALK_WAYS = ("forward", "sideways", "turn")
WALK_NUMBERS = ("speed", "turn_speed", "step_length", "step_height")


def _walk_problems(walk, known, taken):
    if not isinstance(walk, dict):
        return ["walk must be a JSON object"]
    problems = []
    for way in WALK_WAYS:
        terms = walk.get(way)
        if not isinstance(terms, dict):
            problems.append("walk: %s must name its inputs" % way)
            continue
        for name, factor in terms.items():
            if name in RESERVED_BUTTONS:
                problems.append("walk: %s is reserved for %s" % (name, RESERVED_BUTTONS[name]))
            elif name not in known:
                problems.append("walk: unknown input %r" % name)
            elif name in taken:
                problems.append("walk: %s already moves a control" % name)
            if isinstance(factor, bool) or not isinstance(factor, (int, float)):
                problems.append("walk: the factor of %s must be a number" % name)
    for key in WALK_NUMBERS:
        value = walk.get(key)
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not 0 < value < 1000:
            problems.append("walk: %s must be a number above 0" % key)
    return problems


def validate_layout(layout):
    """Check a joypad layout. Returns a list of problems, empty when usable."""
    problems = []
    known = {s + a for s in STICKS for a in (".x", ".y")} | set(TRIGGERS) | set(BUTTONS)
    axes = layout.get("axes")
    if not isinstance(axes, list) or not axes:
        return ["layout has no axes"]
    for index, axis in enumerate(axes):
        label = "axis %d (%s)" % (index, axis.get("attribute"))
        if not isinstance(axis.get("attribute"), str) or "." not in axis["attribute"]:
            problems.append(label + ": attribute must be 'node.attr'")
        elif not axis["attribute"].split(".")[0].endswith("_ctrl"):
            problems.append(label + ": only controls (_ctrl) may be written, never joints")
        terms = axis.get("terms")
        if not isinstance(terms, dict) or not terms:
            problems.append(label + ": no input terms")
            continue
        for name in terms:
            if name in RESERVED_BUTTONS:
                problems.append(label + ": %s is reserved for %s" % (name, RESERVED_BUTTONS[name]))
            elif name not in known:
                problems.append(label + ": unknown input %r" % name)
        for key in ("rate", "min", "max"):
            if isinstance(axis.get(key), bool) or not isinstance(axis.get(key), (int, float)):
                problems.append(label + ": %s must be a number" % key)
        if not problems and axis["min"] > axis["max"]:
            problems.append(label + ": min is above max")
    if "walk" in layout:
        taken = {name for axis in axes for name in axis.get("terms") or ()}
        problems += _walk_problems(layout["walk"], known, taken)
    reset = layout.get("reset_button")
    if reset in RESERVED_BUTTONS:
        problems.append("reset_button: %s is reserved for %s" % (reset, RESERVED_BUTTONS[reset]))
    elif reset is not None and reset not in BUTTONS:
        problems.append("reset_button: unknown button %r" % (reset,))
    return problems


def integrate(layout, inputs, current, elapsed, speed=1.0):
    """Advance the driven attributes by ``elapsed`` seconds of joypad input.

    Motion is ``rate`` units per second at full deflection, so it depends on
    time and not on how many messages arrived. Values are held inside
    ``[min, max]``: those are the travel limits, since the rig has none.

    :param current: ``{attribute: value}`` read from the rig
    :param speed: multiplies every ``rate``
    :return: ``{attribute: new_value}`` for the attributes that changed
    """
    step = max(0.0, min(float(elapsed), MAX_STEP_SECONDS))
    changed = {}
    reset = layout.get("reset_button")
    for axis in layout["axes"]:
        attribute = axis["attribute"]
        value = current[attribute]
        if reset and inputs.get(reset):
            target = min(max(axis.get("rest", 0.0), axis["min"]), axis["max"])
        else:
            drive = sum(float(k) * inputs.get(name, 0.0) for name, k in axis["terms"].items())
            target = value + drive * axis["rate"] * speed * step
            target = min(max(target, axis["min"]), axis["max"])
        if abs(target - value) > 1e-9:
            changed[attribute] = target
    return changed


def legs_out_of_reach(before, after, tolerance=REACH_TOLERANCE):
    """Name the legs a movement would pull off their targets.

    A leg that was already off target may move closer again: otherwise a rig
    left out of reach by hand could never be brought back with the joypad.

    :param before: ``{leg: distance from foot to target}`` before the movement
    :param after: the same, after it
    """
    return sorted(
        leg
        for leg, error in after.items()
        if error > tolerance and error > before.get(leg, 0.0) + 1e-6
    )


# ---------------------------------------------------------------- robot side
def rig_name(mapping, motor):
    """The rig joint a motor follows, such as ``L_Back_Leg_tibia_FS_jnt``.

    People see the rig's names; motor names are only for the robot. Without a
    usable entry there is no joint to name, so the motor name is returned.
    """
    entry = mapping.get(motor) if isinstance(mapping, dict) else None
    attribute = entry.get("attribute") if isinstance(entry, dict) else None
    return (
        attribute.split(".")[0] if isinstance(attribute, str) and "." in attribute else str(motor)
    )


def validate_mapping(mapping):
    """List what stops a mapping from being used. Empty means complete.

    Each problem is ``(motor, text)`` so the panel can name the joint.
    """
    problems = []
    if not isinstance(mapping, dict):
        return [(None, "mapping is not a JSON object")]
    for motor in MOTORS:
        entry = mapping.get(motor)
        if not isinstance(entry, dict):
            problems.append((motor, "no entry"))
            continue
        if not isinstance(entry.get("attribute"), str) or "." not in entry["attribute"]:
            problems.append((motor, "attribute is missing"))
        elif not entry["attribute"].endswith(tuple("_FS_jnt." + axis for axis in HINGES)):
            # Another chain has another zero: its angles would look valid and be wrong.
            problems.append(
                (motor, "must be read from an _FS_jnt joint, not %s" % entry["attribute"])
            )
        for field in ("sign", "rig_reference", "servo_reference"):
            value = entry.get(field)
            if value is None:
                problems.append((motor, "%s is null (not measured yet)" % field))
            elif (
                isinstance(value, bool)
                or not isinstance(value, (int, float))
                or not math.isfinite(value)
            ):
                problems.append((motor, "%s is not a finite number" % field))
        if entry.get("sign") not in (None, 1, -1, 1.0, -1.0):
            problems.append((motor, "sign must be +1 or -1"))
    for name in mapping:
        if name not in MOTORS and not name.startswith("_"):
            problems.append((name, "not one of the 18 motor names"))
    return problems


#: Hinge axes an FS joint may have, and where the matrix holds (axis, cosine, sine, sine's sign).
HINGES = {"rotateY": (5, 0, 2, -1.0), "rotateZ": (10, 0, 1, 1.0)}


def hinge_angle(matrix, axis):
    """Angle in degrees, -180..180, of a joint that turns about one axis only.

    Taken from the joint's local matrix because the FS joints get their rotate
    channels from a decomposeMatrix: the middle coxae rest at +-90 degrees, where
    those three numbers may jump by 180 for the same pose.

    :param matrix: the 16 numbers of the joint's ``matrix`` attribute
    :raises LinkError: when the joint also turns about another axis
    """
    along, cosine, sine, sign = HINGES[axis]
    row = along // 4 * 4
    length = math.sqrt(sum(v * v for v in matrix[row : row + 3]))
    if not length or matrix[along] / length < 0.99999:  # a tilt of about 0.25 degrees
        raise LinkError("the joint does not turn about %s alone" % axis)
    return math.degrees(math.atan2(sign * matrix[sine], matrix[cosine]))


def rig_to_servo(entry, rig_value):
    """``servo = servo_reference + sign * (rig - rig_reference)``, the short way round.

    An FS coxa rests at 240 degrees, which is also -120: only the difference counts.
    """
    return entry["servo_reference"] + entry["sign"] * math.remainder(
        rig_value - entry["rig_reference"], 360.0
    )


def build_pose(mapping, rig_values):
    """Convert evaluated rig rotations to the 18 servo angles, or refuse.

    Never clamps. A missing value, a non-finite value or an angle outside
    0..180 raises :class:`LinkError` naming the motor, and nothing is returned.

    :param rig_values: ``{rig attribute: degrees}``, from :func:`hinge_angle`
    """
    problems = validate_mapping(mapping)
    if problems:
        motor, text = problems[0]
        raise LinkError(
            "mapping incomplete: %s %s (%d problem(s))"
            % (rig_name(mapping, motor), text, len(problems)),
            joint=motor,
        )
    pose = {}
    for motor in MOTORS:
        entry = mapping[motor]
        rig = rig_values.get(entry["attribute"])
        if isinstance(rig, bool) or not isinstance(rig, (int, float)) or not math.isfinite(rig):
            raise LinkError("rig value of %s is %r" % (entry["attribute"], rig), joint=motor)
        servo = rig_to_servo(entry, float(rig))
        if not MIN_SERVO <= servo <= MAX_SERVO:
            raise LinkError(
                "%s: servo angle %.2f deg is outside %g..%g (joint %.2f deg from its reference)"
                % (
                    rig_name(mapping, motor),
                    servo,
                    MIN_SERVO,
                    MAX_SERVO,
                    math.remainder(rig - entry["rig_reference"], 360.0),
                ),
                joint=motor,
            )
        pose[motor] = servo
    return pose


# ------------------------------------------------------------- destination
LOCAL_HOSTS = ("127.0.0.1", "localhost", "[::1]")
DEFAULT_JOYPAD = "tcp://127.0.0.1:5557"
DEFAULT_ROBOT = "tcp://127.0.0.1:5556"
_ENDPOINT = re.compile(r"tcp://[^\s/]+:([0-9]{1,5})")


def is_local(endpoint):
    """True when a tcp:// endpoint points at this machine."""
    return endpoint.split("://", 1)[-1].rsplit(":", 1)[0].strip().lower() in LOCAL_HOSTS


def mapping_file(endpoint):
    """Name of the mapping that belongs to a destination.

    Invented values for the fake robot on this machine, measured ones for any
    other: offering the first to a real robot could only end in a refusal.
    """
    return "rig_mapping.test.json" if is_local(endpoint) else "rig_mapping.json"


def load_addresses(path):
    """Read the addresses this workstation uses, as ``(joypad, robot)``.

    The file is optional and stays out of git: without it, or for a name it leaves
    out, the address is this machine. Anything wrong in it raises LinkError.
    """
    addresses = {"joypad": DEFAULT_JOYPAD, "robot": DEFAULT_ROBOT}
    if os.path.exists(path):
        name = os.path.basename(path)
        try:
            found = load_json(path)
        except (OSError, ValueError) as error:
            raise LinkError("%s cannot be read: %s" % (name, error)) from error
        if not isinstance(found, dict):
            raise LinkError("%s must hold one JSON object" % name)
        unknown = sorted(set(found) - set(addresses))
        if unknown:
            raise LinkError("%s: unknown name(s): %s" % (name, ", ".join(unknown)))
        for key, value in found.items():
            match = _ENDPOINT.fullmatch(value) if isinstance(value, str) else None
            if not match or not 1 <= int(match.group(1)) <= 65535:
                raise LinkError("%s: %s is %r, not tcp://host:port" % (name, key, value))
        addresses.update(found)
    return addresses["joypad"], addresses["robot"]


def check_destination(mapping, endpoint):
    """Refuse to send a mapping made for local tests to another machine."""
    if mapping.get("_local_only") and not is_local(endpoint):
        raise LinkError(
            "this mapping holds invented test values and may only be used "
            "with 127.0.0.1, not with %s. Choose rig_mapping.json instead" % endpoint
        )


# ------------------------------------------------------------ measurements
class Pacer:
    """Says when a periodic job is due, keeping its mean rate on a coarser timer."""

    def __init__(self, period):
        self.period = period
        self._next = None

    def due(self, now):
        if self._next is not None and now < self._next - 1e-6:
            return False
        if self._next is None or now - self._next >= self.period:
            self._next = now  # first call, or a stall: start afresh, no burst
        self._next += self.period
        return True


class StreamStats:
    """How a stream of messages really went: rate, longest gap, largest step."""

    def __init__(self):
        self.count = 0
        self.first = self.last = None
        self.longest_gap = 0.0
        self.largest_step = 0.0
        self.largest_step_name = None
        self._values = {}

    def add(self, now, values=None):
        if self.last is None:
            self.first = now
        else:
            self.longest_gap = max(self.longest_gap, now - self.last)
        self.last = now
        self.count += 1
        for name, value in (values or {}).items():
            step = abs(value - self._values.get(name, value))
            if step > self.largest_step:
                self.largest_step, self.largest_step_name = step, name
        self._values = dict(values or {})

    @property
    def mean_rate(self):
        span = self.last - self.first if self.count > 1 else 0.0
        return (self.count - 1) / span if span > 0 else 0.0


def load_json(path):
    # utf-8-sig: Windows editors may put a byte order mark in front.
    with open(path, "r", encoding="utf-8-sig") as handle:
        return json.load(handle)

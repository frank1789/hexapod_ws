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
from collections import namedtuple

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
#: Brings the walk back to its rest pose on the Raspberry Pi, and recentres the body there and
#: here. It is the only button that does.
REST_BUTTON = "Triangle"

#: Handled by the Raspberry Pi itself. Never bound to anything here: Start would
#: energise the robot at the same time as it moved the rig, and the rest walks it.
RESERVED = {
    "Playstation": "STOP",
    "Start": "arming the robot",
    "L3": "changing the gait",
    "L3.x": "walking",
    "L3.y": "walking",
    "Circle": "walking",
    "Square": "walking",
    REST_BUTTON: "the rest pose",
}

#: How the joypad is held, by its motion sensor, in radians. The signs are those of the body in
#: GaitState.msg: a positive roll has the left side up, a positive pitch the far side down.
#: ``sent`` is False with a bridge from before the tilt. Where it is not ``known``, the two
#: angles say nothing.
Tilt = namedtuple("Tilt", "sent known roll pitch", defaults=(False, False, 0.0, 0.0))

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
#: Measured on the robot, invented for the simulator, and worked out for a robot without servos.
MEASURED_FILE = "rig_mapping.json"
TEST_FILE = "rig_mapping.test.json"
WORKED_OUT_FILE = "rig_mapping.worked_out.json"
#: Where the coxa of each leg is on the body, as ``(x, z)`` in cm: ahead is +X, the left is -Z.
#: From the export of the rig of 29 December 2026. The positions are the names of the walk.
#: They say nothing about the motors.
LEG_PLACES = {
    "L_front": (8.76, -5.06),
    "L_mid": (0.0, -6.99),
    "L_back": (-8.76, -5.06),
    "R_front": (8.76, 5.06),
    "R_mid": (0.0, 6.98),
    "R_back": (-8.76, 5.06),
}
#: What the rig calls the leg at each place: by where it stands. Assumed without a scene.
LEG_NAMES = {
    position: "%s_%s_Leg" % (position[0], position[2:].capitalize()) for position in LEG_PLACES
}
#: The same in the scene from before 29 December 2026.
OLD_LEG_NAMES = {
    "L_front": "R_Back_Leg",
    "L_mid": "R_Mid_Leg",
    "L_back": "R_Front_Leg",
    "R_front": "L_Front_Leg",
    "R_mid": "L_Mid_Leg",
    "R_back": "L_Back_Leg",
}
#: How far, in cm, a coxa may be from its place.
SAME_PLACE = 1.0
MAPPING_FIELDS = ("attribute", "sign", "rig_reference", "servo_reference")

#: Longest step the joypad integration accepts. A stalled Maya must not turn
#: into one large jump of the rig when it wakes up.
MAX_STEP_SECONDS = 0.1


class LinkError(ValueError):
    """A refusal that names the joint (or input) responsible."""

    def __init__(self, message, joint=None):
        super().__init__(message)
        self.joint = joint


class OutOfRange(LinkError):
    """Joints of the rig further than their servos go: a pose to hold back, not a fault."""

    def __init__(self, message, joints):
        super().__init__(message, joint=joints[0][0])
        #: ``[(motor, rig name, degrees past the end of the servo's range)]``
        self.joints = joints


def number(value, what):
    """``value`` as a finite float, or a refusal that says what it was."""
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
        "buttons": {name: 0|1}, "tilt": Tilt}``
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
        x, y = number(pair[0], name + ".x"), number(pair[1], name + ".y")
        if abs(x) > 1.0 or abs(y) > 1.0:
            raise LinkError("stick %s is outside -1..1" % name)
        sticks[name] = (x, y * float(y_sign))
    triggers = {}
    for name in TRIGGERS:
        value = number(triggers_in.get(name), "trigger " + name)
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
    return {
        "seq": seq,
        "sticks": sticks,
        "triggers": triggers,
        "buttons": buttons,
        "tilt": _decode_tilt(message),
    }


def _decode_tilt(message):
    """The tilt of a joypad message. A bridge from before it sends none, which is no fault."""
    if "tilt" not in message:
        return Tilt()
    tilt = message["tilt"]
    if not isinstance(tilt, dict) or not isinstance(tilt.get("known"), bool):
        raise LinkError("tilt must be a JSON object that says whether it is known")
    if not tilt["known"]:
        return Tilt(sent=True)
    return Tilt(
        True, True, number(tilt.get("roll"), "tilt roll"), number(tilt.get("pitch"), "tilt pitch")
    )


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
            if name in RESERVED:
                problems.append(label + ": %s is reserved for %s" % (name, RESERVED[name]))
            elif name not in known:
                problems.append(label + ": unknown input %r" % name)
        for key in ("rate", "min", "max"):
            if isinstance(axis.get(key), bool) or not isinstance(axis.get(key), (int, float)):
                problems.append(label + ": %s must be a number" % key)
        if not problems and axis["min"] > axis["max"]:
            problems.append(label + ": min is above max")
        if "tilt" in axis:
            problems += [label + ": " + problem for problem in _tilt_problems(axis["tilt"])]
    if "reset_button" in layout:
        problems.append(
            "reset_button: only Triangle recentres the body now, and Select follows the tilt of "
            "the joypad. Take the link_config.json that comes with this panel"
        )
    button = layout.get("tilt_button")
    if button in RESERVED:
        problems.append("tilt_button: %s is reserved for %s" % (button, RESERVED[button]))
    elif button is not None and button not in BUTTONS:
        problems.append("tilt_button: unknown button %r" % (button,))
    elif button is not None and not any("tilt" in axis for axis in axes):
        problems.append("tilt_button: no axis says what the tilt does to it")
    return problems


def _tilt_problems(terms):
    if not isinstance(terms, dict) or not terms:
        return ["tilt must name roll or pitch"]
    problems = []
    for name, factor in terms.items():
        if name not in ("roll", "pitch"):
            problems.append("unknown tilt %r" % (name,))
        try:
            number(factor, "tilt " + str(name))
        except LinkError as error:
            problems.append(str(error))
    return problems


def _drive(axis, inputs):
    """How much of its full speed the joypad asks of an axis."""
    return sum(float(k) * inputs.get(name, 0.0) for name, k in axis["terms"].items())


def _step(elapsed):
    return max(0.0, min(float(elapsed), MAX_STEP_SECONDS))


def _within(axis, value):
    return min(max(value, axis["min"]), axis["max"])


def integrate(layout, inputs, current, elapsed, speed=1.0, leaning=False):
    """Advance the driven attributes by ``elapsed`` seconds of joypad input.

    Motion is ``rate`` units per second at full deflection, so it depends on
    time and not on how many messages arrived. Values are held inside
    ``[min, max]``: those are the travel limits, since the rig has none.

    :param current: ``{attribute: value}`` read from the rig
    :param speed: multiplies every ``rate``
    :param leaning: leave the axes of the tilt to :meth:`TiltMode.leans`. Triangle still takes them
    :return: ``{attribute: new_value}`` for the attributes that changed
    """
    step = _step(elapsed)
    changed = {}
    recentre = inputs.get(REST_BUTTON)
    for axis in layout["axes"]:
        attribute = axis["attribute"]
        value = current[attribute]
        if recentre:
            target = _within(axis, axis.get("rest", 0.0))
        elif leaning and "tilt" in axis:
            continue
        else:
            target = _within(axis, value + _drive(axis, inputs) * axis["rate"] * speed * step)
        if abs(target - value) > 1e-9:
            changed[attribute] = target
    return changed


class TiltMode:
    """Whether the body of the rig follows the tilt of the joypad, and how it gets there.

    The rules are those of the robot, ``TiltMode`` and ``BodyMoves`` of ``hexapod_gait``. A press
    of Select switches it on, and off again. Triangle, Playstation, a motion sensor that says
    nothing and a joypad that falls silent end it, and only a new press brings it back. The body
    goes to the tilt at the speed of R3 and within its limits, never at once, and when the mode
    ends it goes back the same way to where it was, unless R3 takes over or Triangle recentres it.

    With a silent joypad nobody asks for that way back any more. So it is given up once a leg has
    held it for :attr:`PATIENCE`, and the body stays where it is: it must not move by itself when
    the leg is free, however much later. That limit is the panel's, the robot has none.

    One rule is the robot's alone: there it is on only while the armed robot follows the walk.
    Here the box of the panel decides, and :meth:`reset` is for when it is unticked.
    """

    #: Maya keeps an angle in radians, so a value read back is not the one written, by far less.
    ARRIVED = 1e-6
    #: Seconds without getting any closer, added up over one silence of the joypad. Enough for
    #: the feet of a walk to come down.
    PATIENCE = 1.0

    def __init__(self):
        self.reset()

    def reset(self):
        """Nothing moves the rig any more: it stays as it is, with no way back to go."""
        self._tilt, self._before, self._news = None, None, ""
        self._down = None  # the button, None while nobody knows
        self._heard()

    def _heard(self):
        """Somebody holds the joypad: the way back may wait for a leg."""
        self._stuck = None  # seconds held up since the joypad is silent, None while it is not
        self._left = math.inf  # how far the way back was at the last look
        self._stays = False

    @property
    def on(self):
        return self._tilt is not None

    @property
    def leaning(self):
        """Whether the body follows a tilt or is on its way back from one."""
        return self.on or self._before is not None

    @property
    def way_back(self):
        """Of a body that no longer follows: "going", "held" by a leg, "given up", or ""."""
        if self._stays:
            return "given up"
        if self.on or self._before is None:
            return ""
        return "held" if self._stuck else "going"

    def update(self, layout, state):
        """Take the newest state of the joypad. The same one again changes nothing."""
        self._heard()
        button = layout.get("tilt_button")
        if button is None:
            return
        buttons, tilt = state["buttons"], state["tilt"]
        down = bool(buttons[button])
        pressed, self._down = down and self._down is False, down
        if buttons[REST_BUTTON] or buttons["Playstation"]:
            self._end("")
        elif not tilt.known:
            self._end(": its motion sensor is silent")
            if pressed:
                self._news = "%s does nothing: %s" % (
                    button,
                    (
                        "the motion sensor of the joypad says nothing"
                        if tilt.sent
                        else "the robot does not send the tilt of the joypad. Is its software up "
                        "to date?"
                    ),
                )
        elif pressed and self.on:
            self._end(": " + button)
        elif pressed or self.on:
            if not self.on:
                self._news = "The body follows the tilt of the joypad"
            self._tilt = tilt

    def forget(self):
        """The joypad is silent: a button held when it is back was not pressed."""
        self._down = None
        self._stuck = self._stuck or 0.0
        self._end(": the joypad is silent")

    def take_news(self):
        """What happened to the mode last, for a person; told once, then empty."""
        news, self._news = self._news, ""
        return news

    def _end(self, why):
        if self.on:
            self._tilt = None
            self._news = "The body no longer follows the tilt of the joypad" + why

    def begin(self, layout, inputs, current):
        """Before the body moves: keep where it was, or give the way back up.

        :return: whether the tilt has the axes of R3 now
        """
        axes = [axis for axis in layout["axes"] if "tilt" in axis]
        if inputs.get(REST_BUTTON):
            self._before = None
        elif self.on and self._before is None:
            self._before = {a["attribute"]: _within(a, current[a["attribute"]]) for a in axes}
        elif not self.on and any(_drive(axis, inputs) for axis in axes):
            self._before = None
        return self._before is not None

    def leans(self, layout, current, elapsed, speed=1.0):
        """The next step towards the tilt, or back: what to try, in order, until the legs reach.

        Both ways together, then each alone, so that a leg that holds one leaves the other.
        """
        both = {}
        for axis in layout["axes"]:
            if "tilt" not in axis:
                continue
            attribute = axis["attribute"]
            goal, value = self._before[attribute], current[attribute]
            if self.on:
                goal = sum(
                    factor * math.degrees(getattr(self._tilt, name))
                    for name, factor in axis["tilt"].items()
                )
            away = _within(axis, goal) - value
            most = axis["rate"] * speed * _step(elapsed)
            if abs(away) > 1e-9:
                both[attribute] = value + min(max(away, -most), most)
        alone = [{attribute: value} for attribute, value in both.items()]
        return ([both] if both else []) + (alone if len(alone) > 1 else [])

    def arrived(self, current, elapsed):
        """After the body moved: the way back ends where it began, or is given up."""
        if self.on or self._before is None:
            return
        left = sum(abs(current[a] - value) for a, value in self._before.items())
        if left <= self.ARRIVED:
            self._before = None
        elif self._stuck is not None:
            if left > self._left - self.ARRIVED:
                self._stuck += elapsed
            self._left = left
            if self._stuck >= self.PATIENCE:
                self._before, self._stays = None, True
                self._news = (
                    "The body stays tilted: a leg held its way back, and the joypad is silent"
                )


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
    Angles outside 0..180 alone raise :class:`OutOfRange`, which names all of them.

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
    pose, outside, said = {}, [], []
    for motor in MOTORS:
        entry = mapping[motor]
        rig = rig_values.get(entry["attribute"])
        if isinstance(rig, bool) or not isinstance(rig, (int, float)) or not math.isfinite(rig):
            raise LinkError("rig value of %s is %r" % (entry["attribute"], rig), joint=motor)
        servo = rig_to_servo(entry, float(rig))
        if not MIN_SERVO <= servo <= MAX_SERVO:
            name = rig_name(mapping, motor)
            outside.append((motor, name, max(MIN_SERVO - servo, servo - MAX_SERVO)))
            said.append(
                "%s: servo angle %.2f deg is outside %g..%g (joint %.2f deg from its reference)"
                % (
                    name,
                    servo,
                    MIN_SERVO,
                    MAX_SERVO,
                    math.remainder(rig - entry["rig_reference"], 360.0),
                )
            )
        pose[motor] = servo
    if outside:  # after the loop: a missing value anywhere is a fault, and counts first
        raise OutOfRange("; ".join(said), outside)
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
    return TEST_FILE if is_local(endpoint) else MEASURED_FILE


def is_worked_out(mapping):
    """Whether nobody measured it, and it is for a robot without servos alone."""
    return isinstance(mapping, dict) and bool(mapping.get("_worked_out"))


def load_mapping(path):
    """Read the chosen file, or the one that takes its place: ``(mapping, not measured yet)``.

    The worked-out mapping stands in for a ``rig_mapping.json`` that is not complete, and a
    complete one beside it always wins over the worked-out. Only whole files, never a mixture.
    The names are those of the joints that ``rig_mapping.json`` lacks, for the message.
    """
    chosen = load_json(path)
    folder = os.path.dirname(path)
    if is_worked_out(chosen):
        measured = os.path.join(folder, MEASURED_FILE)
        if os.path.exists(measured):
            found = load_json(measured)
            if not is_worked_out(found) and not validate_mapping(found):
                return found, []
        return chosen, []
    problems = validate_mapping(chosen)
    missing = sorted({rig_name(chosen, motor) for motor, _ in problems})
    worked_out = os.path.join(folder, WORKED_OUT_FILE)
    if missing and os.path.basename(path) == MEASURED_FILE and os.path.exists(worked_out):
        return load_json(worked_out), missing
    return chosen, missing


def legs_by_place(places):
    """Which leg of the scene stands where: ``{"L_front": "L_Front_Leg", ..}``. The one rule for
    the walk and for the mappings.

    The place decides, never the name alone. But the six places are the same after half a turn
    and in a mirror, so they cannot tell a rig that is turned under its body: the names have
    to be those of one of the two scenes known, all six.

    :param places: ``{leg: (x, z)}`` of the coxae, in cm, seen from the body
    """
    found = {}
    for position, place in LEG_PLACES.items():
        there = [leg for leg, seen in places.items() if math.dist(seen, place) <= SAME_PLACE]
        if len(there) != 1:
            raise LinkError(
                "the rig of this scene has %s where the %s one belongs, at x %.1f and z %.1f cm on "
                "the body. Found: %s. Open the scene of the robot, with nothing turned or moved "
                "between Body_01_FS_jnt and the legs"
                % (
                    "no leg" if not there else "%d legs" % len(there),
                    _position_name(position),
                    place[0],
                    place[1],
                    ", ".join(
                        "%s at (%.1f, %.1f)" % (leg, *seen) for leg, seen in sorted(places.items())
                    ),
                )
            )
        found[position] = there[0]
    if found not in (LEG_NAMES, OLD_LEG_NAMES):
        raise LinkError(
            "the legs of this scene are turned, mirrored or misnamed. Found: %s. Name each leg by "
            "where it stands with +X ahead, L_Front_Leg at the front left, or open the scene "
            "that has it so"
            % ", ".join(
                "%s at the %s" % (leg, _position_name(position)) for position, leg in found.items()
            )
        )
    return found


def _position_name(position):
    side, along = position.split("_")
    return "%s %s" % (
        {"front": "front", "mid": "middle", "back": "back"}[along],
        {"L": "left", "R": "right"}[side],
    )


def _place_of(mapping, motor):
    """Where the mapping says that the coxa of a motor stands, or a refusal."""
    entry = mapping.get(motor)
    place = entry.get("place") if isinstance(entry, dict) else None
    if not isinstance(place, list) or len(place) != 2:
        raise LinkError(
            "the mapping does not say where the leg of %s stands: it is from before the rig "
            "was built anew, and its names may mean other legs. Take the mapping files that "
            "come with this panel" % motor,
            joint=motor,
        )
    return [number(value, "place of %s" % motor) for value in place]


def fit_legs(mapping, places):
    """A mapping with the names the legs have in this scene.

    The rig was built anew by 29 December 2026 and calls its legs otherwise than the one before,
    and a leg taken for another would look valid. So each motor gets the leg that stands in its
    place on the body.

    :param places: ``{leg: (x, z)}`` of the coxae, in cm, seen from the body
    """
    legs = legs_by_place(places)
    fitted, taken = dict(mapping), set()
    for motor in MOTORS:
        if "_coxa" not in motor:
            continue
        place = _place_of(mapping, motor)
        there = [leg for p, leg in legs.items() if math.dist(LEG_PLACES[p], place) <= SAME_PLACE]
        if len(there) != 1 or there[0] in taken:
            raise LinkError(
                "the mapping puts %s at (%.1f, %.1f) cm, where there is no leg or that of another "
                "motor" % (motor, *place),
                joint=motor,
            )
        taken.add(there[0])
        for segment in ("coxa", "femur", "tibia"):
            name = motor.replace("coxa", segment)
            axis = mapping[name]["attribute"].split(".")[1]
            attribute = "%s_%s_FS_jnt.%s" % (there[0], segment, axis)
            fitted[name] = dict(mapping[name], attribute=attribute)
    return fitted


def check_legs(mapping, file):
    """Refuse a mapping that is not for the rig as it is now, by itself: no scene, no other file.

    Each motor has to say where its leg stands and to name the leg that stands there.

    :param file: what to call the mapping in the refusal
    """
    if not isinstance(mapping, dict):
        raise LinkError("%s: it is not a JSON object" % file)
    for motor in MOTORS:
        try:
            place = _place_of(mapping, motor[:2] + "coxa" + motor[-1])
        except LinkError as error:
            raise LinkError("%s: %s" % (file, error), joint=motor)
        names = [LEG_NAMES[p] for p, at in LEG_PLACES.items() if math.dist(at, place) <= SAME_PLACE]
        joint = rig_name(mapping, motor)
        if not names or joint != "%s_%s_FS_jnt" % (names[0], motor[2:-1]):
            raise LinkError(
                "%s: it gives %s the joint %s, which is not at the place (%.1f, %.1f) cm it says. "
                "Take the mapping files that come with this panel" % (file, motor, joint, *place),
                joint=motor,
            )


def other_legs(mapping, reference):
    """The first motor that two mappings give to different legs, ``None`` when they agree.

    Both have to pass :func:`check_legs`, so the names tell.
    """
    for motor in MOTORS:
        if rig_name(mapping, motor) != rig_name(reference, motor):
            return motor
    return None


def same_machine(first, second):
    """Whether two tcp:// addresses name one machine, by the same name."""
    hosts = {e.split("://", 1)[-1].rsplit(":", 1)[0].strip().lower() for e in (first, second)}
    return len(hosts) == 1 or (is_local(first) and is_local(second))


def servos_doubt(servos, age, silence, same_robot):
    """Why the robot may have servos, or ``None`` when it says now that it has none.

    :param servos: the word in its last message, ``None`` when that holds none
    :param age: seconds since that message, ``None`` if there was none
    :param same_robot: whether it comes from the machine the poses go to
    """
    if not same_robot:
        return (
            "the joypad address and the robot address name two machines, and only the first says "
            "whether it has servos. Write the same name in both"
        )
    if age is None:
        return "no message of the robot has said yet whether it has servos"
    if age > silence:
        return "the last word of the robot about its servos is %.1f s old" % age
    if servos is None:
        return "this robot does not say whether it has servos. Update its software"
    if servos == "present":
        return "the robot has a servo node"
    if servos != "absent":
        return (
            "the robot is not sure that it has no servo node. It says so some seconds after it "
            "was started with its servos switched off"
        )
    return None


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


def check_destination(mapping, endpoint, doubt="nobody asked the robot about its servos"):
    """Refuse to send a mapping made for local tests to another machine, and one that was
    worked out to any robot that may have servos.

    :param doubt: from :func:`servos_doubt`
    """
    if is_worked_out(mapping):
        if doubt:
            raise LinkError(
                "the mapping is worked out, not measured, and only for a robot without servos: %s. "
                "For one with servos, measure the joints with calibrate_mapping.py" % doubt
            )
        return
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
        self.count = self.held = 0
        self.first = self.last = None
        self.longest_gap = 0.0
        self.largest_step = 0.0
        self.largest_step_name = None
        self._values = {}

    def add(self, now, values=None, held=False):
        """:param held: a repeat of the last message, sent in place of what could not be: it
        is no step of its source"""
        if self.last is None:
            self.first = now
        else:
            self.longest_gap = max(self.longest_gap, now - self.last)
        self.last = now
        self.count += 1
        if held:
            self.held += 1
            return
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

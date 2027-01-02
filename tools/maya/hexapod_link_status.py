# -*- coding: utf-8 -*-
"""What the panel says is happening, in plain words. No Qt, no Maya, no sockets.

Every function returns a :class:`Status`: a tone, a headline saying what is
happening now, and a detail saying why, or what to do next. The tone is only a
hint for the colour; the words always carry the meaning on their own.
"""

from __future__ import annotations

import math
from collections import namedtuple

#: ``out_of_range`` and ``held`` are the robot's alone, for the line at the top: the joints no
#: servo can follow, and whether the last pose in range is being sent meanwhile.
Status = namedtuple("Status", "tone headline detail out_of_range held", defaults=((), False))
#: What a silent joypad leaves of the tilt, by :attr:`hexapod_link_core.TiltMode.way_back`.
WAY_BACK = {
    "going": " The body goes back from the tilt to where it was.",
    "held": " The body has still to go back from the tilt: a leg holds it. That is given up in a "
    "moment.",
    "given up": " The body stays tilted, since a leg held its way back. Triangle recentres it.",
}
OFF, WAITING, ACTIVE, HELD, ERROR = "off", "waiting", "active", "held", "error"


def robot_name(local, worked_out=False):
    """:param worked_out: the poses are for a robot that says it has no servos"""
    if worked_out:
        return "3D robot of the dashboard (no servos)"
    return "simulated robot (this machine)" if local else "PHYSICAL ROBOT"


def cell_tone(joint, out_of_range):
    """The tone of a joint's cell in the table of angles, None for Qt's own colours."""
    return ERROR if joint in (name for name, _ in out_of_range) else None


def joypad_status(connected, enabled, age, blocked=(), stopped=None, silence=0.5, way_back=""):
    """:param age: seconds since the last valid message, ``None`` if there was none
    :param blocked: legs that would go out of reach
    :param stopped: why the link switched itself off, if it did
    :param way_back: of a body that followed the tilt, a key of :data:`WAY_BACK`"""
    if not connected:
        return Status(OFF, "Not connected", "Press Connect to listen for the joypad.")
    if stopped:
        return Status(ERROR, "Stopped by an error", stopped + ". Tick the box to try again.")
    if age is None:
        return Status(
            WAITING,
            "No joypad yet",
            "Connected, but no message has arrived. Is the sender running?",
        )
    if age > silence:
        headline = "Joypad silent for %.0f s" % max(1.0, age)
        if not enabled:
            return Status(
                WAITING, headline, "Is it switched on? The box is off, so it does not move the rig."
            )
        waits = "The rig puts its feet down and waits for the joypad."
        return Status(HELD, headline, waits + WAY_BACK.get(way_back, ""))
    if not enabled:
        return Status(
            WAITING,
            "Joypad received, rig not driven",
            "Tick the box to let the joypad move the rig.",
        )
    if blocked:
        return Status(
            HELD,
            "Rig held: leg out of reach",
            "%s cannot reach further. Let go of L3, hold the joypad level if the body follows its "
            "tilt, or press Triangle, which recentres the body and brings the walk to rest."
            % ", ".join(blocked),
        )
    return Status(
        ACTIVE,
        "The joypad is driving the rig",
        "L3 walks and turns, and pressed in it changes the gait. Square and Circle walk "
        "sideways, the arrows move the body, Select makes it follow the tilt of the joypad and "
        "a second press ends that, and Triangle recentres it and brings the walk to rest.",
    )


def tilt_text(connected, enabled, tilt, on, button="Select", way_back=""):
    """Whether the body of the rig follows the tilt of the joypad, for a line of its own.

    :param enabled: whether the joypad moves the rig
    :param tilt: the :class:`hexapod_link_core.Tilt` of the last message, ``None`` if the joypad
        is silent
    :param on: whether the body follows it
    :param button: what switches it, ``None`` if the settings name no button
    :param way_back: as for :func:`joypad_status`
    """
    what = "Tilt of the joypad: "
    if not connected:
        return what + "not connected"
    if tilt is None:
        return what + "nothing received" + WAY_BACK.get(way_back, "").replace(" The", ". The", 1)
    if not tilt.sent:
        return what + "not there. The robot does not send it. Is its software up to date?"
    if not tilt.known:
        return what + "not known. Its motion sensor says nothing"
    held = "roll %+.1f\u00b0, pitch %+.1f\u00b0" % tuple(
        round(math.degrees(angle), 1) + 0.0 for angle in (tilt.roll, tilt.pitch)  # no "-0.0"
    )
    if on:
        return (
            "The body follows the tilt of the joypad: %s. Press %s again before you put it down"
            % (held, button)
        )
    if not enabled:
        return what + "off (%s). The joypad does not move the rig" % held
    if button is None:
        return what + "off (%s). The joypad settings name no button for it" % held
    return what + "off (%s). %s makes the body follow it" % (held, button)


def walk_text(connected, walk, age, waiting, silence=0.5):
    """What the robot says of its walk, for the line under the choice of the gait.

    :param walk: its last message, ``None`` if there was none
    :param waiting: it walks and the rig does not follow
    """
    if not connected:
        return "Not connected"
    if walk is None:
        return "The robot does not send its walk. Is its software up to date?"
    if age > silence:
        return "The robot stopped sending its walk %.0f s ago" % max(1.0, age)
    if waiting:
        return "The robot is already walking. Let go of L3: the rig follows from its next walk"
    if walk.gait != walk.selected:
        return "Changing from %s to %s" % (walk.gait, walk.selected)
    doing = "The robot walks" if walk.walking else "The robot stands"
    if walk.step is None:
        return doing
    return "%s. Its steps are %.1f cm long and %.1f cm high" % ((doing,) + walk.step)


def robot_status(
    connected,
    sending,
    local,
    rate=0.0,
    stopped=None,
    worked_out=False,
    out_of_range=(),
    held=False,
):
    """:param worked_out: whether it sends with the mapping nobody measured
    :param out_of_range: ``[(joint, degrees past)]`` that no servo can follow
    :param held: the last pose in range is being sent meanwhile; without one, nothing is"""
    if not connected:
        return Status(OFF, "Not connected", "Press Connect to reach the robot.")
    if stopped:
        return Status(
            ERROR,
            "Not sending: there is a problem",
            stopped + ". Correct it, then tick the box again.",
        )
    if not sending:
        return Status(
            WAITING,
            "Not sending",
            "Tick the box to send the rig's pose to the %s." % robot_name(local),
        )
    note = (
        " The mapping is worked out, not measured: sending stops if the robot gets a " "servo node."
        if worked_out
        else ""
    )
    if out_of_range:
        which = ", ".join(
            "%s by %s\u00b0" % (name, "%.2f" % past if past >= 0.01 else "less than 0.01")
            for name, past in out_of_range
        )
        then = (
            "The last pose in range goes on being sent to the %s, which stays there."
            % robot_name(local, worked_out)
            if held
            else "Nothing has been sent since the box was ticked: the robot follows the walk "
            "again after half a second, or stops if there is none."
        )
        return Status(
            HELD,
            "%s: joint out of range" % ("Holding the last pose" if held else "Nothing sent"),
            "Past what the servo can do: %s. %s Bring the rig back and sending resumes by "
            "itself.%s" % (which, then, note),
            tuple(out_of_range),
            held,
        )
    return Status(
        ACTIVE,
        "Sending to the %s" % robot_name(local, worked_out),
        "%.0f poses per second. Nothing confirms that they arrive.%s" % (rate, note),
    )


def overall_status(joypad, robot, local, worked_out=False):
    """One sentence for the top of the panel: who is moving what, right now."""
    name = robot_name(local, worked_out)
    if joypad.tone == OFF and robot.tone == OFF:
        return Status(OFF, "Disconnected", "Nothing is being received or sent.")
    if robot.tone == ACTIVE:
        still = "The rig is still being sent to the %s." % name
    elif robot.tone == HELD:
        # This line stays in view while the rest scrolls: it has to say on its own which joint,
        # and that the link is live, or somebody moves the rig thinking that it is paused.
        joints = robot.out_of_range
        headline = "%s: %s out of range%s" % (
            "Holding the last pose" if robot.held else "Nothing sent",
            joints[0][0],
            " (+%d more)" % (len(joints) - 1) if len(joints) > 1 else "",
        )
        back = "every joint is" if len(joints) > 1 else "the joint is"
        goes = (
            "The last pose still goes to the %s. It follows the rig again as soon as %s back."
            % (name, back)
            if robot.held
            else "Nothing is being sent to the robot. Sending starts by itself as soon as %s back."
            % back
        )
        still = "%s. %s" % (headline, goes)
    else:
        still = "Nothing is being sent to the robot."
    if ERROR in (joypad.tone, robot.tone):
        which = [
            n
            for n, s in (("Joypad \u2192 rig", joypad), ("Rig \u2192 robot", robot))
            if s.tone == ERROR
        ]
        return Status(ERROR, "%s stopped" % " and ".join(which), still)
    if robot.tone == HELD:  # before the joypad's: this one is about the robot
        also = " %s." % joypad.headline if joypad.tone == HELD else ""
        return Status(HELD, headline, goes + also)
    if joypad.tone == HELD:
        return Status(HELD, joypad.headline, "The joypad is not moving the rig. " + still)
    chain = (
        "Joypad \u2192 rig \u2192 robot" if joypad.tone == ACTIVE and robot.tone == ACTIVE else None
    )
    if chain:
        return Status(ACTIVE, chain, "The joypad moves the rig, and the rig moves the %s." % name)
    if robot.tone == ACTIVE:
        return Status(ACTIVE, "Rig \u2192 robot", "Whatever moves the rig moves the %s." % name)
    if joypad.tone == ACTIVE:
        return Status(
            ACTIVE, "Joypad \u2192 rig", "Only the rig moves. Nothing is being sent to the robot."
        )
    return Status(
        WAITING, "Connected, nothing is moving", "Tick a box below to start one direction."
    )

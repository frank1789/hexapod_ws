# -*- coding: utf-8 -*-
"""The link itself: four sockets, one timer, no widgets.

    joypad (Raspberry Pi, PUB, binds 5557)  ->  session (SUB, connects)  ->  rig
    walk (Raspberry Pi, PUB, binds 5558)  ->  session (SUB, connects)  ->  rig
    gait, speed and step  ->  session (PUB, connects)  ->  Raspberry Pi (SUB, binds 5559)
    rig  ->  session (PUB, connects)  ->  bridge (SUB, binds 5556)

Everything runs on Maya's main thread from one QTimer: maya.cmds is only safe
there. Both directions start off, and an error switches a direction off until
somebody switches it on again.
"""

from __future__ import annotations

import time

import zmq
from PySide6 import QtCore

import hexapod_link_core as core
import hexapod_link_gait as gait
import hexapod_link_status as status
from hexapod_pose_sender import PoseSender

TICK_MS = 20  # joypad polling and rig motion
SEND_PERIOD = 0.05  # rig to robot at 20 Hz
SERVOS_FRESH = 0.5  # seconds the word of the robot that it has no servos counts
ASK_PERIOD = 0.1  # between two requests for a gait or a speed, until the robot has it
ASK_SECONDS = 2.0  # after which a gait that was not taken is given up
ORIGIN = (0.0, 0.0, 0.0)


class LinkSession(QtCore.QObject):
    #: (level, text), level being "info" or "error": one line for the event log.
    message = QtCore.Signal(str, str)
    #: Something switched on or off: repaint now rather than at the next refresh.
    changed = QtCore.Signal()

    def __init__(self, rig, parent=None):
        super().__init__(parent)
        self.rig = rig
        self.config, self.mapping, self.pose = {}, {}, {}
        self.joypad_endpoint = self.robot_endpoint = ""
        self.joypad_enabled = self.robot_enabled = False
        self.joypad_error = self.robot_error = None  # why a direction stopped
        self.joypad_state, self.joypad_time, self.blocked = None, None, []
        self.joypad_stats, self.robot_stats = core.StreamStats(), core.StreamStats()
        self._joypad_socket = self._sender = self._walk_socket = self._settings_socket = None
        #: The walk of the robot: its last message, when it came, and who follows it.
        self.walk, self.walk_time, self.follower = None, None, gait.Follower()
        self._asked, self._asked_until, self._ask_pacer = None, 0.0, core.Pacer(ASK_PERIOD)
        #: Length and height in cm, each None unless a person asked for one the robot lacks.
        self._asked_step, self._asked_step_until = (None, None), 0.0
        self._walk_refused, self._followed = False, 0.0
        self._body_blocked, self._walk_blocked = [], []
        #: Whether the body follows the tilt of the joypad.
        self.tilt = core.TiltMode()
        #: ``[(rig name, degrees past)]`` of the joints no servo can follow now. While there is
        #: one, the last pose sent goes out again, so that the robot holds still.
        self.out_of_range = []
        self._sent = None  # that pose, None until one went out since the box was ticked
        #: Milliseconds between two motors to ask the robot for; None leaves it to the robot.
        self.write_interval_ms = None
        #: Multiplies the speed at which the joypad moves the body, and that of the steps.
        self.rig_speed = 1.0
        #: Where the robot started, in the world: the panel counts the way walked from here.
        self.start_place = ORIGIN
        self._pacer = core.Pacer(SEND_PERIOD)
        self._last_tick = time.monotonic()
        self._refusing = self._was_silent = False
        self.timer = QtCore.QTimer(self)
        self.timer.setTimerType(QtCore.Qt.PreciseTimer)
        self.timer.setInterval(TICK_MS)
        self.timer.timeout.connect(self.tick)

    # -------------------------------------------------------------- state
    @property
    def connected(self):
        return self._sender is not None

    @property
    def robot_is_local(self):
        return core.is_local(self.robot_endpoint)

    @property
    def worked_out(self):
        """Whether it sends with the mapping nobody measured."""
        return self.robot_enabled and core.is_worked_out(self.mapping)

    @property
    def silence(self):
        return float(self.config.get("silence_timeout_s", 0.5))

    def joypad_age(self):
        return None if self.joypad_time is None else time.monotonic() - self.joypad_time

    def joypad_status(self):
        return status.joypad_status(
            self.connected,
            self.joypad_enabled,
            self.joypad_age(),
            self.blocked,
            self.joypad_error,
            self.silence,
            self.tilt.way_back,
        )

    def tilt_text(self):
        fresh = self.joypad_state is not None and self.joypad_age() <= self.silence
        return status.tilt_text(
            self.connected,
            self.joypad_enabled,
            self.joypad_state["tilt"] if fresh else None,
            self.tilt.on,
            self.config.get("layout", {}).get("tilt_button"),
            self.tilt.way_back,
        )

    @property
    def holding(self):
        """Whether the last pose in range is being sent in place of the rig's."""
        return bool(self.out_of_range) and self._sent is not None

    def robot_status(self):
        return status.robot_status(
            self.connected,
            self.robot_enabled,
            self.robot_is_local,
            self.robot_stats.mean_rate,
            self.robot_error,
            self.worked_out,
            self.out_of_range,
            self.holding,
        )

    def servos_doubt(self):
        """Why the robot may have servos, None when it says now that it has none."""
        return core.servos_doubt(
            self.walk.servos if self.walk else None,
            self.walk_age(),
            min(self.silence, SERVOS_FRESH),  # a patient configuration does not loosen this one
            core.same_machine(self.joypad_endpoint, self.robot_endpoint),
        )

    def largest_step_joint(self):
        """Rig name of the joint that made the largest step, None if none moved."""
        name = self.robot_stats.largest_step_name
        return core.rig_name(self.mapping, name) if name else None

    # --------------------------------------------------------------- walk
    def walk_age(self):
        return None if self.walk_time is None else time.monotonic() - self.walk_time

    def walk_text(self):
        return status.walk_text(self.connected, self.walk, self.walk_age(), self.follower.waiting)

    @property
    def gait(self):
        """The gait to show: the one just asked for, else the robot's."""
        return self._asked or (self.walk.selected if self.walk else None)

    def ask_gait(self, name):
        """Ask the robot to walk with another gait."""
        if name not in gait.GAITS:
            raise core.LinkError("unknown gait %r" % (name,))
        self._asked, self._asked_until = name, time.monotonic() + ASK_SECONDS

    @property
    def step_range(self):
        """The least and the most of the length and of the height, if the robot says them."""
        return self.walk.step_range if self.walk else None

    @property
    def step(self):
        """The length and the height to show: what was just asked for, else the robot's."""
        if not self.walk or self.walk.step is None:
            return None
        return tuple(
            told if asked is None else asked
            for asked, told in zip(self._asked_step, self.walk.step)
        )

    def ask_step(self, length=None, height=None):
        """Ask the robot for steps of another length or height, in cm. None leaves one as it is."""
        self._asked_step = tuple(
            before if size is None else size
            for before, size in zip(self._asked_step, (length, height))
        )
        self._asked_step_until = time.monotonic() + ASK_SECONDS

    def _step_to_ask(self, now):
        """What to repeat of the step: until the robot has it, and not for ever."""
        self._asked_step = gait.missing_step(self._asked_step, self.walk.step)
        if any(self._asked_step) and now > self._asked_step_until:
            self.message.emit(
                "info",
                "The robot does not walk with the step asked for.",
            )
            self._asked_step = (None, None)
        return self._asked_step

    def _ask(self, now):
        """Repeat what the robot does not have yet: a single message may be lost."""
        if self.walk is None or now - self.walk_time > self.silence:
            self._asked = None if now > self._asked_until else self._asked
            if now > self._asked_step_until:
                self._asked_step = (None, None)
            return
        if self._asked == self.walk.selected:
            self._asked = None
        if self._asked and now > self._asked_until:
            self.message.emit("error", "The robot did not take the gait %s" % self._asked)
            self._asked = None
        same_speed = abs(self.walk.speed - self.rig_speed) < 1e-6
        step = self._step_to_ask(now)
        if (self._asked or not same_speed or any(step)) and self._ask_pacer.due(now):
            self._settings_socket.send_string(
                gait.encode_settings(self._asked, self.rig_speed, step)
            )

    def _receive_walk(self, now):
        """Take the newest message. Returns whether there was one."""
        try:
            walk = gait.decode_gait(self._walk_socket.recv(zmq.NOBLOCK))
        except zmq.Again:
            return False
        except core.LinkError as error:
            if not self._walk_refused:
                self.message.emit("error", "Walk message refused: %s" % error)
            self._walk_refused = True
            return False
        if self.walk is None:
            self.message.emit("info", "The robot sends its walk: %s" % walk.selected)
        elif walk.selected != self.walk.selected:
            self.message.emit("info", "Gait: %s" % walk.selected)
        self.walk, self.walk_time, self._walk_refused = walk, now, False
        return True

    # -------------------------------------------------------------- place
    def place(self):
        """Where the robot is, as ``(x, z, heading)`` seen from where it started."""
        return gait.relative(self.start_place, self.rig.read_place())

    def set_start(self):
        """Count the way walked from here on. The rig does not move."""
        try:
            self.start_place = self.rig.read_place()
        except core.LinkError as error:
            self.message.emit("error", "Start not set: %s" % error)
            return
        self.message.emit(
            "info", "Start set at X %.1f cm, Z %.1f cm, heading %.1f\u00b0" % self.start_place
        )
        self.changed.emit()

    # --------------------------------------------------------- connection
    def connect_links(self, joypad, robot, config_path):
        """Open both sockets. Returns False, having said why, when it cannot."""
        self.disconnect_links()
        try:
            for endpoint in (joypad, robot):
                if not endpoint.startswith("tcp://"):
                    raise core.LinkError("%r is not a tcp:// address" % endpoint)
            config = core.load_json(config_path)
            problems = core.validate_layout(config.get("layout", {}))
            if problems:
                raise core.LinkError("joypad settings: " + "; ".join(problems))
            core.stick_curve(config)  # refused now, not on the first message
            # CONFLATE and the empty subscription must be set before connecting.
            walk, settings = gait.endpoints(joypad)
            self._joypad_socket = self._listen(joypad)
            self._walk_socket = self._listen(walk)
            self._settings_socket = zmq.Context.instance().socket(zmq.PUB)
            self._settings_socket.setsockopt(zmq.CONFLATE, 1)
            self._settings_socket.setsockopt(zmq.LINGER, 0)
            self._settings_socket.connect(settings)
            self._sender = PoseSender(endpoint=robot)  # endpoint always explicit
        except Exception as error:  # noqa: BLE001 - shown in the panel
            self._close_sockets()
            self.message.emit("error", "Connection failed: %s" % error)
            self.changed.emit()
            return False
        self.config, self.joypad_endpoint, self.robot_endpoint = config, joypad, robot
        self.joypad_state = self.joypad_time = None
        self.joypad_stats = core.StreamStats()
        self._last_tick, self._refusing, self._was_silent = time.monotonic(), False, False
        self.timer.start()
        self.message.emit(
            "info",
            "Connected. Joypad from %s, poses to %s: %s"
            % (joypad, robot, status.robot_name(self.robot_is_local)),
        )
        self.changed.emit()
        return True

    @staticmethod
    def _listen(endpoint):
        socket = zmq.Context.instance().socket(zmq.SUB)
        socket.setsockopt(zmq.CONFLATE, 1)
        socket.setsockopt(zmq.LINGER, 0)
        socket.setsockopt(zmq.SUBSCRIBE, b"")
        socket.connect(endpoint)
        return socket

    def disconnect_links(self):
        """Close everything. Both directions go off: nothing resumes by itself."""
        was_connected = self.connected
        self.timer.stop()
        self.set_joypad(False)
        self.set_robot(False)
        self._close_sockets()
        self.joypad_error = self.robot_error = None
        self.joypad_state = self.joypad_time = None
        if was_connected:
            self.message.emit("info", "Disconnected")
        self.changed.emit()

    def _close_sockets(self):
        for socket in (self._joypad_socket, self._walk_socket, self._settings_socket):
            if socket is not None:
                socket.close(0)
        if self._sender is not None:
            self._sender.close()
        self._joypad_socket = self._sender = self._walk_socket = self._settings_socket = None
        self.walk = self.walk_time = self._asked = None
        self.follower.forget()

    # --------------------------------------------------------- directions
    def set_joypad(self, on, error=None):
        """Let the joypad move the rig, or stop it, optionally because of an error."""
        on = bool(on and self.connected)
        if on and not self.joypad_enabled:
            try:  # before anything moves: a rig whose legs cannot be told moves not at all
                core.legs_by_place(self.rig.read_leg_places())
            except Exception as problem:  # noqa: BLE001 - shown in the panel
                on, error = False, str(problem)
        if on != self.joypad_enabled or error:
            self.message.emit(
                "error" if error else "info",
                "Joypad \u2192 rig %s%s" % ("on" if on else "off", ": " + error if error else ""),
            )
        self.joypad_enabled, self.joypad_error, self.blocked = on, error, []
        self.follower.forget()
        self.tilt.reset()  # off, and the rig stays as it leans: the joypad no longer moves it
        self._body_blocked, self._walk_blocked = [], []
        self.changed.emit()

    def set_robot(self, on, mapping_path=None, error=None):
        """Send the rig's pose, or stop. Refuses, naming the joint, if it cannot."""
        was_on = self.robot_enabled
        outside = None
        if on and self.connected and not was_on:
            try:
                self.mapping, missing = core.load_mapping(mapping_path)
                worked_out = core.is_worked_out(self.mapping)
                doubt = self.servos_doubt()
                if missing and (doubt or not worked_out):
                    raise core.LinkError(
                        "the mapping is not measured yet for %d joint(s). Measure them on the "
                        "robot with calibrate_mapping.py. %sMissing: %s"
                        % (
                            len(missing),
                            (
                                "The worked-out one is only for a robot without servos: %s. "
                                % doubt
                                if worked_out
                                else ""
                            ),
                            ", ".join(missing),
                        )
                    )
                core.check_destination(self.mapping, self.robot_endpoint, doubt)
                if worked_out:
                    if core.validate_mapping(self.mapping):
                        raise core.LinkError("the worked-out mapping is not complete")
                self.mapping = core.fit_legs(self.mapping, self.rig.read_leg_places())
                try:
                    self.pose = self.rig.read_pose(self.mapping)  # fails now, not on the first tick
                except core.OutOfRange as problem:  # no fault: on, and nothing sent until it is in
                    outside, self.pose = problem, {}
            except Exception as problem:  # noqa: BLE001
                on, error = False, str(problem)
            else:
                self.robot_stats, self._pacer = core.StreamStats(), core.Pacer(SEND_PERIOD)
        self.robot_enabled, self.robot_error = bool(on and self.connected), error
        if not self.robot_enabled:
            self.out_of_range, self._sent = [], None
        if self.robot_enabled and not was_on:
            self.message.emit(
                "info",
                "Rig \u2192 robot on: %s the %s%s"
                % (
                    "nothing yet for" if outside else "sending to",
                    status.robot_name(self.robot_is_local, self.worked_out),
                    (
                        ", with the worked-out mapping. Nothing of it is measured"
                        if self.worked_out
                        else ""
                    ),
                ),
            )
            if outside:
                self._note_range(outside.joints, str(outside))
        elif was_on and not self.robot_enabled:
            self.message.emit(
                "error" if error else "info",
                "Rig \u2192 robot off%s" % (": " + error if error else ""),
            )
            s = self.robot_stats
            self.message.emit(
                "info",
                "Sent %d poses at %.1f per second, %d of them held. "
                "Longest gap %.0f ms, largest step %.1f\u00b0 (%s)"
                % (
                    s.count,
                    s.mean_rate,
                    s.held,
                    s.longest_gap * 1000,
                    s.largest_step,
                    self.largest_step_joint() or "none",
                ),
            )
        elif error:
            self.message.emit("error", "Rig \u2192 robot refused: %s" % error)
        self.changed.emit()

    def _note_range(self, joints, why=""):
        """Keep which joints are out, and say when that begins and ends, once each."""
        was_out = bool(self.out_of_range)
        self.out_of_range = [(name, past) for _, name, past in joints]
        if joints and not was_out:
            then = (
                "The last pose in range is sent again until it is back"
                if self._sent is not None
                else "Nothing is sent until it is back"
            )
            self.message.emit("error", "Rig out of range: %s. %s" % (why, then))
        elif was_out and not joints:
            self.message.emit("info", "Rig back in range: sending its pose again")

    def scene_changed(self):
        """Another scene may hold another rig: never carry on by itself."""
        self.follower.forget()
        self.start_place = ORIGIN
        reason = "another scene was opened"
        if self.robot_enabled:
            self.set_robot(False, error=reason)
        if self.joypad_enabled:
            self.set_joypad(False, error=reason)

    # --------------------------------------------------------------- tick
    def tick(self):
        now = time.monotonic()
        elapsed, self._last_tick = now - self._last_tick, now
        self._receive(now)
        fresh = self.joypad_state is not None and now - self.joypad_time <= self.silence
        walked = self._receive_walk(now)
        self._ask(now)
        if self.joypad_enabled:
            try:
                self._move_body(fresh, elapsed)
                if walked:
                    blocked = self.rig.follow(self.follower, self.walk, now - self._followed)
                    self._followed = now
                    if blocked:
                        self._walk_blocked = blocked
                    elif not self.follower.waiting:
                        self._walk_blocked = []
                self.blocked = sorted(set(self._body_blocked + self._walk_blocked))
            except Exception as error:  # noqa: BLE001
                self.set_joypad(False, error=str(error))
        if self.worked_out:  # at every tick, not only when a pose is due
            doubt = self.servos_doubt()
            if doubt:
                self.set_robot(
                    False,
                    error="%s. The worked-out mapping is only for a robot without servos: measure "
                    "the joints with calibrate_mapping.py for one that has them" % doubt,
                )
        if self.robot_enabled and self._pacer.due(now):
            try:
                try:
                    pose = self.rig.read_pose(self.mapping)
                except core.OutOfRange as problem:  # this alone holds; the rest switches off
                    self._note_range(problem.joints, str(problem))
                    pose = self._sent
                else:
                    self._note_range([])
                if pose is not None:
                    self.pose = pose
                    # All 18, validated again by PoseSender.
                    # The robot checks the flag too.
                    flag = {"worked_out": True} if self.worked_out else {}
                    self._sender.send(pose, write_interval_ms=self.write_interval_ms, **flag)
                    self._sent = pose
                    self.robot_stats.add(now, pose, held=bool(self.out_of_range))
            except Exception as error:  # noqa: BLE001 - refuse, do not clamp
                self.set_robot(False, error=str(error))

    def _move_body(self, fresh, elapsed):
        """What the joypad asks of the body. One that is silent asks for nothing, and all that
        then moves is a body that followed its tilt, back to where it was, as on the robot, but
        not for ever: see :class:`core.TiltMode`."""
        layout, inputs = self.config["layout"], {}
        if fresh:
            inputs = core.joypad_inputs(
                self.joypad_state,
                float(self.config.get("dead_zone", 0.25)),
                core.stick_curve(self.config),
            )
            self.tilt.update(layout, self.joypad_state)
        else:
            self.tilt.forget()
        news = self.tilt.take_news()
        if news:
            self.message.emit("info", news)
        if fresh or self.tilt.leaning:
            self._body_blocked = self.rig.move(layout, inputs, elapsed, self.rig_speed, self.tilt)

    def _receive(self, now):
        try:
            while True:  # non-blocking; CONFLATE keeps only the newest message
                payload = self._joypad_socket.recv(zmq.NOBLOCK)
                self.joypad_state = core.decode_joypad(payload, self.config.get("y_sign", 1))
                self.joypad_time = now
                self.joypad_stats.add(now)
                if self.joypad_stats.count == 1 or self._was_silent:
                    self.message.emit("info", "Joypad messages are arriving")
                self._refusing = self._was_silent = False
        except zmq.Again:
            pass
        except core.LinkError as error:
            self.joypad_state = self.joypad_time = None  # a bad message never moves the rig
            if not self._refusing:  # say it once, not a hundred times a second
                self.message.emit("error", "Joypad message refused: %s" % error)
            self._refusing = True
        if (
            self.joypad_time is not None
            and not self._was_silent
            and now - self.joypad_time > self.silence
        ):
            self._was_silent, self.blocked = True, []
            self.message.emit("info", "Joypad silent: no messages are arriving")

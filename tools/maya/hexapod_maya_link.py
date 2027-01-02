# -*- coding: utf-8 -*-
"""Maya panel (PySide6) for the hexapod link. In the Script Editor (Python):

    import os, sys
    sys.path.insert(0, os.path.join(os.environ["USERPROFILE"], "hexapod_maya_link"))
    import hexapod_maya_link; hexapod_maya_link.show()

This module only shows things and passes clicks on. What it says is decided in
hexapod_link_status, what it does in hexapod_link_session, and the scene is
touched in hexapod_rig. Every event is also written to hexapod_link.log.
"""

from __future__ import annotations

import logging
import logging.handlers
import os
import time

from PySide6 import QtCore, QtGui, QtWidgets  # Maya 2025 and 2026 ship PySide6 only

import hexapod_link_core as core
import hexapod_link_gait as gait
import hexapod_link_status as status
from hexapod_rig import HINGE_AXES, LEGS, Rig

try:
    import zmq  # noqa: F401 - checked before the session, whose import exits without it
    from hexapod_link_session import LinkSession

    ZMQ_ERROR = None
except ImportError as error:
    LinkSession = None
    ZMQ_ERROR = "pyzmq is not installed in Maya's Python (%s)" % error

HERE = os.path.dirname(os.path.abspath(__file__))
LOG_FILE = os.path.join(HERE, "hexapod_link.log")
OBJECT_NAME = "hexapodMayaLinkPanel"
REFRESH_MS = 100

#: Background and text per tone, readable on Maya's dark interface.
COLOURS = {
    status.OFF: ("#3a3a3a", "#d0d0d0"),
    status.WAITING: ("#2f4858", "#e6f1f8"),
    status.ACTIVE: ("#1f5c3a", "#e8fff1"),
    status.HELD: ("#6b4e12", "#fff4d6"),
    status.ERROR: ("#7a2626", "#ffecec"),
}
SEGMENTS = tuple(HINGE_AXES)
GAIT_LABELS = {
    "tripod": "Tripod: 3 legs step, fastest",
    "ripple": "Ripple: 2 legs step, steadier",
    "wave": "Wave: 1 leg steps, slowest",
}

_panel = None


def _maya_main_window():
    try:
        import maya.OpenMayaUI as omui
        from shiboken6 import wrapInstance

        pointer = omui.MQtUtil.mainWindow()
        return wrapInstance(int(pointer), QtWidgets.QWidget) if pointer else None
    except Exception:  # standalone: no main window
        return None


class StatusBox(QtWidgets.QLabel):
    """A coloured box holding a headline and a detail."""

    def __init__(self, size=13):
        super().__init__()
        self.setWordWrap(True)
        self.setTextFormat(QtCore.Qt.PlainText)
        self.setTextInteractionFlags(QtCore.Qt.TextSelectableByMouse)
        self._size, self._shown = size, None

    def show_status(self, value):
        if value == self._shown:
            return
        background, colour = COLOURS[value.tone]
        self.setStyleSheet(
            "background: %s; color: %s; border-radius: 4px; padding: 8px; font-size: %dpx;"
            % (background, colour, self._size)
        )
        self.setText("%s\n%s" % (value.headline, value.detail))
        self._shown = value


class HexapodLinkPanel(QtWidgets.QWidget):
    def __init__(self, parent=None, mapping_path=None, config_path=None, addresses_path=None):
        super().__init__(parent)
        self.setObjectName(OBJECT_NAME)
        self.setWindowTitle("Hexapod link")
        self.setWindowFlags(QtCore.Qt.Window)
        self.setAttribute(QtCore.Qt.WA_DeleteOnClose, True)
        self._callbacks, self._closed = [], False
        self._build(
            mapping_path or self._default_mapping(core.DEFAULT_ROBOT),
            config_path or os.path.join(HERE, "link_config.json"),
        )

        self._logger = logging.getLogger("hexapod_link")
        self._logger.setLevel(logging.INFO)
        self._logger.propagate = False
        self._handler = logging.handlers.RotatingFileHandler(
            LOG_FILE, maxBytes=500000, backupCount=1, encoding="utf-8"
        )
        self._handler.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(message)s"))
        self._logger.addHandler(self._handler)
        self._load_addresses(addresses_path or os.path.join(HERE, "link_local.json"))

        self.refresh_timer = QtCore.QTimer(self)
        self.refresh_timer.setInterval(REFRESH_MS)
        self.refresh_timer.timeout.connect(self.refresh)
        self.session = None
        if ZMQ_ERROR:
            self.connect_button.setEnabled(False)
            self.start_button.setEnabled(False)
            self.add_event("error", ZMQ_ERROR)
            self.overall_box.show_status(
                status.Status(status.ERROR, "The link cannot start", ZMQ_ERROR)
            )
            return
        self.session = LinkSession(Rig(), self)
        self.session.message.connect(self.add_event)
        self.session.changed.connect(self.refresh)
        self.connect_button.clicked.connect(self._on_connect)
        self.joypad_check.clicked.connect(lambda on: self.session.set_joypad(on))
        self.robot_check.clicked.connect(
            lambda on: self.session.set_robot(on, self.mapping_edit.text().strip())
        )
        self.interval_spin.valueChanged.connect(self._on_interval)
        self.speed_spin.valueChanged.connect(self._on_speed)
        self.gait_combo.activated.connect(
            lambda _: self.session.ask_gait(self.gait_combo.currentData())
        )
        self.length_spin.valueChanged.connect(lambda size: self.session.ask_step(length=size))
        self.height_spin.valueChanged.connect(lambda size: self.session.ask_step(height=size))
        self.start_button.clicked.connect(lambda _: self.session.set_start())
        self._register_scene_callbacks()
        self.refresh_timer.start()
        self.refresh()

    # ------------------------------------------------------------- layout
    def _build(self, mapping_path, config_path):
        self.overall_box = StatusBox(16)

        self.joypad_edit = QtWidgets.QLineEdit(core.DEFAULT_JOYPAD)
        self.robot_edit = QtWidgets.QLineEdit(core.DEFAULT_ROBOT)
        self.mapping_edit = QtWidgets.QLineEdit(mapping_path)
        self.config_edit = QtWidgets.QLineEdit(config_path)
        self.connect_button = QtWidgets.QPushButton("Connect")
        self.connect_button.setMinimumHeight(30)
        connection = QtWidgets.QGroupBox("1. Connection")
        form = QtWidgets.QFormLayout(connection)
        form.addRow("Joypad address", self.joypad_edit)
        form.addRow("Robot address", self.robot_edit)
        form.addRow("Joypad settings", self._with_browse(self.config_edit))
        form.addRow("Motor mapping", self._with_browse(self.mapping_edit))
        form.addRow(self.connect_button)

        self.joypad_check = QtWidgets.QCheckBox("Let the joypad move the rig")
        self.joypad_box = StatusBox()
        self.input_label = QtWidgets.QLabel()
        self.input_label.setWordWrap(True)
        joypad = QtWidgets.QGroupBox("2. Joypad \u2192 rig")
        column = QtWidgets.QVBoxLayout(joypad)
        self.speed_spin = QtWidgets.QSpinBox()
        self.speed_spin.setRange(5, 200)
        self.speed_spin.setSingleStep(5)
        self.speed_spin.setValue(100)
        self.speed_spin.setSuffix(" %")
        self.speed_spin.setToolTip(
            "Speed of the rig when a stick is held all the way.\n"
            "100 % is the rate of each control in the joypad settings."
        )
        speed_row = QtWidgets.QHBoxLayout()
        speed_row.addWidget(QtWidgets.QLabel("Rig speed"))
        speed_row.addWidget(self.speed_spin, 1)
        self.gait_combo = QtWidgets.QComboBox()
        for name in gait.GAITS:
            self.gait_combo.addItem(GAIT_LABELS[name], name)
        self.gait_combo.setToolTip(
            "How the robot walks. L3 pressed in goes to the next one.\n"
            "While walking, the feet in the air come down before it changes."
        )
        gait_row = QtWidgets.QHBoxLayout()
        gait_row.addWidget(QtWidgets.QLabel("Gait"))
        gait_row.addWidget(self.gait_combo, 1)
        self.length_spin = self._step_spin(
            "How far the robot goes on one step. It counts from the next foot that lifts."
        )
        self.height_spin = self._step_spin(
            "How high the robot lifts a foot. It counts from the next foot that lifts."
        )
        step_row = QtWidgets.QHBoxLayout()
        step_row.addWidget(QtWidgets.QLabel("Step"))
        step_row.addWidget(self.length_spin, 1)
        step_row.addWidget(QtWidgets.QLabel("Lift"))
        step_row.addWidget(self.height_spin, 1)
        self.walk_label = QtWidgets.QLabel()
        self.walk_label.setWordWrap(True)
        self.tilt_label = QtWidgets.QLabel()
        self.tilt_label.setWordWrap(True)
        self.tilt_label.setToolTip(
            "Roll: positive with the left side of the joypad up. Pitch: positive with its far\n"
            "side down. The rig should lean the same way. Nobody has checked these directions\n"
            "with a real joypad yet."
        )
        self.place_label = QtWidgets.QLabel()
        self.place_label.setWordWrap(True)
        self.place_label.setToolTip(
            "Base_main_FS_jnt in the world, seen from the start. Heading: positive to the left.\n"
            "Counted from the steps of the rig: a robot that slips is somewhere else."
        )
        self.start_button = QtWidgets.QPushButton("Set start here")
        self.start_button.setToolTip("Count the way walked from here. The rig does not move.")
        place_row = QtWidgets.QHBoxLayout()
        place_row.addWidget(self.place_label, 1)
        place_row.addWidget(self.start_button)
        column.addWidget(self.joypad_check)
        column.addLayout(speed_row)
        column.addLayout(gait_row)
        column.addLayout(step_row)
        column.addWidget(self.walk_label)
        column.addWidget(self.joypad_box)
        column.addWidget(self.tilt_label)
        column.addLayout(place_row)
        column.addWidget(self.input_label)

        self.robot_check = QtWidgets.QCheckBox("Send the rig's pose to the robot")
        self.interval_spin = QtWidgets.QSpinBox()
        self.interval_spin.setRange(0, 1000)
        self.interval_spin.setSuffix(" ms")
        self.interval_spin.setSpecialValueText("the robot's own")
        self.interval_spin.setToolTip(
            "Time between two motors: a pass over all 18 takes 18 times as long.\n"
            "The robot refuses to go below the limit set on the Raspberry Pi."
        )
        interval_row = QtWidgets.QHBoxLayout()
        interval_row.addWidget(QtWidgets.QLabel("Robot update interval"))
        interval_row.addWidget(self.interval_spin, 1)
        self.robot_box = StatusBox()
        self.angle_table = QtWidgets.QTableWidget(len(LEGS), len(SEGMENTS))
        self.angle_table.setHorizontalHeaderLabels(["_%s_FS_jnt \u00b0" % s for s in SEGMENTS])
        self.angle_table.setVerticalHeaderLabels(LEGS)
        self.angle_table.setEditTriggers(QtWidgets.QAbstractItemView.NoEditTriggers)
        self.angle_table.setSelectionMode(QtWidgets.QAbstractItemView.NoSelection)
        self.angle_table.horizontalHeader().setSectionResizeMode(QtWidgets.QHeaderView.Stretch)
        for row in range(len(LEGS)):
            for col in range(len(SEGMENTS)):
                item = QtWidgets.QTableWidgetItem("\u2013")
                item.setTextAlignment(QtCore.Qt.AlignCenter)
                self.angle_table.setItem(row, col, item)
        self.angle_table.verticalHeader().setSectionResizeMode(QtWidgets.QHeaderView.Fixed)
        self.angle_table.verticalHeader().setDefaultSectionSize(20)
        self.angle_table.setFixedHeight(
            self.angle_table.horizontalHeader().sizeHint().height() + len(LEGS) * 20 + 4
        )
        self.angle_label = QtWidgets.QLabel()
        self.angle_label.setWordWrap(True)
        self.stats_label = QtWidgets.QLabel()
        self.stats_label.setWordWrap(True)
        robot = QtWidgets.QGroupBox("3. Rig \u2192 robot")
        column = QtWidgets.QVBoxLayout(robot)
        for widget in (
            self.robot_check,
            interval_row,
            self.robot_box,
            self.angle_label,
            self.angle_table,
            self.stats_label,
        ):
            if isinstance(widget, QtWidgets.QLayout):
                column.addLayout(widget)
            else:
                column.addWidget(widget)

        self.event_list = QtWidgets.QPlainTextEdit()
        self.event_list.setReadOnly(True)
        self.event_list.setMaximumBlockCount(300)
        self.event_list.setMinimumHeight(110)
        self.event_list.setSizePolicy(
            QtWidgets.QSizePolicy.Expanding, QtWidgets.QSizePolicy.Ignored
        )
        events = QtWidgets.QGroupBox("What happened")
        QtWidgets.QVBoxLayout(events).addWidget(self.event_list)

        content = QtWidgets.QWidget()
        column = QtWidgets.QVBoxLayout(content)
        for widget in (connection, joypad, robot):
            column.addWidget(widget)
        column.addWidget(events, 1)
        scroll = QtWidgets.QScrollArea()  # small screens: scroll, never squash
        scroll.setWidgetResizable(True)
        scroll.setFrameShape(QtWidgets.QFrame.NoFrame)
        scroll.setHorizontalScrollBarPolicy(QtCore.Qt.ScrollBarAlwaysOff)
        scroll.setWidget(content)
        outer = QtWidgets.QVBoxLayout(self)
        outer.addWidget(self.overall_box)  # stays in view while the rest scrolls
        outer.addWidget(scroll, 1)
        self.robot_edit.textChanged.connect(self._follow_destination)
        self.setMinimumWidth(440)
        self.resize(480, 940)

    @staticmethod
    def _default_mapping(endpoint):
        return os.path.join(HERE, core.mapping_file(endpoint))

    def _follow_destination(self, endpoint):
        """Offer the mapping of the new destination, unless another file was chosen."""
        offered = [self._default_mapping(e) for e in (core.DEFAULT_ROBOT, "")]
        if self.mapping_edit.text().strip() in offered:
            self.mapping_edit.setText(self._default_mapping(endpoint.strip()))

    def _load_addresses(self, path):
        """Fill in this workstation's addresses. A bad file leaves this machine's."""
        try:
            joypad, robot = core.load_addresses(path)
        except core.LinkError as error:
            self.add_event("error", "%s. Using this machine's addresses instead" % error)
            return
        self.joypad_edit.setText(joypad)
        self.robot_edit.setText(robot)

    def _with_browse(self, edit):
        holder, button = QtWidgets.QWidget(), QtWidgets.QPushButton("Browse")
        row = QtWidgets.QHBoxLayout(holder)
        row.setContentsMargins(0, 0, 0, 0)
        row.addWidget(edit, 1)
        row.addWidget(button)

        def browse():
            path, _ = QtWidgets.QFileDialog.getOpenFileName(
                self, "Choose a file", edit.text(), "JSON (*.json)"
            )
            if path:
                edit.setText(os.path.normpath(path))

        button.clicked.connect(browse)
        return holder

    # ------------------------------------------------------------- clicks
    def _on_connect(self):
        if self.session.connected:
            self.session.disconnect_links()
            return
        joypad, robot = self.joypad_edit.text().strip(), self.robot_edit.text().strip()
        if (
            robot.startswith("tcp://")
            and not core.is_local(robot)
            and not self.confirm_physical(robot)
        ):
            self.add_event("info", "Not connected: %s was not confirmed" % robot)
            return
        self.session.connect_links(joypad, robot, self.config_edit.text().strip())

    @staticmethod
    def _step_spin(explanation):
        """A size in cm. It is off until the robot says which ones it takes."""
        spin = QtWidgets.QDoubleSpinBox()
        spin.setDecimals(1)
        spin.setSingleStep(0.5)
        spin.setSuffix(" cm")
        spin.setKeyboardTracking(False)  # one request for a number, not one for each digit
        spin.setToolTip(explanation)
        spin.setEnabled(False)
        return spin

    def _on_interval(self, milliseconds):
        self.session.write_interval_ms = milliseconds or None

    def _on_speed(self, percent):
        self.session.rig_speed = percent / 100.0

    def confirm_physical(self, endpoint):
        """Poses leaving this machine move servos: ask first."""
        answer = QtWidgets.QMessageBox.warning(
            self,
            "Physical robot",
            "%s is not this machine.\n\nOnce you start sending, the servos of the physical robot "
            "follow the rig. Connect?" % endpoint,
            QtWidgets.QMessageBox.Yes | QtWidgets.QMessageBox.Cancel,
            QtWidgets.QMessageBox.Cancel,
        )
        return answer == QtWidgets.QMessageBox.Yes

    # ------------------------------------------------------------ display
    def add_event(self, level, text):
        self.event_list.appendPlainText(
            "%s  %s%s" % (time.strftime("%H:%M:%S"), "ERROR: " if level == "error" else "", text)
        )
        bar = self.event_list.verticalScrollBar()
        bar.setValue(bar.maximum())  # the newest event is the one that matters
        self._logger.log(logging.ERROR if level == "error" else logging.INFO, text)

    def refresh(self):
        s = self.session
        joypad, robot = s.joypad_status(), s.robot_status()
        self.overall_box.show_status(
            status.overall_status(joypad, robot, s.robot_is_local, s.worked_out)
        )
        self.joypad_box.show_status(joypad)
        self.robot_box.show_status(robot)
        self.connect_button.setText("Disconnect" if s.connected else "Connect")
        # Editing these while connected would change nothing: say so by locking them.
        for field in (self.joypad_edit, self.robot_edit, self.config_edit.parentWidget()):
            field.setEnabled(not s.connected)
        self.mapping_edit.parentWidget().setEnabled(not s.robot_enabled)
        for box, on in ((self.joypad_check, s.joypad_enabled), (self.robot_check, s.robot_enabled)):
            box.setEnabled(s.connected)
            box.setChecked(on)
        self.gait_combo.setEnabled(s.gait is not None)
        self.gait_combo.setCurrentIndex(self.gait_combo.findData(s.gait))
        self._show_step(s)
        self.walk_label.setText(s.walk_text())
        self.tilt_label.setText(s.tilt_text())
        self._show_place(s)
        self._show_inputs(s)
        self._show_robot(s)

    def _show_step(self, s):
        for index, spin in enumerate((self.length_spin, self.height_spin)):
            spin.setEnabled(s.step is not None)
            if s.step is None or spin.hasFocus():  # not while somebody writes in it
                continue
            spin.blockSignals(True)
            spin.setRange(*s.step_range[index])
            spin.setValue(s.step[index])
            spin.blockSignals(False)

    def _show_place(self, s):
        try:
            text = "X %+.1f cm   Z %+.1f cm   heading %+.1f\u00b0" % tuple(
                round(value, 1) + 0.0 for value in s.place()  # no "-0.0"
            )
        except core.LinkError as error:
            text = "unknown: %s" % error
        self.place_label.setText("From the start: " + text)

    def _show_inputs(self, s):
        if s.joypad_state is None or s.joypad_age() > s.silence:
            self.input_label.setText("Sticks and buttons: nothing received")
            return
        state = s.joypad_state
        pressed = [name for name, value in state["buttons"].items() if value]
        self.input_label.setText(
            "L3 (%+.2f, %+.2f)   R3 (%+.2f, %+.2f)   L2 %.2f   R2 %.2f\nPressed: %s   Messages: %d"
            % (
                state["sticks"]["L3"]
                + state["sticks"]["R3"]
                + (
                    state["triggers"]["L2"],
                    state["triggers"]["R2"],
                    ", ".join(pressed) or "none",
                    s.joypad_stats.count,
                )
            )
        )

    def _show_robot(self, s):
        # Without a pose in range since the box was ticked there is no servo angle to show.
        if s.robot_enabled and (s.holding or not s.out_of_range):
            meaning = (
                "Servo angles held, sent again and again"
                if s.holding
                else ("Servo angles being sent")
            )
            angles = {core.rig_name(s.mapping, motor): value for motor, value in s.pose.items()}
        else:
            meaning = "Joint angles of the rig, not sent"
            try:
                angles = s.rig.read_joints()
            except core.LinkError as error:  # no rig in this scene, for example
                meaning, angles = "No angles to show: %s" % error, {}
        self.angle_label.setText(meaning)
        for row, leg in enumerate(LEGS):
            for col, segment in enumerate(SEGMENTS):
                joint = "%s_%s_FS_jnt" % (leg, segment)
                value, cell = angles.get(joint), self.angle_table.item(row, col)
                cell.setText("\u2013" if value is None else "%.1f" % value)
                tone = status.cell_tone(joint, s.out_of_range)
                for role, colour in zip(
                    (QtCore.Qt.BackgroundRole, QtCore.Qt.ForegroundRole),
                    COLOURS.get(tone, (None, None)),
                ):
                    cell.setData(role, colour and QtGui.QColor(colour))
        stats = s.robot_stats
        self.stats_label.setText(
            "No pose sent yet"
            if not stats.count
            else "%s: %d poses, %d of them held, longest gap %.0f ms, largest step %.1f\u00b0%s"
            % (
                "This run" if s.robot_enabled else "Last run",
                stats.count,
                stats.held,
                stats.longest_gap * 1000,
                stats.largest_step,
                " (%s)" % s.largest_step_joint() if stats.largest_step_name else "",
            )
        )

    # ----------------------------------------------------------- lifetime
    def _register_scene_callbacks(self):
        try:
            import maya.api.OpenMaya as om
        except ImportError:
            return
        for event in (om.MSceneMessage.kAfterOpen, om.MSceneMessage.kAfterNew):
            self._callbacks.append(
                om.MSceneMessage.addCallback(event, lambda *_: self.session.scene_changed())
            )

    def shutdown(self):
        """Stop the timers, close the sockets and the log. Safe to call twice."""
        if self._closed:
            return
        self._closed = True
        self.refresh_timer.stop()
        if self.session is not None:
            self.session.disconnect_links()
        for callback in self._callbacks:
            import maya.api.OpenMaya as om

            om.MMessage.removeCallback(callback)
        self._callbacks = []
        self._logger.removeHandler(self._handler)
        self._handler.close()

    def closeEvent(self, event):
        self.shutdown()
        super().closeEvent(event)


def close():
    """Close the panel, stopping its timers and closing both sockets."""
    global _panel
    panels = [_panel] if _panel is not None else []
    application = QtWidgets.QApplication.instance()
    if application is not None:  # also catches a panel left by an old module
        panels += [
            w
            for w in application.topLevelWidgets()
            if w.objectName() == OBJECT_NAME and w is not _panel
        ]
    for panel in panels:
        try:
            if hasattr(panel, "shutdown"):
                panel.shutdown()
            panel.close()
            panel.deleteLater()
        except RuntimeError:  # the C++ widget is already gone
            pass
    _panel = None


def show(mapping_path=None, config_path=None, addresses_path=None):
    """Open the panel. Running this twice leaves exactly one."""
    global _panel
    close()
    _panel = HexapodLinkPanel(_maya_main_window(), mapping_path, config_path, addresses_path)
    _panel.show()
    return _panel


if __name__ == "__main__":
    show()

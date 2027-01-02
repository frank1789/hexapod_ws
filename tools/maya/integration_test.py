# -*- coding: utf-8 -*-
"""Headless end-to-end test of the panel, on this machine only.

Runs the real panel inside mayapy (standalone, offscreen Qt) against the scene
copy, with fake_joypad.py and fake_robot.py as child processes on 127.0.0.1.

    mayapy integration_test.py <scene_copy.ma>

It does not prove anything about the Maya window: see the checklist.
"""

import json
import math
import os
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
ROBOT_PORT, JOYPAD_PORT = 5656, 5657  # not 5556 and 5557: a Maya already open may be using them
PORTS = {
    "fake_robot.py": ROBOT_PORT,
    "fake_joypad.py": JOYPAD_PORT,
    "fake_gait.py": JOYPAD_PORT + 1,
}
RESULTS = []


def check(name, passed, detail=""):
    RESULTS.append((name, bool(passed), detail))
    print("%s  %s  %s" % ("PASS" if passed else "FAIL", name, detail), flush=True)


def main(scene):
    # Widgets need a QApplication, and standalone Maya would otherwise create a
    # bare QCoreApplication: make ours first.
    from PySide6 import QtWidgets

    app = QtWidgets.QApplication.instance() or QtWidgets.QApplication([])
    import maya.standalone

    maya.standalone.initialize(name="python")
    import maya.cmds as cmds
    import fake_gait
    import hexapod_link_gait as gait
    import hexapod_maya_link as link

    def pump(seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            app.processEvents()
            time.sleep(0.002)

    children = []

    def spawn(script, *args, log=None):
        out = open(log, "w") if log else subprocess.DEVNULL
        port = PORTS[script]
        child = subprocess.Popen(
            [sys.executable, os.path.join(HERE, script), "--port", str(port)] + list(args),
            stdout=out,
            stderr=subprocess.STDOUT,
            cwd=HERE,
        )
        children.append(child)
        return child

    def stop(child):
        child.kill()
        child.wait()

    def robot_lines():
        with open(robot_log) as handle:
            return [line for line in handle.read().splitlines() if line.startswith("POSE")]

    def panels():
        return [w for w in app.topLevelWidgets() if w.objectName() == link.OBJECT_NAME]

    def open_scene():
        cmds.file(scene, open=True, force=True, executeScriptNodes=False, prompt=False)
        cmds.undoInfo(state=True)
        cmds.flushUndo()

    def events():
        return panel.event_list.toPlainText()

    def picture(name):
        panel.refresh()
        app.processEvents()
        panel.grab().save(os.path.join(HERE, "panel_%s.png" % name))

    def new_panel():
        opened = link.show(mapping_path=test_mapping, addresses_path=no_addresses)
        opened.joypad_edit.setText("tcp://127.0.0.1:%d" % JOYPAD_PORT)
        opened.robot_edit.setText("tcp://127.0.0.1:%d" % ROBOT_PORT)
        return opened

    def zero_body():
        for attr in body:
            cmds.setAttr(attr, 0.0)

    test_mapping = os.path.join(HERE, "rig_mapping.test.json")
    folder = tempfile.TemporaryDirectory()  # never the addresses of this workstation
    no_addresses = os.path.join(folder.name, "absent.json")
    addresses = os.path.join(folder.name, "link_local.json")
    real_mapping = os.path.join(HERE, "rig_mapping.json")
    robot_log = os.path.join(HERE, "integration_fake_robot.log")
    tx, tilt = "Body_01_ctrl.translateX", "Body_01_ctrl.rotateZ"
    try:
        open_scene()

        # --- the addresses of the workstation
        def shown():
            return panel.joypad_edit.text(), panel.robot_edit.text()

        local = ("tcp://127.0.0.1:5557", "tcp://127.0.0.1:5556")
        panel = link.show(addresses_path=no_addresses)
        check("without link_local.json the addresses are this machine's", shown() == local)
        remote = {"joypad": "tcp://192.0.2.1:5557", "robot": "tcp://192.0.2.1:5556"}
        with open(addresses, "w", encoding="utf-8") as handle:
            json.dump(remote, handle)
        panel = link.show(addresses_path=addresses)
        check(
            "link_local.json fills in the addresses, without connecting",
            shown() == (remote["joypad"], remote["robot"]) and not panel.session.connected,
        )
        with open(addresses, "w", encoding="utf-8") as handle:
            json.dump({"robot": "192.0.2.1"}, handle)
        panel = link.show(addresses_path=addresses)
        check(
            "a wrong link_local.json is reported and nothing in it is used",
            shown() == local and "ERROR: link_local.json" in events(),
            events(),
        )

        robot = spawn("fake_robot.py", "--changes", log=robot_log)
        panel = new_panel()
        session = panel.session
        by_place = link.core.legs_by_place(session.rig.read_leg_places())  # refuses another scene

        def motor_of(leg, segment):
            """The motor that the mapping in use gives to a joint of this scene."""
            attribute = "%s_%s_FS_jnt." % (leg, segment)
            return next(
                motor
                for motor in link.core.MOTORS
                if session.mapping[motor]["attribute"].startswith(attribute)
            )

        pump(0.1)
        check(
            "starts disconnected, and says so",
            panel.overall_box.text().startswith("Disconnected") and not session.connected,
        )
        joints = session.rig.read_joints()
        shown_angles = [
            panel.angle_table.item(row, col).text() for row in range(6) for col in range(3)
        ]
        check(
            "the angles of the rig are shown before anything is sent, and named as such",
            shown_angles == ["%.1f" % angle for angle in joints.values()]
            and len(joints) == 18
            and "not sent" in panel.angle_label.text(),
            shown_angles,
        )
        cmds.setAttr("Body_01_ctrl.rotateY", 5.0)
        pump(0.3)
        moved = session.rig.read_joints()
        check(
            "the angles shown follow the rig",
            moved != joints
            and panel.angle_table.item(0, 0).text() == "%.1f" % list(moved.values())[0],
        )
        cmds.setAttr("Body_01_ctrl.rotateY", 0.0)
        cost = time.perf_counter()
        for _ in range(100):
            session.rig.read_joints()
        cost = (time.perf_counter() - cost) * 10.0
        check("reading the angles takes under 10 ms", cost < 10.0, "%.2f ms" % cost)
        panel.joypad_check.click()
        panel.robot_check.click()
        check(
            "the two boxes cannot be ticked before connecting",
            not (panel.joypad_check.isChecked() or panel.robot_check.isChecked()),
        )
        picture("1_disconnected")

        # --- address guard: poses leave this machine only after an explicit yes
        asked = []
        panel.confirm_physical = lambda endpoint: asked.append(endpoint)  # answers None: no
        panel.robot_edit.setText("tcp://192.0.2.1:5556")
        panel.connect_button.click()
        check(
            "a physical robot is not connected without confirmation",
            len(asked) == 1 and not session.connected,
        )
        panel.confirm_physical = lambda endpoint: True
        panel.connect_button.click()  # a documentation address: nobody answers
        check(
            "another machine as destination selects the measured mapping",
            panel.mapping_edit.text() == real_mapping,
            panel.mapping_edit.text(),
        )
        panel.robot_check.click()
        check(
            "while it is not measured, sending is refused and says how to measure it",
            not session.robot_enabled
            and "calibrate_mapping.py" in panel.robot_box.text()
            and session.robot_stats.count == 0,
            panel.robot_box.text(),
        )
        panel.mapping_edit.setText(test_mapping)
        panel.robot_check.click()
        check(
            "the invented test mapping is refused for a physical robot",
            session.connected
            and not session.robot_enabled
            and not panel.robot_check.isChecked()
            and "invented test values" in panel.robot_box.text()
            and session.robot_stats.count == 0,
            panel.robot_box.text(),
        )
        panel.connect_button.click()
        panel.mapping_edit.setText("my_own.json")
        panel.robot_edit.setText("tcp://127.0.0.1:%d" % ROBOT_PORT)
        check(
            "a mapping chosen by hand is left alone",
            panel.mapping_edit.text() == "my_own.json",
        )
        panel.mapping_edit.setText(real_mapping)
        panel.robot_edit.setText("tcp://localhost:%d" % ROBOT_PORT)
        panel.robot_edit.setText("tcp://127.0.0.1:%d" % ROBOT_PORT)
        check(
            "back on this machine the test mapping is selected again",
            panel.mapping_edit.text() == test_mapping,
            panel.mapping_edit.text(),
        )

        # --- joypad -> rig
        panel.connect_button.click()
        pump(0.3)
        check(
            "connected without a joypad: says none has arrived",
            "No joypad yet" in panel.joypad_box.text()
            and panel.connect_button.text() == "Disconnect"
            and not panel.robot_edit.isEnabled(),
        )
        joypad = spawn("fake_joypad.py", "--r3", "0", "1", "--press", "Cross")
        pump(0.9)
        check(
            "joypad received, and its inputs are shown",
            "not driven" in panel.joypad_box.text()
            and "Pressed: Cross" in panel.input_label.text()
            and "+1.00" in panel.input_label.text(),
            panel.input_label.text(),
        )
        body = [a["attribute"] for a in session.config["layout"]["axes"]]
        check("box off: the stick does not move the rig", cmds.getAttr(tilt) == 0.0)
        picture("2_received")
        panel.joypad_check.click()
        durations, t0 = [], time.monotonic()
        while time.monotonic() - t0 < 0.15:
            a = time.monotonic()
            app.processEvents()
            durations.append(time.monotonic() - a)
            time.sleep(0.002)
        moved = cmds.getAttr(tilt)  # R3 forward, see link_config.json
        check(
            "the stick moves the expected control",
            5.2 < moved < 9.9,
            "0.15 s at 45 deg/s -> %.2f deg" % moved,
        )
        check("no other control moved", all(abs(cmds.getAttr(o)) < 1e-9 for o in body if o != tilt))
        check("undo queue stays empty", not cmds.undoInfo(q=True, undoName=True))
        check(
            "says only the rig moves",
            "Nothing is being sent to the robot" in panel.overall_box.text(),
            panel.overall_box.text(),
        )

        panel.speed_spin.setValue(10)  # 4.5 deg/s: the travel limit must not be what stops it
        cmds.setAttr(tilt, 0.0)
        stop(joypad)
        at_kill = cmds.getAttr(tilt)
        pump(0.7)
        after_timeout = cmds.getAttr(tilt)
        pump(0.6)
        check(
            "a silent joypad stops the rig within about 0.5 s, and the panel says so",
            cmds.getAttr(tilt) == after_timeout
            and 0.0 < after_timeout - at_kill <= 4.5 * 0.6 + 1e-6
            and "silent" in panel.joypad_box.text(),
            panel.joypad_box.text(),
        )
        joypad = spawn("fake_joypad.py")  # centred stick
        pump(0.9)
        centred = cmds.getAttr(tilt)
        pump(0.4)
        check(
            "a centred stick moves nothing",
            cmds.getAttr(tilt) == centred and "driving the rig" in panel.joypad_box.text(),
        )
        stop(joypad)
        panel.joypad_check.click()

        # --- how far the stick leans multiplies the speed: 0.625 is half way past the
        # dead zone, so a quarter of the speed
        zero_body()
        panel.speed_spin.setValue(34)  # 15 deg/s, slow enough to stay inside the limits
        pump(0.6)
        joypad = spawn("fake_joypad.py", "--r3", "0", "0.625")
        panel.joypad_check.click()
        pump(0.9)
        cmds.setAttr(tilt, -8.0)
        start, t0 = cmds.getAttr(tilt), time.monotonic()
        pump(0.8)
        speed = abs(cmds.getAttr(tilt) - start) / (time.monotonic() - t0)
        check("a stick half way moves the rig slowly", 3.1 < speed < 4.6, "%.2f deg/s" % speed)
        panel.speed_spin.setValue(17)
        start, t0 = cmds.getAttr(tilt), time.monotonic()
        pump(0.8)
        halved = abs(cmds.getAttr(tilt) - start) / (time.monotonic() - t0)
        panel.speed_spin.setValue(100)
        check("the rig speed field halves the speed", 1.5 < halved < 2.3, "%.2f deg/s" % halved)
        stop(joypad)
        panel.joypad_check.click()

        # --- each input moves the body the way link_config.json says
        for args, attribute, sign in (
            (("--press", "Right"), "translateZ", 1),
            (("--press", "Left"), "translateZ", -1),
            (("--press", "Up"), "translateX", 1),
            (("--press", "Down"), "translateX", -1),
            (("--r2", "1"), "translateY", 1),
            (("--r3", "1", "0"), "rotateX", -1),
            (("--r3", "0", "1"), "rotateZ", 1),
            (("--press", "R1"), "rotateY", -1),
        ):
            zero_body()
            pump(0.6)  # with the box off, let the last message of the previous case expire
            joypad = spawn("fake_joypad.py", *args)
            panel.joypad_check.click()
            pump(0.9)
            stop(joypad)
            panel.joypad_check.click()
            value = cmds.getAttr("Body_01_ctrl." + attribute)
            others = [
                a for a in body if a != "Body_01_ctrl." + attribute and abs(cmds.getAttr(a)) >= 1e-9
            ]
            check(
                "%s moves only %s, sign %+d" % (" ".join(args), attribute, sign),
                value * sign > 0.1 and not others,
                "%.2f, others moved: %s" % (value, others),
            )

        # --- inside every single limit, yet out of reach for one leg
        def move(inputs, elapsed):
            return session.rig.move(session.config["layout"], inputs, elapsed)

        for name, value in {
            "translateX": -2.9,
            "translateZ": 2.9,
            "translateY": 1.9,
            "rotateX": 9.8,
            "rotateY": 14.8,
            "rotateZ": 9.8,
        }.items():
            cmds.setAttr("Body_01_ctrl." + name, value)
        push = {"Right": 1.0, "Down": 1.0, "R2": 1.0, "L1": 1.0, "R3.x": -1.0, "R3.y": 1.0}
        blocked = []
        for _ in range(60):
            blocked = blocked or move(push, 0.02)
        worst = max(session.rig.reach_errors().values())
        check(
            "a combined movement out of reach is held and names the leg",
            blocked == [by_place["L_front"]] and worst <= link.core.REACH_TOLERANCE,
            "%s, %.4f cm" % (blocked, worst),
        )
        pump(0.6)
        held = ("--r2", "1", "--r3", "-1", "1", "--press", "L1", "Right", "Down")
        joypad = spawn("fake_joypad.py", *held)
        panel.joypad_check.click()
        pump(1.2)
        check(
            "the panel names the leg that holds the rig, and the top line agrees",
            by_place["L_front"] in panel.joypad_box.text()
            and "leg out of reach" in panel.overall_box.text(),
            panel.joypad_box.text(),
        )
        picture("3_out_of_reach")
        panel.joypad_check.click()
        stop(joypad)
        x = cmds.getAttr(tx)
        check(
            "the rig can move back from the limit",
            move({"Up": 1.0}, 0.1) == [] and cmds.getAttr(tx) > x,
        )
        x = cmds.getAttr(tx)
        move({"Select": 1.0}, 0.02)
        check("Select does not recentre the body", cmds.getAttr(tx) == x)
        move({"Triangle": 1.0}, 0.02)
        check("Triangle returns the body to zero", all(abs(cmds.getAttr(a)) < 1e-9 for a in body))
        cmds.setAttr("Body_01_ctrl.translateY", 8.0)
        move({"L2": 1.0}, 0.1)
        check(
            "a rig left out of reach by hand can come back",
            cmds.getAttr("Body_01_ctrl.translateY") < 8.0,
        )
        zero_body()

        # --- Select: the body follows the tilt of the joypad, and goes back when it ends
        pump(0.6)
        lean = ("--tilt", "5", "-4", "--press", "Select", "--press-after", "1.5")
        joypad = spawn("fake_joypad.py", *lean)
        panel.joypad_check.click()
        pump(1.0)
        check(
            "before Select the tilt moves nothing, and the panel says so",
            all(abs(cmds.getAttr(a)) < 1e-9 for a in body) and "off" in panel.tilt_label.text(),
            panel.tilt_label.text(),
        )
        pump(2.0)
        roll, pitch = cmds.getAttr("Body_01_ctrl.rotateX"), -cmds.getAttr(tilt)
        check(
            "after Select the body has the roll and the pitch of the joypad",
            abs(roll - 5.0) < 1e-3 and abs(pitch + 4.0) < 1e-3,
            "roll %.3f, pitch %.3f" % (roll, pitch),
        )
        check(
            "the panel says that the body follows the tilt",
            "follows the tilt" in panel.tilt_label.text(),
            panel.tilt_label.text(),
        )
        stop(joypad)
        pump(1.2)
        check(
            "a silent joypad ends it and the body goes back",
            not session.tilt.leaning and all(abs(cmds.getAttr(a)) < 1e-5 for a in body),
        )
        panel.joypad_check.click()
        zero_body()

        # --- walking: the secondary control of the base goes over feet that stay put
        legs = link.LEGS
        stands_at = {leg: at for at, leg in by_place.items()}
        base = ["Base_main_secondary_ctrl." + c for c in ("translateX", "translateZ", "rotateY")]
        feet = [leg + "_ik_tip_ctrl.translate" + c for leg in legs for c in "XYZ"]

        def zero_walk():
            session.follower.forget()
            for attr in base + feet:
                cmds.setAttr(attr, 0.0)

        def at_rest():
            return all(abs(cmds.getAttr(a)) < 0.01 for a in feet)

        def in_world(leg):
            return cmds.xform(leg + "_tip_jnt", query=True, worldSpace=True, translation=True)

        def walk(robot, seconds, **way):
            """Follow the robot without sockets or clock. Returns the slide, feet up, and cost."""
            slide, raised, spent, ticks = 0.0, 0, 0.0, round(seconds / 0.02)
            for _ in range(ticks):
                was = set(robot.in_the_air)
                before = {leg: in_world(leg) for leg in legs}
                robot.advance(**dict({"ahead": 0, "left": 0, "turn": 0, "elapsed": 0.02}, **way))
                message = gait.decode_gait(json.dumps(robot.message()))
                begun = time.perf_counter()
                held_by = session.rig.follow(session.follower, message, 0.02)
                spent += time.perf_counter() - begun
                assert not held_by, held_by
                after = {leg: in_world(leg) for leg in legs}
                raised = max(raised, sum(after[leg][1] > ground + 0.01 for leg in legs))
                for leg in legs:
                    name = stands_at[leg]
                    if name not in was and name not in robot.in_the_air:
                        slide = max(slide, math.dist(before[leg], after[leg]))
            return slide, raised, spent / ticks * 1000.0

        ground = max(in_world(leg)[1] for leg in legs)
        for way, name in (
            ({"ahead": 1.0}, "forward"),
            ({"ahead": -1.0}, "backward"),
            ({"turn": -1.0}, "turn right"),
            ({"turn": 1.0}, "turn left"),
            ({"left": -1.0}, "right"),
            ({"left": 1.0}, "left"),
        ):
            zero_walk()
            session.start_place = (0.0, 0.0, 0.0)
            robot_walk = fake_gait.FakeGait()
            walk(robot_walk, 0.02)
            slide, raised, cost = walk(robot_walk, 3.0, **way)
            x, z, heading = place = session.place()
            wanted = {
                "forward": x > 10 and abs(z) < 0.01 and abs(heading) < 0.01,
                "backward": x < -10 and abs(z) < 0.01 and abs(heading) < 0.01,
                "turn right": heading < -30 and abs(x) + abs(z) < 0.01,
                "turn left": heading > 30 and abs(x) + abs(z) < 0.01,
                "right": z > 10 and abs(x) < 0.01 and abs(heading) < 0.01,
                "left": z < -10 and abs(x) < 0.01 and abs(heading) < 0.01,
            }[name]
            check(
                "walk %s: Base_main_FS_jnt goes that way, feet on the ground stay put" % name,
                wanted and slide < 0.01 and raised == 3,
                "%s, slide %.4f cm, %d up, %.1f ms a tick" % (place, slide, raised, cost),
            )
            check("  and a tick leaves time for Maya", cost < 10.0, "%.1f ms" % cost)
            walk(robot_walk, 3.0)
            check(
                "  and when the robot stands so does the rig",
                not session.follower.following and at_rest(),
            )
        check("walking leaves the body control alone", all(cmds.getAttr(a) == 0.0 for a in body))

        def refusal(robot, **way):
            try:
                walk(robot, 0.1, **way)
            except link.core.LinkError as error:
                return str(error)
            return ""

        cmds.setAttr("L_Mid_Leg_ik_fk_switch_ctrl.ik_fk_switch", 1)
        zero_walk()
        robot_walk = fake_gait.FakeGait()
        walk(robot_walk, 0.02)
        refused = refusal(robot_walk, ahead=1.0)
        cmds.setAttr("L_Mid_Leg_ik_fk_switch_ctrl.ik_fk_switch", 0)
        check("a leg in FK is refused by name", "L_Mid_Leg is in FK" in refused, refused)
        zero_walk()
        robot_walk = fake_gait.FakeGait()
        robot_walk.feet["L_mid"] = (0.0, 0.2, 0.0)
        still = gait.decode_gait(json.dumps(dict(robot_walk.message(), walking=False)))
        try:
            session.rig.follow(session.follower, still, 0.02)
            refused = ""
        except link.core.LinkError as error:
            refused = str(error)
        check(
            "a robot whose feet rest elsewhere is refused, naming the leg",
            by_place["L_mid"] + " rests at" in refused,
            refused,
        )

        zero_walk()
        for name, value in (("translateX", 3.0), ("translateY", 2.0), ("translateZ", 3.0)):
            cmds.setAttr("Body_01_ctrl." + name, value)
        holds = {}
        for way in ("ahead", "left", "turn"):
            for sign in (1.0, -1.0):
                zero_walk()
                robot_walk = fake_gait.FakeGait()
                walk(robot_walk, 0.02)
                try:
                    walk(robot_walk, 2.0, **{way: sign})
                except AssertionError as held_by:
                    holds["%s %+d" % (way, sign)] = str(held_by)
        check("it walks with the body at its furthest corner", not holds, holds)

        zero_walk()
        zero_body()
        robot_walk = fake_gait.FakeGait()
        walk(robot_walk, 0.02)
        height = 0.0  # as high as standing feet still reach: the first step is too far
        while max(session.rig.reach_errors().values()) < link.core.REACH_TOLERANCE:
            height += 0.1
            cmds.setAttr("Body_01_ctrl.translateY", height)
        cmds.setAttr("Body_01_ctrl.translateY", height - 0.1)
        kept = [cmds.getAttr(a) for a in base + feet]
        held_by = []
        for _ in range(100):
            robot_walk.advance(1.0, 0, 0, 0.02)
            message = gait.decode_gait(json.dumps(robot_walk.message()))
            held_by += session.rig.follow(session.follower, message, 0.02)
            if held_by:
                break
            kept = [cmds.getAttr(a) for a in base + feet]
        check(
            "a leg that cannot reach stops the rig whole, and it waits for the next walk",
            held_by
            and kept == [cmds.getAttr(a) for a in base + feet]
            and not session.follower.following,
            held_by,
        )
        zero_body()

        # --- the same through the sockets and the panel
        zero_walk()
        pump(0.6)
        check("without a robot there is no gait to choose", not panel.gait_combo.isEnabled())
        walker = spawn("fake_gait.py", "--ahead", "1", "--wait", "3", "--walk", "2")
        joypad = spawn("fake_joypad.py")
        panel.joypad_check.click()
        until = time.monotonic() + 10
        while session.walk is None and time.monotonic() < until:
            pump(0.05)
        panel.refresh()
        check(
            "the panel shows the gait of the robot",
            panel.gait_combo.isEnabled()
            and panel.gait_combo.currentData() == "tripod"
            and "stands" in panel.walk_label.text(),
            panel.walk_label.text(),
        )
        panel.gait_combo.setCurrentIndex(2)
        panel.gait_combo.activated.emit(2)
        panel.speed_spin.setValue(150)
        pump(1.0)
        check(
            "the gait and the speed chosen in the panel reach the robot",
            session.walk.selected == "wave"
            and session.walk.speed == 1.5
            and panel.gait_combo.currentData() == "wave"
            and "Gait: wave" in events(),
            session.walk,
        )
        panel.speed_spin.setValue(100)
        while not session.walk.walking and time.monotonic() < until:
            pump(0.05)
        pump(1.0)
        panel.refresh()
        check(
            "the panel says that the robot walks",
            "The robot walks" == panel.walk_label.text(),
            panel.walk_label.text(),
        )
        picture("7_walk")
        pump(3.5)
        panel.refresh()
        shown = panel.place_label.text()
        check(
            "the rig walked with it, stands again, and the panel shows how far",
            session.place()[0] > 4
            and "X +%.1f" % session.place()[0] in shown
            and not session.follower.following
            and at_rest(),
            shown,
        )
        walked = [cmds.getAttr(a) for a in base]
        panel.start_button.click()
        check(
            "Set start here counts from here and moves nothing",
            "X +0.0 cm   Z +0.0 cm" in panel.place_label.text()
            and walked == [cmds.getAttr(a) for a in base]
            and "Start set at" in events(),
            panel.place_label.text(),
        )
        stop(walker)
        pump(0.8)
        panel.refresh()
        check(
            "a robot that goes silent is named",
            "stopped sending" in panel.walk_label.text(),
            panel.walk_label.text(),
        )
        walker = spawn("fake_gait.py", "--ahead", "1")  # walks from the start: not joined
        pump(2.5)
        panel.refresh()
        check(
            "the rig does not join a walk half way",
            walked == [cmds.getAttr(a) for a in base] and "Let go of L3" in panel.walk_label.text(),
            panel.walk_label.text(),
        )
        stop(walker)
        stop(joypad)
        check("walking leaves the undo queue empty", not cmds.undoInfo(q=True, undoName=True))
        panel.joypad_check.click()
        zero_walk()

        # --- rig -> robot, invented test mapping, simulated robot
        panel.robot_check.click()
        pump(2.0)
        stats = session.robot_stats
        check(
            "the rate is 20 poses per second",
            19.0 <= stats.mean_rate <= 21.0,
            "%.2f per second, longest gap %.0f ms" % (stats.mean_rate, stats.longest_gap * 1000),
        )
        first = robot_lines()
        check(
            "the robot receives all 18 joints",
            bool(first) and "(18 joints)" in first[0],
            first[0][:60] if first else "none",
        )
        check(
            "says it is sending to the simulated robot",
            "simulated robot" in panel.overall_box.text()
            and "PHYSICAL" not in panel.overall_box.text(),
            panel.overall_box.text(),
        )

        def intervals():
            with open(robot_log) as handle:
                return [line for line in handle.read().splitlines() if line.startswith("INTERVAL")]

        check("no update interval is asked for by default", intervals() == [], intervals())
        panel.interval_spin.setValue(20)
        pump(0.3)
        panel.interval_spin.setValue(0)
        pump(0.3)
        check(
            "the update interval reaches the robot while sending, and can be withdrawn",
            intervals() == ["INTERVAL: 20", "INTERVAL: the robot's own"],
            intervals(),
        )
        rows = [panel.angle_table.verticalHeaderItem(row).text() for row in range(6)]
        check(
            "the table uses the names of the rig",
            rows
            == ["L_Front_Leg", "L_Mid_Leg", "L_Back_Leg", "R_Front_Leg", "R_Mid_Leg", "R_Back_Leg"],
            rows,
        )
        shown = panel.angle_table.item(rows.index("L_Front_Leg"), 1).text()  # femur
        check(
            "the table shows the angle that is sent",
            shown == "%.1f" % session.pose[motor_of("L_Front_Leg", "femur")]
            and "sent" in panel.angle_label.text()
            and "not sent" not in panel.angle_label.text(),
            shown,
        )
        cmds.setAttr("L_Front_Leg_ik_tip_ctrl.translateY", 1.0)
        pump(0.6)
        new = robot_lines()[len(first) :]
        changed = sorted(m for m in link.core.MOTORS if any('"%s"' % m in line for line in new))
        check(
            "moving one leg changes only its motors",
            changed == [motor_of("L_Front_Leg", segment) for segment in ("femur", "tibia")],
            changed,
        )
        check(
            "the largest step is measured and named",
            stats.largest_step > 0
            and stats.largest_step_name in changed
            and "(L_Front_Leg_" in panel.stats_label.text(),
            panel.stats_label.text(),
        )
        # Read the scene itself, with every leg at a different height: at rest all angles
        # are 90 and a swapped row would go unnoticed.
        for number, leg in enumerate(rows):
            cmds.setAttr(leg + "_ik_tip_ctrl.translateY", 0.3 + 0.2 * number)
        pump(0.4)
        shown = {
            (leg, segment): panel.angle_table.item(row, col).text()
            for row, leg in enumerate(rows)
            for col, segment in enumerate(link.SEGMENTS)
        }
        truth = {
            key: "%.1f"
            % (
                90.0
                + cmds.getAttr(
                    "%s_%s_jnt.%s" % (key + ("rotateY" if key[1] == "coxa" else "rotateZ",))
                )
            )
            for key in shown
        }
        femurs = {value for key, value in shown.items() if key[1] == "femur"}
        check(
            "every angle sits beside its own joint",
            shown == truth and len(femurs) == 6,
            sorted(femurs),
        )
        picture("4_sending")
        for leg in rows:
            cmds.setAttr(leg + "_ik_tip_ctrl.translateY", 0.0)
        cmds.setAttr("L_Front_Leg_ik_tip_ctrl.translateY", 0.0)

        # --- both directions at once, as with the real joypad and robot
        joypad = spawn("fake_joypad.py", "--script", "demo")
        panel.joypad_check.click()
        before = stats.count
        while time.monotonic() - session.joypad_stats.last > 0.1:
            pump(0.05)
        pump(1.5)
        check(
            "both directions together: the chain is named and poses keep flowing",
            panel.overall_box.text().startswith("Joypad \u2192 rig \u2192 robot")
            and stats.count > before + 25,
            panel.overall_box.text(),
        )
        picture("5_both")
        panel.joypad_check.click()
        stop(joypad)

        # --- FS joints against the module joints, a chain the link never reads
        axis_of = {"coxa": "rotateY", "femur": "rotateZ", "tibia": "rotateZ"}

        def disagreement():
            pose = session.rig.read_pose(session.mapping)
            worst = (0.0, None)
            for motor in link.core.MOTORS:
                leg, segment = (
                    session.mapping[motor]["attribute"].split("_FS_jnt")[0].rsplit("_", 1)
                )
                module = cmds.getAttr("%s_%s_jnt.%s" % (leg, segment, axis_of[segment]))
                worst = max(worst, (abs(pose[motor] - 90.0 - module), motor), key=lambda w: w[0])
            return worst

        panel.robot_check.click()  # the sweep moves in jumps: do not stream it
        worst = []
        for x, y, turn in ((2, 1, 10), (-2, -1, -10), (1, 1, 5)):
            cmds.setAttr("Body_01_ctrl.translateX", x)
            cmds.setAttr("Body_01_ctrl.translateY", y)
            for channel in ("rotateX", "rotateY", "rotateZ"):
                cmds.setAttr("Body_01_ctrl." + channel, turn)
            worst.append(disagreement())
        for leg in rows:
            cmds.setAttr(leg + "_ik_fk_switch_ctrl.ik_fk_switch", 1)
        for coxa in range(-85, 86, 10):
            for femur, tibia in ((-80, 80), (-20, -85), (35, 5), (85, 40)):
                for leg in rows:
                    for segment, value in (("coxa", coxa), ("femur", femur), ("tibia", tibia)):
                        cmds.setAttr("%s_fk_%s_ctrl.%s" % (leg, segment, axis_of[segment]), value)
                worst.append(disagreement())
        check(
            "FS angles equal the module joints in %d IK and FK poses" % len(worst),
            max(worst)[0] < 0.01,
            "worst %.4f deg" % max(worst)[0],
        )
        for leg in rows:
            for segment, axis in axis_of.items():
                cmds.setAttr("%s_fk_%s_ctrl.%s" % (leg, segment, axis), 0.0)
            cmds.setAttr(leg + "_ik_fk_switch_ctrl.ik_fk_switch", 0)
        zero_body()
        panel.robot_check.click()
        pump(0.3)  # a pose has to go out, or the refusal below has none to hold
        check(
            "sending again after the sweep",
            session.robot_enabled and session.robot_stats.count > 0,
            panel.robot_box.text(),
        )

        # --- refusals: name the reason, stay off, keep it readable
        cmds.setAttr("L_Mid_Leg_ik_fk_switch_ctrl.ik_fk_switch", 1)
        cmds.setAttr("L_Mid_Leg_fk_femur_ctrl.rotateZ", 100.0)  # test mapping -> 190 deg
        pump(0.4)
        check(
            "an out-of-range joint is named, and the box stays ticked",
            panel.robot_check.isChecked()
            and session.robot_enabled
            and "L_Mid_Leg_femur_FS_jnt" in panel.robot_box.text()
            and "Holding the last pose: L_Mid_Leg_femur_FS_jnt" in panel.overall_box.text(),
            panel.overall_box.text(),
        )
        picture("6_held")
        held = session.robot_stats.held
        pump(0.4)
        check(
            "the last pose in range goes on being sent",
            session.robot_stats.held > held,
            "%d held" % session.robot_stats.held,
        )
        cmds.setAttr("L_Mid_Leg_fk_femur_ctrl.rotateZ", 0.0)
        pump(0.4)
        held, sent = session.robot_stats.held, session.robot_stats.count
        pump(0.4)
        check(
            "sending resumes by itself once the joint is back",
            session.robot_enabled
            and session.robot_stats.count > sent
            and session.robot_stats.held == held
            and "Sending" in panel.robot_box.text(),
            panel.robot_box.text(),
        )
        panel.robot_check.click()  # off, so that the next click is one made by hand
        check("and the box can still be unticked", not session.robot_enabled)
        panel.robot_check.click()
        cmds.currentUnit(angle="rad")
        pump(0.3)
        check(
            "a scene in radians is refused, not sent as degrees",
            not session.robot_enabled and "deg and cm" in panel.robot_box.text(),
            panel.robot_box.text(),
        )
        panel.robot_check.click()
        check("and it cannot be switched on", not session.robot_enabled)
        cmds.currentUnit(angle="deg")
        panel.robot_check.click()
        check(
            "it can be switched on again by hand",
            session.robot_enabled and "Sending" in panel.robot_box.text(),
        )
        panel.connect_button.click()
        check(
            "disconnecting switches everything off, and the earlier error is still listed",
            not session.robot_enabled
            and not session.timer.isActive()
            and not panel.robot_check.isChecked()
            and "L_Mid_Leg_femur_FS_jnt" in events()
            and "Disconnected" in events(),
        )

        # --- a newly opened scene switches both directions off
        panel.connect_button.click()
        panel.joypad_check.click()
        panel.robot_check.click()
        open_scene()
        pump(0.2)
        check(
            "opening a scene switches both directions off and says why",
            not session.robot_enabled
            and not session.joypad_enabled
            and "another scene" in panel.robot_box.text()
            and "another scene" in panel.joypad_box.text(),
        )

        # --- the real mapping must refuse
        panel.mapping_edit.setText(real_mapping)
        panel.robot_check.click()
        check(
            "the real, unmeasured mapping is refused",
            not session.robot_enabled
            and "18 joint(s)" in panel.robot_box.text()
            and "L_Front_Leg_coxa_FS_jnt" in panel.robot_box.text(),
            panel.robot_box.text()[:90],
        )

        # --- one panel, clean shutdown
        old = panel
        panel = new_panel()
        pump(0.2)
        check(
            "opening the panel twice leaves one, and the old one lets go of everything",
            panels() == [panel] and old._closed and not old.session.connected,
        )
        panel.connect_button.click()
        closing = panel.session
        panel.close()
        check(
            "closing the panel stops the timer and closes both sockets",
            panel._closed
            and not closing.connected
            and not closing.timer.isActive()
            and not panel._callbacks,
        )
        pump(0.2)
        check("no panel is left", not panels())
        with open(link.LOG_FILE, encoding="utf-8") as handle:
            text = handle.read()
        check(
            "the log file keeps what happened",
            "L_Mid_Leg_femur_FS_jnt: servo angle" in text and "largest step" in text,
        )
        check(
            "event loop stays quick (proxy, not the Maya window)",
            max(durations) < 0.1,
            "longest pass %.1f ms" % (max(durations) * 1000),
        )
        stop(robot)
    finally:
        for child in children:
            if child.poll() is None:
                child.kill()
    failed = [name for name, passed, _ in RESULTS if not passed]
    print(
        "SUMMARY %d passed, %d failed %s" % (len(RESULTS) - len(failed), len(failed), failed),
        flush=True,
    )
    maya.standalone.uninitialize()
    return 1 if failed else 0


if __name__ == "__main__":
    os._exit(main(sys.argv[1]))

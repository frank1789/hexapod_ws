# Maya side of the link: brief for Claude

Instructions for a Claude Code session running on the **MSI workstation**, where
Maya and the hexapod rig are. Nothing here runs on the Raspberry Pi.

**To start:** copy this file and `tools/hexapod_pose_sender.py` into an empty
folder on the MSI, open Claude Code there and write:

> Read `maya-claude-brief.md` and carry it out. Begin with phase 1 and stop at
> the end of it. The scene is `<full path to the .ma or .mb file>`.

Everything below is addressed to that Claude.

## Goal

```
PS3 joypad ─▶ Raspberry Pi ─▶ tcp 5557 ─▶ Maya rig ─▶ tcp 5556 ─▶ physical robot
```

The joypad moves the rig, and the rig drives the robot. Inspect the scene first,
then write the Maya script that joins the two halves.

The robot has 18 hobby servos: six legs, each with a coxa, a femur and a tibia.
They report no position, so Maya can only ever show the *commanded* pose.

**Current state (20 December 2026):** the robot and the joypad are both
disconnected. All the work in this brief happens in Maya, with simulated
stand-ins for both, so that the script is ready when the hardware is connected.
Do not ask the user to plug anything in.

## Rules

1. **Never send to the Raspberry Pi.** The robot is disconnected today, but once it
   is back a valid pose on port 5556 moves physical servos. Use `127.0.0.1` only.
   Connecting to any other address is the user's decision, taken after phase 3.
2. **Never save over the original scene.** Work on a copy, and do not rename,
   re-parent, re-orient or bake anything in the rig.
3. **Do not guess.** Report a name, axis or sign you could not establish as
   unknown. A wrong sign drives a leg into the body.
4. **Ask before installing** anything, `pyzmq` included, and before opening a
   Maya `commandPort`: it runs arbitrary code, so bind it to `127.0.0.1` only.
5. **Say what you ran** and what you did not. Maya code that only passed a syntax
   check is untested.

## Phase 1: inspect the scene (read-only)

Find the Maya version, its operating system and its `mayapy`. Copy the scene, then
write `inspect_rig.py` and run it on the copy with `mayapy`
(`maya.standalone.initialize()`). If standalone mode does not work, for example
because of licensing or a missing plug-in, give the user the script to run in
Maya's Script Editor instead.

Open the scene with script nodes disabled (`executeScriptNodes=False`), and list
any script nodes found.

Collect:

- **Environment:** Maya and Python versions, whether PySide2 or PySide6 is
  present, whether `import zmq` works, linear and angular units, up axis, frame
  rate, namespaces, references, missing plug-ins.
- **Joints:** full DAG path, parent, `rotate`, `jointOrient`, `rotateOrder`,
  rotation limits and whether they are enabled, world position, and incoming
  connections on every rotate channel.
- **Controls:** every animation control, with its keyable attributes, current
  values, limits, and which are locked, keyed or connected.
- **Rig logic:** IK handles with their solver and pole vectors, constraints, FK/IK
  switches, expressions, and any existing walk cycle.

Then match the rig to the 18 motor names, which are fixed:

```
L_coxaA L_femurA L_tibiaA   L_coxaB L_femurB L_tibiaB   L_coxaC L_femurC L_tibiaC
R_coxaA R_femurA R_tibiaA   R_coxaB R_femurB R_tibiaB   R_coxaC R_femurC R_tibiaC
```

`L` and `R` are the sides. Whether `A`, `B`, `C` mean front, middle and back is
**not confirmed**: ask. The robot's URDF uses names such as `L_front_coxa_jnt`,
`L_mid_femur_jnt` and `R_back_tibia_jnt`, which the rig may share.

For each joint, find the single axis that rotates when the leg moves. Test it by
moving the controls in the copy, and report any joint that rotates noticeably
about more than one axis: one servo cannot reproduce that.

**Deliver** `rig_report.json` with the raw data, and `rig_report.md` with a
summary, the 18-row mapping table and the list of unknowns.

**Stop here.** Show the summary and ask the user:

1. Are `A`, `B`, `C` front, middle and back?
2. Should the joypad move the body, make the robot walk, or move single legs?
3. Which controls should each stick, trigger and button drive? Propose a layout
   based on the controls you found.
4. May `pyzmq` be installed into Maya's Python, if it is missing?

## Phase 2: write the Maya script

Write `hexapod_maya_link.py` and `rig_mapping.json` once those are answered.

### Wire contract

**Rig to robot, port 5556. Exists today: do not change it.** Use `PoseSender` from
`hexapod_pose_sender.py`, passing `endpoint` explicitly. Check that `zmq` imports
*before* importing that module, because it raises `SystemExit` when `zmq` is
missing. The payload is:

```json
{"schema": 1, "seq": 42, "units": "deg", "joints": {"L_coxaA": 90.0}}
```

Angles are **servo degrees from 0 to 180**, not rig rotations. The receiver rejects
the whole message if any angle is outside that range.

**Joypad to rig, port 5557. Proposed: the Raspberry Pi side is not written yet.**
Keep the decoding in one function so that it is easy to change. Each message is the
complete state, so a lost one does no harm:

```json
{
  "schema": 1,
  "type": "joypad",
  "seq": 42,
  "sticks": {"L3": [0.0, 0.0], "R3": [0.0, 0.0]},
  "triggers": {"L2": 0.0, "R2": 0.0},
  "buttons": {"Cross": 0, "Circle": 0, "Triangle": 0, "Square": 0,
              "L1": 0, "R1": 0, "Select": 0, "Start": 0, "Playstation": 0,
              "Up": 0, "Down": 0, "Left": 0, "Right": 0}
}
```

Sticks are `[x, y]` from -1 to 1, with right as positive x; triggers are 0 to 1.
Treat the sign of y as unconfirmed and make it configurable. The Raspberry Pi
publishes and binds; Maya opens a `SUB` socket and connects, setting `CONFLATE` and
an empty subscription before connecting.

`Playstation` is reserved for **STOP** and `Start` for **arming** the robot. The
Raspberry Pi handles both itself: do not assign either to anything else.

### Mapping

`rig_mapping.json` holds one entry per motor:

```json
{"L_coxaA": {"attribute": "L_front_coxa_jnt.rotateZ", "sign": null,
             "rig_reference": null, "servo_reference": null}}
```

```
servo = servo_reference + sign * (rig - rig_reference)
```

`servo_reference` is the servo angle when the rig is at `rig_reference`. Both, and
`sign`, are measured on the robot, so leave them `null` until then. The robot's
rest pose is 45 for the four `coxaA` and `coxaC` motors and 90 for all the others,
but which rig pose that corresponds to is **unknown**.

### Behaviour

- **Panel** with the two addresses (both `127.0.0.1` by default), **Connect**,
  **Joypad → rig** and **Rig → robot**, plus the state of each link and the last
  error. Both toggles start off.
- **No worker threads.** Poll with a `QTimer` and non-blocking receives: `maya.cmds`
  is only safe on the main thread.
- **Joypad → rig:** apply a dead zone of 0.25, scale by elapsed time rather than by
  message count, and respect the control limits. Do not fill the undo queue. Stop
  moving the rig when no message has arrived for 0.5 s.
- **Rig → robot:** read the evaluated joint rotations, so IK is included, convert
  them and send all 18 at a steady 20 Hz, even when the rig is still: the Raspberry
  Pi will treat 0.5 s of silence as a fault and stop the robot. The robot currently needs about 0.9 s per
  pose, so it will lag behind the rig: this is expected.
- **Refuse, do not clamp.** If a mapping is incomplete, send nothing and name the joint
  in the panel. **An angle outside 0 to 180 does not switch Rig → robot off** (the owner's
  decision of 31 December 2026): keep sending the last pose that was in range, unchanged,
  or nothing if none went out since the box was ticked, name the joint, and resume by
  itself when the rig is back. Never clamp. See
  [the panel](../tools/maya/README.md#when-the-rig-goes-further-than-a-servo-can).
- **No automatic resume.** After any other error, a disconnection or a newly opened scene,
  **Rig → robot** switches off and stays off until the user enables it again.
- **Clean shutdown:** closing the panel stops the timer and closes both sockets, and
  running the script twice leaves only one panel.
- Support the PySide version found in phase 1. Keep decoding and angle conversion
  free of `maya` imports so they can be tested without Maya.

## Phase 3: test on this machine only

Write `fake_joypad.py`, which publishes the joypad contract on `127.0.0.1:5557`,
and `fake_robot.py`, which binds `127.0.0.1:5556`, validates poses and prints them.
For this test use a separate `rig_mapping.test.json` with invented values, clearly
marked as unfit for the robot.

- [ ] Unit tests for decoding and conversion pass, including malformed messages,
      unknown schema, `NaN`, a `null` mapping and angles outside 0 to 180
- [ ] Moving the fake stick moves the expected control, and centring it stops it
- [ ] Stopping `fake_joypad.py` stops the rig within about 0.5 s
- [ ] Moving the rig changes the right motor names in `fake_robot.py`
- [ ] An out-of-range joint is named in the panel, the last pose in range goes on being sent, and
      sending resumes by itself
- [ ] With the real, still incomplete mapping, **Rig → robot** refuses to start
- [ ] Closing and reopening the panel leaves no timer or socket behind
- [ ] Maya stays responsive while both links run

Tests that need the Maya window may need the user: give them exact steps and
record what they saw.

## What to bring back

`rig_report.md`, `rig_report.json`, `hexapod_maya_link.py`, `rig_mapping.json`, both
fake programs, the unit tests, and the checklist above with the real result of each
line. Do not include the Maya scene unless the user agrees.

The next steps belong to the Raspberry Pi side: publishing the joypad on 5557,
arming and stopping the robot, both now done, and measuring the mapping with the robot
supported off the ground.

# The Maya panel

A window for Maya 2025 or 2026 that links the rig to the robot in both directions:

| Direction | What it does |
| --- | --- |
| Joypad → rig | the joypad moves the body of the rig, and the rig walks as the Raspberry Pi says |
| Rig → robot | the 18 leg angles of the rig go to the bridge on port 5556, 20 times a second |

Both start switched off, and an error switches a direction off until somebody ticks
its box again. The message formats are in
[The ZeroMQ bridge](../../doc/zeromq-bridge.md).

> **The mapping of the real robot is not measured yet.** `rig_mapping.json` holds no
> values, so the panel refuses to send to the robot until
> [the 18 joints are measured](#measure-the-mapping). `rig_mapping.test.json` holds
> invented values and works with this machine only.

## Install

1. Copy the files of this folder **and** [`hexapod_pose_sender.py`](../hexapod_pose_sender.py)
   into `hexapod_maya_link` in the Windows home folder.
2. Install `pyzmq` into Maya's own Python: `mayapy -m pip install pyzmq`.
3. In Maya, open a **copy** of the scene and run this in the Script Editor (Python):

   ```python
   import os
   panel = os.path.expandvars(r"%USERPROFILE%\hexapod_maya_link\reload_panel.py")
   exec(open(panel, encoding="utf-8").read())
   ```

The same lines reload the panel after its files change.

## Set the addresses

The panel starts with the addresses of this machine. To start with those of the Raspberry
Pi, create `link_local.json` next to the panel:

```json
{"joypad": "tcp://raspberrypi.local:5557", "robot": "tcp://raspberrypi.local:5556"}
```

Either name can be left out. A mistake in the file is shown under **What happened**, and
the panel then uses the addresses of this machine. Git ignores the file, so updating the
panel does not change it. The panel never connects by itself.

## Try it without the robot

Start the simulators with `mayapy`, press **Connect** in the panel and tick a box:

```sh
mayapy fake_robot.py --changes
mayapy fake_joypad.py --script demo
mayapy fake_gait.py --ahead 1 --wait 20 --walk 5
```

What happened, with the rate, the longest gap and the largest step of each run, is
written to `hexapod_link.log`.

## Which mapping it uses

The panel picks the mapping from the robot address, and changes it with the address:

| Robot address | Mapping | Values |
| --- | --- | --- |
| this machine | `rig_mapping.test.json` | invented, for the simulator |
| any other | `rig_mapping.json` | measured on the robot |

A file chosen by hand is left alone, and the test mapping is still refused for another
machine. Choosing it there would turn invented signs and offsets into real movements.

## Measure the mapping

`calibrate_mapping.py` moves one joint at a time, by at most 5° a step, and writes what it
measures into `rig_mapping.json`. **It moves the robot**: support the body with the legs
clear of the ground, and keep the joypad in hand.

```sh
python calibrate_mapping.py --endpoint tcp://raspberrypi.local:5556
```

It needs `pyzmq` and [`homing.lua`](../../src/hexapod_servomotor/config/homing.lua). Away
from a copy of the repository, put that file next to the script or give its path with
`--homing`. For each joint:

1. Bring the leg to the shape of the rig at rest, by typing degrees. `ok` accepts.
2. The joint moves a little. Say whether it went the way the question describes.

The values are saved after every joint, and the previous file is kept as `.bak`. Use
`--motor L_femurA` to measure one again. Then copy `rig_mapping.json` next to the panel.

## Change the update speed of the robot

**Robot update interval**, in box 3, sets the time between two motors, also while sending. At
"the robot's own" the panel asks for nothing. The robot does not go below the limit set on
the Raspberry Pi: see [the update speed](../../doc/servos.md#the-update-speed).

## What the joypad does

| Input | Effect on the rig |
| --- | --- |
| L3 up, down | walks forward, backward |
| L3 left, right | turns left, right. With up or down it walks along a curve |
| Square, Circle | walks sideways, to the left, to the right, without turning |
| Arrows | move the body over feet that stay put, up to 3 cm each way |
| R2, L2 | raise, lower the body: up to 5 cm above the resting height and 6 cm below it |
| L1, R1 | twist the body to the left, right |
| R3 | tilts the body |
| Select | recentres the body. It does not move the robot back to its start |
| L3 pressed in | goes to the next gait |
| Triangle | [brings the walk to rest](../../doc/gait.md#back-to-the-rest-pose), and recentres the body as Select does |

Playstation (stop), Start (arming), Triangle and everything that walks belong to the Raspberry Pi. The
rest can be changed in `link_config.json`. Cross and R3 pressed in are free.

Triangle does two things in two places: the Raspberry Pi brings the feet of the walk to rest, which the rig
follows, and the panel recentres the body of the rig, only with **Joypad → rig** ticked.
*Not tried in Maya yet.*

**The Raspberry Pi moves a body of its own by the same controls**, but for the arrows, for the
[robot that walks without Maya](../../doc/gait.md#the-body). The panel neither reads nor sets it. Its speeds and limits
are in [`gait.yaml`](../../src/hexapod_gait/config/gait.yaml): a change to the last four lines of `Body_01_ctrl` in `link_config.json`, to
`dead_zone` or to `stick_curve` belongs there too, and a test of `hexapod_gait` fails until it is made.

## Walk

The Raspberry Pi decides how the robot walks, in [`hexapod_gait`](../../doc/gait.md), and the
rig follows. It moves `Base_main_secondary_ctrl`, which carries the whole robot through the
world, and the six `<leg>_ik_tip_ctrl`, so that a foot on the ground does not slide. The
directions are those of the robot: after a turn, forward is where it now faces.

- **Gait**, in box 2, is tripod, ripple or wave. **L3 pressed in goes to the next one**, and
  the box follows. While walking, the feet in the air come down before it changes.
- **Rig speed** makes the steps quicker or slower, not longer. At 100% the tripod does 20 cm/s,
  the ripple, which is the default, 15 and the wave 6. The lengths are in
  [`gait.yaml`](../../src/hexapod_gait/config/gait.yaml), on the Raspberry Pi.
- **Step** and **Lift** ask the robot for steps of another length and height, within the range it
  gives. A new length counts once the feet in the air are down. They are off with a robot that says
  no step. *Not tried in Maya yet.*
- **Letting go**, or a joypad that falls silent, puts every foot down at rest. The robot
  stops within 0.4 s, and the feet follow in turn: up to 2.5 s in the wave.
- **The rig joins a walk only at its beginning.** If the box is ticked while the robot walks,
  or a leg could not reach, let go of L3: it follows from the next walk.
- **With the body raised more than about 4 cm**, or raised and pushed to a side, a leg may not
  reach a step. That is worked out from the lengths of the leg, not played on the rig.
  The panel names it and the rig stops: press Select to recentre the body.
- **The walk of the robot can stand still too**, in the middle of a step, when a leg of the robot does not reach with the robot's own body
  where the joypad put it: [it freezes](../../doc/gait.md#when-the-walk-freezes). The rig then waits with it, and the panel does not say why.
- **A leg in FK cannot walk.** The panel names it and stops.
- **A foot moved by hand** goes back to rest as the robot walks.

The walk arrives on the port after the joypad's, 5558, and the panel asks for a gait or a step on
the next, 5559. Without a Raspberry Pi that sends it, the rest of the panel works and the rig
does not walk.

### Where the robot is

Box 2 shows where `Base_main_FS_jnt` is in the world, seen from the start: X, Z, and the
heading, positive to the left. The start is the origin of the scene until **Set start here**
moves it. It is not saved: opening the panel or another scene goes back to the origin.

**This place is counted from the steps, not measured.** A robot that slips is somewhere
else. `Base_main_ctrl`, the parent of the control the walk moves, is left free for the
correction that sensors will give one day.

### The robot cannot follow this walk yet

At 100% the joints of the rig turn at up to about 400°/s in a straight line and 500°/s sideways. The
robot stops at 30°/s and takes 0.9 s to update its 18 servos, while a step lasts 0.33 s: its feet would not
leave the ground in time. Before the first walk, see [the tasks](../../TODO.md#walking).

### Beside a robot that walks by itself

With `HEXAPOD_WALK_FROM_GAIT=true` on the Raspberry Pi the armed robot
[follows the walk itself](../../doc/zeromq-bridge.md#two-sources-of-poses) while the panel sends nothing. Tick **Rig → robot** and
it follows the rig after half a second, **without a new arm**; untick it and it goes on with the walk instead of stopping. Both
changes are a jump in the pose, so bring the rig near the pose of the robot first. That goes for the body as well: press Select,
which recentres both.

## How the sticks set the speed

**Rig speed**, in box 2, sets how fast the joypad moves the rig, from 5% to 200%, also while
it is moving. 100% is the `rate` of each control in `link_config.json`. The panel starts at
100% each time it opens.

How far a stick leans multiplies that speed.

| Stick leans | Multiplier |
| --- | --- |
| up to 25% | 0, the dead zone |
| 30% | 0.004 |
| 50% | 0.11 |
| 62.5% | 0.25 |
| 75% | 0.44 |
| 100% | 1 |

`stick_curve` in the same file changes the shape: 1 makes the speed grow evenly, and higher
values, up to 5, keep it lower near the centre. Connect again after a change. The triggers
and the buttons are not affected.

This is the speed of the **rig**. The robot follows the rig within
[limits of its own](../../doc/servos.md#the-update-speed), so it can be slower.

## How it uses the rig

- **Reads the `_FS_jnt` joints**, such as `L_Front_Leg_femur_FS_jnt`. The angle comes from
  the joint's matrix: the rotate channels of the middle coxae rest at ±90° and may jump
  by 180° for the same pose.
- **Writes controls only** (`_ctrl`), never joints. The settings are in `link_config.json`.
- **Shows the names of the rig.** Messages to the robot keep the motor names.

The rig faces -X and its left legs have front and back swapped. A, B and C are the
front, middle and back legs according to the owner of the robot (20 December 2026):

| Motors | Leg in the rig | Position on the robot |
| --- | --- | --- |
| `L_…A` | `L_Back_Leg` | front left |
| `L_…B` | `L_Mid_Leg` | middle left |
| `L_…C` | `L_Front_Leg` | back left |
| `R_…A` | `R_Front_Leg` | front right |
| `R_…B` | `R_Mid_Leg` | middle right |
| `R_…C` | `R_Back_Leg` | back right |

The table of angles follows the rig from the moment the panel opens. Above it, the panel
says which angles they are: those of the joints in the rig, or, while it is sending, those
of the servos. The two have different zeros.

## Files

| File | Contents |
| --- | --- |
| `hexapod_maya_link.py` | the PySide6 window |
| `hexapod_link_status.py` | what the window says |
| `hexapod_link_session.py` | sockets and timer |
| `hexapod_rig.py` | everything read from or written to the scene |
| `hexapod_link_core.py` | decoding, checks and angle conversion, without Maya |
| `hexapod_link_gait.py` | follows the walk of the robot, without Maya |
| `fake_joypad.py`, `fake_gait.py`, `fake_robot.py` | the simulators, on this machine only |
| `calibrate_mapping.py` | measures `rig_mapping.json` on the robot |
| `make_mappings.py` | writes both mapping files. **It overwrites measured values** |

## Tests

The unit tests need only Python 3.11 or later:

```sh
cd tools/maya
python3 -m unittest test_hexapod_link_core test_hexapod_link_status test_calibrate_mapping test_hexapod_link_gait
```

`integration_test.py` presses the buttons of the real panel in Maya without a window,
against a copy of the scene, which is not in this repository. It uses ports 5656 to
5659, so an open Maya is not disturbed. Standalone Maya needs an empty profile:

```bat
set MAYA_APP_DIR=%TEMP%\maya_clean
set MAYA_SKIP_USERSETUP_PY=1
set PYTHONIOENCODING=utf-8
mayapy integration_test.py path\to\scene_copy.ma
```

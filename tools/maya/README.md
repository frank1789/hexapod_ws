# The Maya panel

A window for Maya 2025 or 2026 that links the rig to the robot in both directions:

| Direction | What it does |
| --- | --- |
| Joypad → rig | the joypad moves the body of the rig, and the rig walks as the Raspberry Pi says |
| Rig → robot | the 18 leg angles of the rig go to the bridge on port 5556, 20 times a second |

Both start switched off, and an error switches a direction off until somebody ticks
its box again. **A rig that goes further than a servo can is not such an error**:
[the panel holds the last pose](#when-the-rig-goes-further-than-a-servo-can). The message formats are in
[The ZeroMQ bridge](../../doc/zeromq-bridge.md).

> **The mapping of the real robot is not measured yet.** `rig_mapping.json` holds no
> values, so the panel refuses to send to a robot with servos until
> [the 18 joints are measured](#measure-the-mapping). While a robot says that it has none, a
> [worked-out mapping](#the-worked-out-mapping) moves the 3D robot of its dashboard.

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

The same lines reload the panel after its files change: every module of the panel is loaded
again, the sender of the poses included. Maya need not be restarted.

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
mayapy fake_joypad.py --tilt 5 0 --press Select --press-after 5   # Select goes down after 5 s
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
| any other, `rig_mapping.json` not complete, **the robot says it has no servos** | `rig_mapping.worked_out.json` | worked out, not measured |

A file chosen by hand is left alone, and the test mapping is still refused for another
machine. Choosing it there would turn invented signs and offsets into real movements.
**A complete `rig_mapping.json` always wins over the worked-out one**, also if that one is chosen by
hand. The two are never mixed: one joint without a measure, and the whole file waits.

### The worked-out mapping

It makes a pose of the rig look the same on the 3D robot of the dashboard, before anything is
measured. The panel uses it only while the robot says, in the messages of
[the walk](../../doc/zeromq-bridge.md#whether-the-robot-has-servos), that it was started without a servo node,
`HEXAPOD_WITH_SERVOS=false`. It refuses, and says why, when:

- the robot has a servo node, or had one since its bridge started, ready or not;
- the robot is not sure, as in its first five seconds, or is from before this and does not say;
- the last word is older than half a second, or none came. `hexapod_gait` has to run;
- the joypad address and the robot address do not name the same machine in the same way.

**If a servo node appears while the panel is sending, it stops as soon as the robot says so.** The bridge refuses these
poses by itself as well, once it has found the node: [until then they go through](../../doc/zeromq-bridge.md#whether-the-robot-has-servos).
**Do not arm while the servo node is starting.**

> **It proves nothing about the real robot.** Its signs come from the table that also draws the 3D
> robot, so a sign that is wrong there cancels out and looks right.

The legs are found by where they stand on the body, as [everywhere in the panel](#which-leg-is-which).

`make_worked_out_mapping.py` writes the file. It lists at its top the four files it reads: the
exported model, the URDF, `joint_map.cc` and `joints.yaml`. Run it again after a change to one of them; a
test fails until then.

*Not tried in Maya yet.*

## When the rig goes further than a servo can

The rig lets some joints bend further than the servos turn, 0° to 180°. **Rig → robot** then stays
ticked, and no angle is ever cut to the limit:

- the panel goes on sending **the last pose that was in range**, unchanged, at the same pace, so the robot
  holds still and does not fall back to [its own walk](#beside-a-robot-that-walks-by-itself);
- **to see which joint**: the line at the top of the panel, which stays in view while the rest scrolls, names the
  first one, counts the others and says that the last pose still goes to the robot. The box of **Rig → robot** names
  each joint with the degrees it is past the limit, and its cell in the table of angles is red. **What happened**
  gets one line when it begins, with the servo angle, and one when it ends;
- **when the rig is back in range it sends that pose at once**, however far from the held one. Nothing is
  interpolated: the 3D robot of the dashboard may step there, and the real robot goes there at
  [the speed of its servo node](../../doc/servos.md#the-update-speed);
- **if the first pose after ticking is out of range, nothing is sent** and the box says `Nothing sent`. **Unticking
  and ticking again while out of range drops the held pose**: after half a second without poses the bridge
  [follows the walk](../../doc/zeromq-bridge.md#two-sources-of-poses) again, or stops the robot if there is none;
- the line of statistics says how many of the poses sent were held ones. They do not count as steps of the rig.

Only this holds. Anything else still switches the box off with its reason: a joint missing from the scene, a
mapping that cannot be used, a servo node in doubt, a socket error, another scene.
`calibrate_mapping.py` does not use this: it still refuses a step that would leave 0° to 180°.

*Not tried in Maya yet.*

## Measure the mapping

`calibrate_mapping.py` moves one joint at a time, by at most 5° a step, and writes what it
measures into `rig_mapping.json`. **It moves the robot**: support the body with the legs
clear of the ground, and keep the joypad in hand.

```sh
python calibrate_mapping.py --endpoint tcp://raspberrypi.local:5556
```

**It measures only a robot that says it has servos**, on [the port of the walk](../../doc/zeromq-bridge.md#whether-the-robot-has-servos),
two after the one of `--endpoint`. It asks before the first pose, before each joint and before each value it records, with or
without `--from-worked-out`. If the robot says `absent` or `unknown`, says nothing, or is from before that word, it records nothing and says
what to do. The reason: with the servos off the 3D robot of the dashboard would agree with every proposal, since the same table
draws it, and unmeasured signs would then pass for measured ones.

**Watch the real leg, never the 3D robot.** The robot knows whether its servo node runs, not whether the servos have power or are plugged in.

It needs `pyzmq` and [`homing.lua`](../../src/hexapod_servomotor/config/homing.lua). Away
from a copy of the repository, put that file next to the script or give its path with
`--homing`. For each joint:

1. Bring the leg to the shape of the rig at rest, by typing degrees. `ok` accepts.
2. The joint moves a little. Say whether it went the way the question describes.

The values are saved after every joint, and the previous file is kept as `.bak`. Use
`--motor L_femurA` to measure one again. Then copy `rig_mapping.json` next to the panel.

**`--from-worked-out` makes it shorter.** It shows for each joint the angle and the direction of the
worked-out mapping, as proposals. `to` moves one step of at most 5° towards that angle, and any
number still works. Accept with `ok` the angle you see to be right, not the proposed one, and say which way
the joint went: if that is not the proposed way it asks once more, and then what you saw counts. Nothing is saved without both
answers.

## The first time with the servos on

- [ ] Settle which end of the robot is the front, and so whether the motors of [the table](#which-leg-is-which)
      are at the end it takes: [the tasks](../../TODO.md#maya-link)
- [ ] The body on a support, every leg clear of the ground and of the others, the power within reach
- [ ] The joypad in hand and tried: `playstation` [stops](../../doc/zeromq-bridge.md#arming-and-stopping),
      and a stopped robot holds its last angles. Losing the joypad does not stop it
- [ ] Start with `HEXAPOD_WITH_SERVOS=true`. The panel now refuses the worked-out mapping: that is right
- [ ] Look at the corner coxae first. `homing.lua` rests `coxaA` and `coxaC` at 45°, the worked-out mapping
      proposes 90°, and [nobody knows yet which is the shape of the rig at rest](../../TODO.md#walking). Go there in small steps and trust your eyes
- [ ] Measure all 18 with `calibrate_mapping.py --from-worked-out`, then copy `rig_mapping.json` next to the panel
- [ ] Bring the rig near the pose of the robot before arming: it goes to the pose of that moment
- [ ] Move the rig slowly. The servo node turns no joint faster than 30°/s, unless
      [its limit](../../doc/servos.md#the-update-speed) was changed, so the robot lags behind a quick rig
- [ ] Only then lower it to the ground. It [cannot follow the walk yet](#the-robot-cannot-follow-this-walk-yet)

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
| Select | makes the body [follow the tilt of the joypad](#the-tilt-of-the-joypad); a second press ends it. It recentres nothing |
| L3 pressed in | goes to the next gait |
| Triangle | [brings the walk to rest](../../doc/gait.md#back-to-the-rest-pose), and recentres the body. It does not move the robot back to its start |

Playstation (stop), Start (arming), Triangle and everything that walks belong to the Raspberry Pi. The
rest can be changed in `link_config.json`. Cross and R3 pressed in are free.

Triangle does two things in two places: the Raspberry Pi brings the feet of the walk to rest, which the rig
follows, and the panel recentres the body of the rig, only with **Joypad → rig** ticked.
*Not tried in Maya yet.*

**The Raspberry Pi moves a body of its own by the same controls**, the arrows among them, for the
[robot that walks without Maya](../../doc/gait.md#the-body). The panel neither reads nor sets it, so a control counts once on the rig and once on the robot. Its speeds and limits
are in [`gait.yaml`](../../src/hexapod_gait/config/gait.yaml): a change to any line of `Body_01_ctrl` in `link_config.json`, to
its `tilt`, to `dead_zone` or to `stick_curve` belongs there too, and a test of `hexapod_gait` fails until it is made.

### The tilt of the joypad

A press of Select, and the body of the rig leans as the joypad is held, by its motion sensor: left side up, far side down, as
[the body of the robot does](../../doc/gait.md#the-tilt-of-the-joypad). A second press, and it goes back to where R3 had it.

- **The rules are those of the robot**: 45°/s times **Rig speed**, up to 10° each way, and never a jump. R3 tilts nothing meanwhile; the arrows, the height
  and the yaw go on. Where a leg does not reach with both tilts, one of them goes on alone.
- **It ends** at a second press, at Triangle, which also recentres, at Playstation, and when the motion sensor or the joypad falls silent.
  Only a new press brings it back. With a silent joypad the body still goes back to where it was, and nothing else moves. **If a leg holds it
  for a second in all it stays where it is**, and box 2 says so: it does not move later by itself.
- **Unticking the box ends it too, and leaves the rig leaning as it is**: nothing moves it then. Triangle levels it once the box is ticked again.
- **Box 2 says which it is**: following, with the two angles, off, not known, or not there. Not there is a Raspberry Pi with software from
  before 2 January 2027; everything else works with it.
- **While the rig is sent to the robot, the robot leans with the joypad in your hand**, also when it is put down or handed on. One that
  lies still [may stay followed](../../doc/gait.md#the-tilt-of-the-joypad): press Select again before letting go of it.
- **Nobody has checked which way it leans with a real joypad.** If the rig leans the wrong way the robot does too: correct
  [the sign on the Raspberry Pi](../../doc/gait.md#the-tilt-of-the-joypad), not here.

It needs the `link_config.json` that comes with this panel. One with `reset_button`, from before, is refused. *Not tried in Maya yet.*

## Walk

The Raspberry Pi decides how the robot walks, in [`hexapod_gait`](../../doc/gait.md), and the
rig follows. It moves `Base_main_secondary_ctrl`, which carries the whole robot through the
world, and the six `<leg>_ik_tip_ctrl`, so that a foot on the ground does not slide. Each foot goes to
[the leg that stands in its place](#which-leg-is-which). The
directions are those of the robot: after a turn, forward is where it now faces.

- **Gait**, in box 2, is tripod, ripple or wave. **L3 pressed in goes to the next one**, and
  the box follows. While walking, the feet in the air come down before it changes.
- **Rig speed** makes the steps quicker or slower, not longer. At 100% the tripod does 20 cm/s,
  the ripple, which is the default, 15 and the wave 6. The lengths are in
  [`gait.yaml`](../../src/hexapod_gait/config/gait.yaml), on the Raspberry Pi.
- **Step** and **Lift** ask the robot for steps of another length and height, within the range it
  gives. Both count from the next foot that lifts. They are off with a robot that says
  no step. *Not tried in Maya yet.*
- **Letting go**, or a joypad that falls silent, puts every foot down at rest. The robot
  stops within 0.4 s, and the feet follow in turn: up to 2.5 s in the wave.
- **The rig joins a walk only at its beginning.** If the box is ticked while the robot walks,
  or a leg could not reach, let go of L3: it follows from the next walk.
- **With the body raised more than about 4 cm**, or raised and pushed to a side, a leg may not
  reach a step. That is worked out from the lengths of the leg, not played on the rig.
  The panel names it and the rig stops: let go of L3, or press Triangle, which recentres the body and brings the walk to rest.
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
changes are a jump in the pose, so bring the rig near the pose of the robot first. That goes for the body as well: press Triangle,
which recentres both.

**Select reaches both, and each has its own switch.** While the robot follows its own walk, armed, one press makes its body and that of the rig follow
the tilt of the joypad. While it follows the rig Select does nothing on the robot itself, which leans because the rig does. Not armed, or with the box unticked, only one of the two hears the press, and the
next one then turns one on and the other off: Triangle ends both.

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

### Which leg is which

**A leg is found by where its coxa stands on the body, not by its name**, for the walk and for every mapping alike.
Ahead is +X, as in the walk and in the 3D robot, and the left is -Z. The rig in use since 29 December 2026 names each leg by that place:

| Motors | Place, +X ahead | Leg in the rig | The same leg in the scene before |
| --- | --- | --- | --- |
| `L_…A` | front left | `L_Front_Leg` | `R_Back_Leg` |
| `L_…B` | middle left | `L_Mid_Leg` | `R_Mid_Leg` |
| `L_…C` | back left | `L_Back_Leg` | `R_Front_Leg` |
| `R_…A` | front right | `R_Front_Leg` | `L_Front_Leg` |
| `R_…B` | middle right | `R_Mid_Leg` | `L_Mid_Leg` |
| `R_…C` | back right | `R_Back_Leg` | `L_Back_Leg` |

- **Both scenes work.** Any other pairing of names and places is refused, by both directions, and the panel lists what it found. The
  six places look the same after half a turn and in a mirror, so the names are what gives a turned rig away.
- **A mapping file has to say where its legs stand** (`place`). One from before this is refused, by the panel and by
  `calibrate_mapping.py`: take the files that come with the panel.
- **Which motors the real robot has at the end it walks to is not settled.** A, B and C are the front, middle and back legs by the word of
  the owner (20 December 2026), and nobody has checked it on the robot. The table takes that front to be +X; until 30 December 2026 it
  was half a turn from this: front with back **and** left with right. [Settle it](../../TODO.md#maya-link) before measuring.
- **If the motors A turn out to be at the other end, change both**: `L_…A` to the back right, `R_…A` to the back left, and so on.
  Swapping only A and C in `make_mappings.py` would mirror the robot, and the panel would not refuse it.

*Not tried in Maya yet.*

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
| `make_worked_out_mapping.py` | writes `rig_mapping.worked_out.json`, from the repository only |
| `make_mappings.py` | writes the other two mapping files. **It overwrites measured values** |

## Tests

The unit tests need Python 3.11 or later and `pyzmq`, but not Maya:

```sh
cd tools/maya
python3 -m unittest test_hexapod_link_core test_hexapod_link_status test_calibrate_mapping test_hexapod_link_gait \
    test_make_worked_out_mapping test_hexapod_link_session test_hexapod_rig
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

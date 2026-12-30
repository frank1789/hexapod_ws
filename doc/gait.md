# How the robot walks

`hexapod_gait` turns the joypad into steps: where the base goes, where each of the six
feet is, and how far the body is moved over them. The Maya rig follows the steps, and the robot follows the rig. With one switch, off by default, the
robot [follows the walk without Maya](#without-maya).

```mermaid
flowchart LR
  J["joypad/state"] --> G["hexapod_gait"]
  S["gait/settings"] --> G
  G -->|"gait/state"| B["hexapod_bridge"]
  B -->|"port 5558"| M["Maya rig"]
  G -->|"gait/state"| K["hexapod_model<br/>inverse kinematics"]
  K -->|"gait/joint_angles,<br/>only with walk_from_gait"| B
  M -->|"poses, port 5556"| B
  B -->|"joint_command, once armed"| R["servos, and the 3D robot<br/>of the dashboard"]
```

## Controls

| Input | Effect |
|---|---|
| L3 forward, back | walks. How far it leans sets the speed |
| L3 left, right | turns. Together with forward it walks along a curve |
| Square, Circle | walks sideways, to the left, to the right |
| L3 pressed in | goes to the next gait: ripple, wave, tripod, ripple. It starts with ripple |
| R2, L2 | raise, lower [the body](#the-body), its feet staying where they are |
| L1, R1 | twist the body to the left, to the right |
| R3 | tilts the body |
| Select | recentres the body |
| Triangle | [brings the walk back to its rest pose](#back-to-the-rest-pose), and recentres the body |

## The body

R2, L2, L1, R1 and R3 move the body over its feet, standing and walking, as they do in the Maya panel. A move goes on for as
long as the control is held, is kept when it is let go, and Select or Triangle takes it back at once.

| Move | Control | Speed, all the way | From its rest | Field of `gait/state` |
|---|---|---|---|---|
| height | R2 up, L2 down | 9 cm/s | 6 cm down to 5 cm up | `body_z` |
| yaw | L1 to the left, R1 to the right | 60°/s | 15° each way | `body_yaw`, positive to the left |
| tilt, front and back | R3 `y`: positive lifts the front | 45°/s | 10° each way | `body_pitch`, positive with the front **down** |
| tilt, side to side | R3 `x`: positive lifts the right side | 45°/s | 10° each way | `body_roll`, positive with the left side up |

- **The numbers are in `gait.yaml`.** The panel has a copy in `link_config.json`, since it runs without this workspace;
  `test_panel_agrees` fails when the two differ. R3 has the dead zone and the curve of L3, the triggers
  count evenly, and the speed of the steps multiplies that of the body, as **Rig speed** does in the panel.
- **How the axes of the rig became those of the walk.** The walk goes along +X of the rig with its left on -Z, so rotateX is the
  roll, rotateY the yaw, and rotateZ the pitch the other way round. The body turns as Maya turns
  `Body_01_ctrl`: first rotateX, then rotateY, then rotateZ, about a point 0.8 cm below the hips,
  `Body.pivot_z` in `legs.lua`. That point is where the exported rig has the joint of the body; the order is
  Maya's own unless the control was given another. **Neither was read from the control itself, and nobody has checked any
  direction by eye or on the robot.**
- **The arrows do not move it.** They push the body to a side in the panel alone.

### Where the body stops

Before a leg cannot reach. A move that a leg could not follow is left out whole, with the others of that moment, and the
log says so: the angles are never clamped. **The limits above are wider than what the legs reach**, and a walk needs more room
than standing. In cm below and above the rest, by the lengths in `legs.lua`, the last column being what the check of the panel would allow:

| Body | Standing | Walking, step of 10 x 3 cm | Walking, 10 x 5 cm | As the panel checks, ahead in ripple, 10 x 3 cm |
|---|---|---|---|---|
| level | -6.0 to +5.0 | -5.0 to +2.9 | -3.0 to +3.1 | -6.0 to +5.0 |
| 10° to the front or back | -6.0 to +4.9 | -2.9 to +1.0 | -0.9 to +1.2 | -4.9 to +2.9 |
| 10° to a side | -6.0 to +4.8 | -3.1 to +0.9 | -1.1 to +1.1 | -4.5 to +3.7 |
| 15° of yaw | -6.0 to +5.0 | -5.0 to +0.9 | -3.0 to +1.1 | -6.0 to +4.2 |
| both tilts, 5° each | -6.0 to +5.0 | -3.3 to +1.2 | -1.3 to +1.4 | -4.7 to +3.3 |
| both tilts, 10° each | -6.0 to +3.4 | -1.6 to -0.6 | never | -2.6 to +1.5 |
| both tilts and the yaw, all the way | -6.0 to +2.4 | never | never | -2.6 to +0.5 |

**Walking, the body does less than in Maya, and that is the price of not stopping.** The panel looks at the pose of the moment
only: it lets the body go further, and when a foot then comes to a place out of reach the rig stops in the middle of the step and names the
leg. The robot would lose its pose there, and after half a second it would have to be armed again. So here every place of
**the step in use** has to be within reach, in every direction and every gait, before the body goes there:

- Of the places where the body can stand, spread evenly over the limits, **70 % are too far for a walk with the step from the factory**.
  By the check of the panel it is 32 % ahead in the ripple, and 52 % for a body that has to do for every direction and gait in turn.
- **A smaller step gives the body more room**: of 4 x 2 cm, 25 % are too far.
- The gait does not count: with the ripple alone it would be 66 % instead of 70, and then L3 pressed in would have to wait for the body too.

These numbers are worked out with the legs of the model, the last column too. None was measured on the rig or on the robot.

**What does not fit waits, and the dashboard says so**, in [the lines of text](dashboard.md#the-lines-of-text) over the picture:

| Asked for, with the body too far out | What happens | Line | Field of `gait/state` |
|---|---|---|---|
| a walk | the robot stands | `BODY TOO FAR TO WALK` | `walk_waits_for_body` |
| [a longer or higher step](#another-step-while-it-runs) | the old one stays | `STEP WAITS FOR THE BODY` | `step_waits_for_body` |

Bring the body back with the control that moved it, or with Select. **A walk begins as soon as the body is near enough, with L3 still
held.** After [Triangle](#back-to-the-rest-pose) the stick has to be let go first, because Triangle says stop and the stick says the opposite. Here nobody
said stop: whoever holds L3 and brings the body back wants to walk, and it starts from standing, gradually.

`test_walk_reach` throws the sticks, the gait, the speed, the step and the body about at once and asks for a pose every time.

## Back to the rest pose

A press of Triangle, not holding it, stops the walk the way letting go does: the base slows, a foot in the
air finishes its step, and the other feet step home in turn until all six stand at their resting places of
`gait.yaml`.

- **A stick still pushed does not walk away again.** The walk obeys L3, Square and Circle only once, at the
  same moment, every foot is at rest and all of them are released. A release while the feet are still on
  their way does not count, and neither does a joypad that falls silent.
- At rest, with nothing pushed, it does nothing.
- **The way walked is kept**: `base_x`, `base_y`, `base_yaw`, and the track and footholds of the dashboard.
- It neither arms nor stops. Not armed, the walk still comes to rest.
- **The body goes back to its rest at once**, as with Select, while the feet are still stepping home. The Maya panel
  does the same with its own body.
- It is not the rest pose of `homing.lua`, that of the servos.

## The gaits

| Gait | Feet on the ground | Full speed | Use |
|---|---|---|---|
| tripod | 3 to 6 | 20 cm/s | the fastest |
| ripple | 4 | 15 cm/s | steadier; the default |
| wave | 5 | 6 cm/s | the steadiest |

A step lasts 0.33 s in all three, and is 10 cm long unless [another one](#another-step-while-it-runs)
is asked for: the speeds above go with its length. In the tripod each leg is in the
air for 40% of the cycle, so all six feet stand for a moment between two steps. In the ripple
and the wave the legs of a side step from the back to the front, half a cycle apart from the
other side, as insects do. The table is in `gait_table.h`.

## What it guarantees

The tests in `src/hexapod_gait/test` check each of these, for every gait:

- **A foot on the ground does not slide.**
- **A foot does not drag as it lands or lifts.** It meets the ground at the speed of the
  ground: under 4 mm of drag for each step, below 3 mm of height.
- **What is asked of the base changes gradually**, from nothing to full speed over the time of a
  step. The base itself can still [change speed faster](#where-the-base-is-less-smooth) when it waits for a foot.
- **A foot never jumps**, not even when the stick does.
- **A new gait begins with all feet down**, and only then lifts one.
- **Another speed changes when a foot is somewhere, never where it goes.** It counts at once, under a foot in the air too.
- **Letting go puts every foot down at rest.** So does a joypad that is silent for 0.5 s. The
  base stops within 0.4 s. The feet then come down in turn: up to 1.1 s after letting go in the
  tripod, 1.5 s in the ripple and 2.5 s in the wave.

- **A new length or height never moves a foot that is in the air**, nor the base, by a jump. A new length
  [changes the speed gradually](#another-step-while-it-runs), too.

If a foot would reach the end of its step before the cycle lifts it, the base waits.

### Where the base is less smooth

A wait begins and ends at once. The place of the base never jumps, but its speed does. Measured at
the settings from the factory, in the 0.02 s from one `gait/state` to the next, straight, turning and both together:

| What | Speeds up by at most | Slows down by at most |
|---|---|---|
| walking on, straight | 0 | 0 |
| turning on the spot | 0.005 m/s | 0.001 m/s |
| starting from rest | 0.09 m/s | 0.001 m/s |
| letting go | 0 | 0.017 m/s |
| stick thrown the other way | 0.20 m/s | 0.052 m/s |
| **a new gait while walking** | **0.20 m/s** | **0.20 m/s** |
| a new length while walking | 0.017 m/s | 0.017 m/s |

A turn counts at the foot furthest out. Only the last row has a test for every gait at these settings; the others
were measured once, on 29 December 2026. The Maya rig follows this walk, and a robot that follows the rig does as well.

## Another step while it runs

`gait/settings` takes `step_length` and `step_height`, in metres, beside the gait and the speed; 0
leaves one as it is. They come from [the viewer](dashboard.md#commanding-the-robot) and from the
Maya panel. **A foot in the air finishes the step it began:**

| Change | Counts from | Until then |
|---|---|---|
| height | the next foot that lifts | the walk goes on without a pause |
| length | the moment the base stands and every foot is down | the base stops as when the stick is let go, stepping on with the old length |
| either, with the robot at rest | at once | nothing moves |

The length waits because it is also how fast the base goes and when a foot has to lift. Changed under
a moving base, it would stop the base dead or make it leap. So the walk stops, takes the new length and starts again.
At speed 1 the new length counts after 0.7 s at most, and the base is back at full speed 1.3 s after the
change in the tripod, 1.8 s in the ripple and 2.7 s in the wave; at a lower speed it takes longer.

**From one tick to the next the speed of the base changes by no more than twice what a steady rise from nothing to full
speed over the time of a step would give**, two and a half times with a turn in it, for full speed with the longest step.
From the factory that is 0.024 m/s in the tripod, 0.018 in the ripple and 0.007 in the wave, and a quarter more with a turn. The tests hold it, at speed 1, for every
gait, to longer and to shorter steps, straight, sideways and turning, and with steps three times as slow as well.
At rest a new length moves nothing, and the next start is the ordinary one of that length.

The length in
use changes nothing when it is asked for again, so a sender may repeat itself. **A sender that keeps asking
for other lengths keeps the robot nearly standing.** The last one counts.

**A longer or a higher step waits for [the body](#where-the-body-stops)** when the legs would not reach it with the body where
it is, standing as well as walking. The walk goes on with the old step, `step_waits_for_body` in `gait/state` is true, the dashboard says
`STEP WAITS FOR THE BODY`, and the step is taken as soon as the body is back. A smaller one never waits.

`gait/state` says `step_length` and `step_height` **as they are walked with, not as they were asked
for**, and beside them the range the node accepts.

### Which steps it takes

| | Least | From the factory | Most |
|---|---|---|---|
| `step_length` | 2 cm | 10 cm | 10 cm |
| `step_height` | 2 cm | 3 cm | 5 cm |

Anything outside is refused, not cut to fit: the node logs it, and the gateway tells the client.
The four ends are parameters in `gait.yaml`. The node does not start unless they are above zero, in
order, hold the step it starts with, and end at 20 cm long and 10 cm high at the most
(`step_limits.h`).

**These ranges are not measured on the robot.** They are worked out from the lengths of the leg and
±90° for each joint, `src/hexapod_model/config/legs.lua`, and from the resting places above. By those
lengths the hips stand 11.7 cm above the feet at rest.

- **Most, 10 cm long**: the step the robot already had, and the only one anybody has reasoned
  about. A foot then moves up to 5 cm from its rest, every way, and every leg reaches that with the
  hips 6.6 to 15.4 cm above the feet. A longer one, up to about 16 cm, may be within reach at rest.
- **Most, 5 cm high**: with the longest step it still fits with the hips down to 8.6 cm, 3 cm below
  their rest. Every
  further centimetre of height costs about one of that.
- **Least, 2 cm each**: a choice, with no measurement behind it. Shorter steps wear the servos for
  little way, and a lower foot may catch on the floor.
- Not in the sum: how far a real joint turns before it hits something, a leg that touches its
  neighbour (the resting places are 14 cm apart, so two feet with the longest step stay 4 cm
  apart). A body that is moved is [stopped before these steps are out of reach](#where-the-body-stops).

## Without Maya

**Off by default**, because with the servos on it changes what the robot physically does. Turn it on with
`HEXAPOD_WALK_FROM_GAIT=true` in `.env`, or `walk_from_gait:=true` for `hexapod.launch.py`.
`scripts/configure-machine.sh` does not turn it on. **With the servos off it is a simulation**: arm the
robot, walk with L3, and the [3D robot of the dashboard](dashboard.md#the-robot-in-3d) walks.

`hexapod_model` solves the six legs for every `gait/state` and gives the angles to the bridge, which alone
publishes `joint_command`, and only while the robot is [armed](zeromq-bridge.md#arming-and-stopping).

- **Maya wins while its stream is alive**; [who is followed when](zeromq-bridge.md#two-sources-of-poses).
- **A foot that a leg cannot reach, an angle outside 0 to 180° or a number that is none gives no pose**, never a
  clamped one. The log names the leg or the motor, once in two seconds. The robot holds the last good pose; if it goes on for
  `stream_timeout_ms`, 0.5 s, the robot stops and has to be armed again. No step within
  [the range](#which-steps-it-takes) does that, nor any move of the body or change of the speed: a test throws all of them about at once.
- **At rest the body is level, its hips 11.7 cm above the ground**, as with every joint of the model at rest, and
  [the joypad moves it from there](#the-body). The arrows are ignored.
- **With the servos on that moves the real body, and not as the 3D robot shows it.** Support it the first time. The
  servos turn at 30°/s at most and are written one at a time, 0.9 s for all eighteen, so the legs do not move together: **the feet are
  dragged over the ground, and the body goes on moving after the control is let go**, or after Select, until the servos have caught up.
- **The body can be moved while the robot is stopped, and arming goes to where it is then.** `gait/state` shows it, the robot does
  not. Press Select before arming.
- **At rest the coxae stand at 89.4 to 89.5°, not at 90°.** The resting places of `gait.yaml` were measured on the rig, whose legs
  point straight out; those of the URDF are 0.9 mm to the side of the hip, `lateral_offset` in `legs.lua`, half a degree at 10 cm.
- **There are two bodies while Maya is alive, and they know nothing of each other.** The panel moves the body of the rig, this
  node its own, by the same joypad. Maya is followed, so the body of the walk is not shown. They are apart once the rig was
  moved by hand, a box was unticked, or a leg stopped one of them; the robot then jumps from one to the other when the source changes.
- **The robot stays armed for as long as the walk is alive, and it is alive while standing**: a joypad that is gone puts the
  feet down and does not disarm.

### What is not checked on the robot

- **The table of motors and joints, `joint_map.cc`, and the signs, `config/joints.yaml`**, both in
  `hexapod_model`, are the only ones, and unverified. The 3D robot reads the same two, so **it walks right even if one of
  them is wrong**: a wrong sign or two legs exchanged cancel out. A pose from Maya, whose
  mapping is measured on its own, or the real robot shows it. A sign that is corrected there has to be corrected
  in `axis_of()` of `robot_model.gd` as well, which counts each as +1. What the 3D robot does
  show is a mistake in the lengths, in the kinematics, or in which way the walk goes.
- **The rest of the walk is 90° at every servo; `homing.lua` rests the four corner coxae at 45°.** Both cannot be the
  same stance. Settle on the bench which is right before the servos follow the walk.

## Settings

`src/hexapod_gait/config/gait.yaml` holds the length, height and time of a step, the range of the
first two, the resting places of the feet, the speeds and limits of the body and the response of the sticks. The node refuses to start on a wrong value.

`legs_script`, `legs.lua` unless it is given, is the file with the lengths of the legs, by which the body
is stopped. `hexapod_model` has the same parameter: give both the same.

The place in `gait/state` is counted from the steps, not measured: a robot that slips is
somewhere else.

## Before the real robot walks

- At 100% the joints of the rig turn at up to about 400°/s straight ahead and 500°/s sideways.
  That is scaled from what was measured with 8 cm steps of 0.13 s, not measured again. The
  robot allows 30°/s and takes 0.9 s to update its 18 servos: it cannot follow yet.
- **The 10 cm step has not been played on the rig.** By the lengths of the leg it reaches in
  every direction with the body centred, and no longer sideways with the body fully raised and
  pushed 2 cm or more to that side. The panel stops and names the leg when one cannot reach.
  The 3D robot shows the pose that is commanded, so it walks at full speed where the real one would lag behind.
- `gait/state` [reaches the servos without Maya](#without-maya), but the angles
  of the real joints are not measured. See [the tasks](../TODO.md#walking).

## Sources

- [OpenSHC](https://arxiv.org/pdf/2006.04424), and [its code](https://github.com/csiro-robotics/syropod_highlevel_controller):
  the gaits as shares of a cycle, and the swing that matches the speed of the ground
- [How fruit flies walk](https://arxiv.org/pdf/1704.05738): steps that run from the back to
  the front, and from wave to tripod as speed grows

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
  G -->|"gait/defaults"| W["the viewer of the dashboard"]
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
| Arrows | push the body ahead, back, to the left, to the right |
| Select | makes the body [follow the tilt of the joypad](#the-tilt-of-the-joypad), and a second press ends it. It does [the same to the rig](../tools/maya/README.md#the-tilt-of-the-joypad) in the Maya panel |
| Triangle | [brings the walk back to its rest pose](#back-to-the-rest-pose), and recentres the body |

## The body

R2, L2, L1, R1, R3 and the arrows move the body over its feet, standing and walking, as they do in the Maya panel. A move goes on for as
long as the control is held, is kept when it is let go, and Triangle takes it back at once.

| Move | Control | Speed, all the way | From its rest | Field of `gait/state` |
|---|---|---|---|---|
| ahead, back | Up, Down | 12 cm/s | 3 cm each way | `body_x`, positive ahead, where L3 forward walks to |
| to the sides | Left, Right | 12 cm/s | 3 cm each way | `body_y`, positive to the left |
| height | R2 up, L2 down | 9 cm/s | 6 cm down to 5 cm up | `body_z` |
| yaw | L1 to the left, R1 to the right | 60°/s | 15° each way | `body_yaw`, positive to the left |
| tilt, front and back | R3 `y`: positive lifts the front | 45°/s | 10° each way | `body_pitch`, positive with the front **down** |
| tilt, side to side | R3 `x`: positive lifts the right side | 45°/s | 10° each way | `body_roll`, positive with the left side up |

- **The numbers are in `gait.yaml`.** The panel has a copy in `link_config.json`, since it runs without this workspace;
  `test_panel_agrees` fails when the two differ, in the way the tilt of the joypad leans them as well. R3 has the dead zone and the curve of L3, the triggers
  count evenly, and the speed of the steps multiplies that of the body, as **Rig speed** does in the panel.
- **How the axes of the rig became those of the walk.** The walk goes along +X of the rig with its left on -Z. So translateX is
  ahead and translateZ the left the other way round; rotateX is the roll, rotateY the yaw, and rotateZ the pitch the other way
  round. The body turns as Maya turns `Body_01_ctrl`: first rotateX, then rotateY, then rotateZ, about a point 0.8 cm below the
  hips, `Body.pivot_z` in `legs.lua`. Turned, it is moved ahead, to the side and up, along axes that did not turn with it.
  That point is where the exported rig has the joint of the body; the order is Maya's own unless the control was given
  another. **Neither was read from the control itself, and nobody has checked any direction by eye or on the robot.**
- **Ahead is where the robot walks to**, turned or not: the arrows go by the base, not by the body that L1 or R1 has twisted.
- **Arrows pressed while the robot is not armed count as well**, as the other four moves do. The walk keeps the body where it was put through
  every stop, and the real body takes that place up at the next arm. Triangle first brings it back.
- **A real robot walks with its body pushed only while the body is supported** (the owner, 31 December 2026; nothing enforces it): read [physical safety](../SECURITY.md#physical-safety) before the servos are powered.
- **Two controls that are held together are one move.** Where a leg cannot follow it, both wait, as in the panel; one of them alone may still go.

### The tilt of the joypad

A press of Select, and the body leans as the joypad is held: its left side up lifts the left side of the body, its far side down
lowers the front. A level joypad is a level body. A second press, and the body goes back to the tilt R3 had given it. **Only
Triangle recentres**, by the owner's decision of 30 December 2026 for the robot, and since 2 January 2027 in the Maya panel too.

- **It is the body of the walk that leans, by the rules of R3**: 10° each way, at 45°/s times the speed of the walk, only as far as
  every leg reaches. So it never jumps, whether it is switched on, switched off or held further than 10°. Where both tilts
  together are out of reach, one of them goes on alone. R3 tilts nothing meanwhile; height, yaw and the arrows go on working beside it.
- **There is no yaw in it.** Gravity does not tell a turn about itself.
- **Select switches it on only while the robot is armed and follows the walk**, by `motion_enabled` and `pose_source` of the bridge. While
  Maya is followed Select makes [the rig follow the tilt](../tools/maya/README.md#the-tilt-of-the-joypad), and the robot with it, and prepares nothing here. A bridge that says nothing for half a second counts
  as neither armed nor following, and the log says that it was not heard, since nobody knows whether the robot was stopped. The log says why a press did nothing, too.
- **It ends at any stop of the robot, when Maya takes over, after Triangle or PlayStation, and when the motion sensor, the joypad or the bridge falls
  silent.** Only a new press of Select brings it back: not a new arm, and not Maya falling silent.
- **Let go of everything in a [frozen walk](#when-the-walk-freezes) and the body gives way as ever**; until the robot stands it follows no tilt.
  Nobody can let go of a tilt, so it does not count as something that is held.
- With `HEXAPOD_WALK_FROM_GAIT` off nothing follows the walk, so Select does nothing.

`gait/state` says in `tilt_from_joypad` whether the mode is on, and `joypad/state` how the joypad is held: `tilt_known`, `tilt_roll` and
`tilt_pitch`, in radians with the signs of the body. The dashboard shows both in
[the guide of the joypad](dashboard.md#the-guide-of-the-joypad), and `BODY TILTS WITH THE JOYPAD` among its lines of text.

**How the tilt is worked out.** The joypad has an accelerometer, and `hexapod_joypad` reads it 100 times a second. Its three axes go through
a low-pass filter of the first order with a time constant of 0.15 s, `tilt_filter_s` in `joypad.yaml`, which takes out the trembling of a hand:
what is left is gravity. Its two angles are how far the joypad leans out of the horizontal to the side and to the front. **The filter puts the
body 0.15 s behind a steady turn of the hand**; up to 0.05 s more passes until `joypad/state` goes out, 20 times a second, and the
speed of the tilts comes on top. A shake of the whole joypad is measured as a tilt, because the sensor cannot tell a push from gravity.

**Which way the axes point was not checked on the joypad.** It was worked out from the driver of the kernel, `hid-sony`, which swaps and
turns two of them, and from SDL, which reads the same bytes and says what its axes mean. To check it on the 3D robot, servos off, with
`HEXAPOD_WALK_FROM_GAIT=true` and the robot armed:

1. Press Select and lift the **left** side of the joypad: the left side of the 3D robot must go up. If the right one does, put `HEXAPOD_JOYPAD_TILT_ROLL_SIGN=-1` in `.env`.
2. Level it and lower its **far** side: the front of the 3D robot must go down. If it goes up, put `HEXAPOD_JOYPAD_TILT_PITCH_SIGN=-1` there, then `docker compose up -d`.

If a tilt to the side moves the front, the axes are exchanged, and no sign puts that right: it is a fault in `tilt_filter.cc`.

**A sensor whose values do not change for 3 s ends the mode**, `tilt_still_s` in `joypad.yaml`. One that goes out of radio range keeps its device for a while, and the
kernel goes on giving its last values, so three axes that stay the same to the last bit are all there is to tell. Until then the last tilt stays.

**A joypad that is put down may leave the mode on.** On a table it should end after the 3 s, but that was not tried: any change of one axis starts
the 3 s again, and the noise of the sensor may be enough for that. Whoever then picks the joypad up moves the robot. **Press Select, or stop the robot,
before putting it down.** The kernel hides changes under about 1°, so a very steady hand might end the mode by itself.

**With two joypads connected the tilt does not work, and the log says so.** `joy` picks the one whose buttons count by its place in a list of
SDL, not by a number of the kernel, and tells nobody which it took. So the sensor is read only when there is a single joystick and both belong to the same
controller, looked at once a second. Other joysticks count too.

**A setting of the tilt that makes no sense switches the tilt off**, with an error in the log; the buttons go on working, PlayStation among them.

### Where the body stops

Where a leg would not reach its foot. Such a move is left out whole, with the others of that moment, and the
log names the leg: the angles are never clamped. **Only the pose of the moment counts, as in the Maya panel**, not where the feet
will have to go next, so standing the body goes nearly everywhere its limits let it.

**A move back towards the rest is never refused**, if it leads there on every axis: Down, towards the rest, held with Right, away from it and out of
reach, is refused with it. Where a pose on the way is out of reach the body goes past it, a little closer to its rest in every direction. This is not the panel's: there such a move is left out as well.

### How close the body comes to the edge of the feet

**Pushed 3 cm by the arrows, the body of a walking robot comes to the edge of its standing feet, and in some directions over it.** The reach of the legs does
not prevent that: it asks whether a leg gets to its foot, not whether the robot would fall. Least distance in cm from the centre of the body, seen from
above, to the edge between the standing feet, with steps of 10 cm; below zero the centre is outside:

| Body | Tripod, ahead / any way | Ripple, ahead / any way | Wave, ahead / any way |
|---|---|---|---|
| at rest | 3.4 / 3.1 | 4.3 / 2.5 | 6.2 / 3.1 |
| pushed ahead | 0.7 / 0.4 | 1.5 / **-0.2** | 4.7 / 0.5 |
| pushed back | 0.8 / 0.4 | 2.6 / 0.7 | 3.4 / 1.2 |
| pushed to one side | 2.2 / 1.9 | 3.0 / 1.2 | 5.1 / 1.7 |
| pushed ahead or back and to a side | **-0.5 / -0.8** | 0.3 / **-1.5** | 2.3 / **-0.9** |

Standing on all six it is 10.9 cm at least. "Any way" is the least of 24 directions, both turns on the spot and one curve, 30 s each from the first step on. These are the
least values found and no bounds, for a level body, and geometry alone: the centre of the body and not that of its mass, which nobody measured, and no
dynamics. **Before anybody walks a real robot with the body pushed, support it**, or make `body_shift_max` smaller, in `gait.yaml` and in
`link_config.json` together.

A push along one axis alone froze none of these walks. Pushed along both, 10 of the 27 froze in the tripod and in the ripple, and 8 in the wave.

### When the walk freezes

**Walking needs more room than standing, and the body does not wait for it: the walk freezes in the middle of a step when the next
moment of it would take a foot out of its leg's reach.** The base and all six feet stay where they are, and
**some may be in the air**: one in the wave, two in the ripple, three in the tripod.

**This is the owner's choice of 30 December 2026**: the same as he sees in Maya. The other way was built and taken back: a body
held where every step reaches in every direction, and a walk that did not begin while it was further out. That robot never stops in the middle
of a step, but by the legs of the model 70 % of the places where the body can stand were too far for a walk.

How high the body can be for a whole walk without a freeze, in cm from its rest, with the step from the factory in the ripple gait:

| Body | Standing | Walking ahead |
|---|---|---|
| level | -6.0 to +5.0 | -6.0 to +5.0 |
| 10° to the front or back | -6.0 to +4.9 | -4.9 to +2.9 |
| 10° to a side | -6.0 to +4.8 | -4.5 to +3.7 |
| 15° of yaw | -6.0 to +5.0 | -6.0 to +4.2 |
| both tilts, 5° each | -6.0 to +5.0 | -4.7 to +3.3 |
| both tilts, 10° each | -6.0 to +3.4 | -2.6 to +1.5 |
| both tilts and the yaw, all the way | -6.0 to +2.4 | -2.6 to +0.5 |

Sideways a level body goes up to 3.5 cm. Of the places where a body that is not pushed can stand, spread evenly over the limits, 32 % freeze a walk ahead, 48 %
one to the left and 27 % one on the spot. A shorter step needs less room. All of this is worked out with the legs of the model, not
measured on the rig or on the robot.

**It goes on by itself**, from the pose it froze in and at once, as soon as the next moment is within reach:

| What you do | What happens |
|---|---|
| move the body back, L3 still held | the walk goes on when the leg reaches again |
| push L3 another way | it goes on if the feet reach that way; the direction turns in 0.7 s at most, at speed 1. A foot in the last third of its way through the air comes down where it was going all the same, so then it does not help |
| let go of everything | the feet come down if they can. If one cannot, **the body goes back towards its rest by itself**, at its own speed and only as far as it must, and the robot stands |
| Triangle | the body is at its rest at once, and the walk comes to rest |

- **A shorter step does not help a frozen walk out.** A foot in the air keeps the landing place of the length it was lifted with. Until 31 December 2026 a
  new length first stopped the walk, which could turn such a foot back towards its rest.
- **There is always a way out**: with the body at rest every leg reaches every place of the longest and highest step, in every direction. The
  node does not start with a configuration where that is not so. A joypad that falls silent counts as letting go.
- **It stops at the end of the reach**, not a moment earlier: a tick of the node that comes early may still take it there, by less than a tick of the walk.
- **The frozen pose goes on being published.** So the robot stays armed, no new arm is needed to go on, and it never
  stops for want of a pose. A robot that is not armed moves no more than before.
- **The dashboard says so** in [the lines of text](dashboard.md#the-lines-of-text), with the leg: `FROZEN: R_FRONT OUT OF REACH`.
  In `gait/state` it is `frozen_by`, empty while the walk goes on. The names are those of the walk.
- **On the real robot a freeze means standing on fewer feet for as long as it lasts**: five in the wave, four in the ripple, **three in the
  tripod**, on a body that is far from its rest. The [servo warning](#without-maya) counts double here.

`test_walk_reach` throws the sticks, the gait, the speed, the step and the body about at once. It asks for a pose every time, compares
the body with the rule of the panel, and leaves frozen poses by each of the last two ways.

**What is not as in the panel**, which follows a walk it does not make itself:

| | Maya panel | Here |
|---|---|---|
| while a leg does not reach | the rig stands still and the walk of the robot goes on without it | the walk itself stands still, with the way walked |
| after that | the rig waits until the robot stands, and joins the next walk | the walk goes on from where it froze |
| everything let go | the rig keeps its foot in the air until the next walk | the foot comes down, and the body gives way if it must |
| the leg in the way | all of them, by the names of the rig | the first one, by the name of the walk |

The panel follows this walk: when it freezes here, the rig stands still too, even if its own body is in another place.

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
- **The body goes back to its rest at once**, and no longer follows the tilt of the joypad, while the feet are still stepping home. The Maya panel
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
- **Letting go puts every foot down at rest.** So does a joypad that is silent for 0.5 s, and so it is [after a freeze](#when-the-walk-freezes). The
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
| a new length while walking | 0.015 m/s | 0.015 m/s |

A turn counts at the foot furthest out. Only the last row has a test for every gait at these settings, and was measured on
31 December 2026; the others were measured once, on 29 December 2026. The Maya rig follows this walk, and a robot that follows the rig does as well.

## Another step while it runs

`gait/settings` takes `step_length` and `step_height`, in metres, beside the gait and the speed; 0
leaves one as it is. They come from [the viewer](dashboard.md#commanding-the-robot) and from the
Maya panel. **A foot in the air finishes the step it began:**

| Change | Counts from | Until then |
|---|---|---|
| height | the next foot that lifts | the walk goes on without a pause |
| length | the next foot that lifts, each leg at its own turn | the walk goes on; the speed of the base follows gradually |
| either, with the robot at rest | at once | nothing moves |

**The robot does not stop for a new length**, by the owner's decision of 31 December 2026; before, the base stood still until every foot was down.
The length is also how fast the base goes, so for a moment the legs walk with steps of different lengths under one base:

- **A foot in the air lands where it was going**, as far from its rest as the length it was lifted with says. "Where" is a place on the robot, not on the
  floor: the floor passes below as fast as the base goes by then.
- **Shorter:** the base slows down in 0.3 s at most, before a foot with the shorter step lands.
- **Longer:** the base goes no faster than the feet that landed with the shorter step can follow until they lift again, and no foot is ever left behind.
  So the full speed is there once every leg has lifted anew.

From the shortest step to the longest, walking straight at speed 1, the full speed is back after 1.0 s at most in the tripod, 1.2 s in the ripple and
2.2 s in the wave; at a lower speed it takes longer.

**From one tick to the next the speed of the base changes by little more than a steady rise from nothing to full speed over the time of a step would
give**, for full speed with the longest step: at most 1.3 times that on a straight way, because the speed goes in small steps that do not end with
the tick. From the factory that is 0.016 m/s in the tripod, 0.012 in the ripple and 0.005 in the wave. A turn is uneven by itself, and has 2.5 times. The tests hold
it, at speed 1, for every gait, to longer and to shorter steps, straight, sideways and turning, and with steps three times as slow as well.
At rest a new length moves nothing, and the next start is the ordinary one of that length.

The length in use changes nothing when it is asked for again, so a sender may repeat itself. **A sender that keeps asking for other lengths, as
a [slider of the viewer](dashboard.md#commanding-the-robot) does while it is dragged, has the walk follow it.** Measured in the engine: a drag of
3 s from 2 cm to 10 cm and back, a new length every 0.12 s, straight ahead at speed 1:

| Gait | Way before | Way now | The same 3 s with 2 cm | With 6 cm, the mean of the drag |
|---|---|---|---|---|
| tripod | 1.2 cm | 33 cm | 12 cm | 36 cm |
| ripple | 0.9 cm | 24 cm | 9 cm | 27 cm |
| wave | 0.4 cm | 9 cm | 3.6 cm | 11 cm |

The tests hold, in every gait and direction and also for lengths that jump from end to end ten times a second: the base is never slower than a walk
with the shortest step, no standing foot slides, and each foot lands where it was going.
**While the length changes the feet stand less evenly.** How close the centre of the base came to the edge between the standing feet, in cm, in a search
at speed 1, now and with the engine that stopped for each length:

| Gait | Steady, 10 cm | Slider dragged, now | before | Length thrown from end to end, now | before |
|---|---|---|---|---|---|
| tripod | 3.7 | 2.5 | 2.0 | 2.3 | 2.0 |
| ripple | 3.3 | 2.4 | 2.8 | 2.3 | 2.5 |
| wave | 3.9 | 3.5 | 3.6 | 2.7 | 2.5 |

- **These are the least values found, not bounds.** The search: 24 ways (16 headings, turns, curves, two slow walks), each begun at 30 moments of the
  steps; drags of 12 s up and down, only up and only down; lengths thrown between 2 and 10 cm every 1 to 60 ticks for 6 s. In 3000 random walks
  with gait and stick thrown about it was 1.9 cm, with the length left alone as well as with it thrown about too.
- **It is geometry alone**: the centre of the base, not the centre of mass, a level body that is not moved, no dynamics. It does not say that the real robot keeps its
  balance.

**A step is taken wherever [the body](#where-the-body-stops) is.** If the legs do not reach it with the body there, the walk
[freezes](#when-the-walk-freezes) when it comes to that place.

`gait/state` says `step_length` and `step_height` **of the next foot that lifts**, so the new ones as soon as the node has taken them, and beside them
the range it accepts. The legs that have not lifted since still walk with the ones before.

**`gait/defaults` says what the walk began with**: gait, speed, length and height by the configuration, once a second, whatever was
changed since. It is a `GaitSettings`, the message a change is made of: sent back on `gait/settings` it undoes the changes, like any other
change and by the same rules. The viewer has [a button](dashboard.md#commanding-the-robot) for it. It is a topic of its own and no field of
`GaitState`, so that nothing which reads the walk had to be built again.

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
  apart), and a body that is moved: with it these steps [may be out of reach](#when-the-walk-freezes).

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
  `stream_timeout_ms`, 0.5 s, the robot stops and has to be armed again. The walk
  of the joypad does not come to that: it [freezes](#when-the-walk-freezes) in the last pose there is, and goes on publishing it.
- **At rest the body is level, its hips 11.7 cm above the ground**, as with every joint of the model at rest, and
  [the joypad moves it from there](#the-body).
- **With the servos on that moves the real body, and not as the 3D robot shows it**, which lifts and tilts over standing feet. Support it the first time. The
  servos turn at 30°/s at most and are written one at a time, 0.9 s for all eighteen, so the legs do not move together: **the feet are
  dragged over the ground, and the body goes on moving after the control is let go**, or after Triangle, until the servos have caught up.
- **A [freeze](#when-the-walk-freezes) leaves the real robot standing on fewer feet for as long as it lasts**, three in the tripod, with the body
  far from its rest. Nobody has tried whether it keeps its balance, or whether the servos hold it. Let go, or press Triangle, before
  going near it: both make it move.
- **The body can be moved while the robot is stopped, and arming goes to where it is then.** `gait/state` shows it, the robot does
  not. Press Triangle before arming. **Not Select**, which recentres nothing; before arming it does nothing here.
- **After Select the real body moves whenever somebody tilts the joypad**, with the servos on, also when it is only put down or
  handed to somebody. **Press Select again, or stop the robot, before letting it out of the hand**: a joypad that lies on a table may leave the mode on, and then
  whoever picks it up moves the robot. Not tried with the servos on.
- **At rest the coxae stand at 89.4 to 89.5°, not at 90°.** The resting places of `gait.yaml` were measured on the rig, whose legs
  point straight out; those of the URDF are 0.9 mm to the side of the hip, `lateral_offset` in `legs.lua`, half a degree at 10 cm.
- **There are two bodies while Maya is alive, and they know nothing of each other.** The panel moves the body of the rig, this
  node its own, by the same joypad. Maya is followed, so the body of the walk is not shown. They are apart once the rig was
  moved by hand, a box was unticked, or a leg stopped one of them; the robot then jumps from one to the other when the source changes.
  Each has its own switch for the tilt of the joypad, and one Select reaches both. That of the walk is on only while the walk is followed, and has to be
  switched on again after Maya; the rig keeps its own, so **one can be on while the other is off**. Triangle ends both.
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
is stopped and the walk frozen. `hexapod_model` has the same parameter: **give both the same**, or a pose that passes here may be none there.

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

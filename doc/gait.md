# How the robot walks

`hexapod_gait` turns the joypad into steps: where the base goes, and where each of the six
feet is. **It moves no servo yet.** The Maya rig follows it, and the robot follows the rig.

```mermaid
flowchart LR
  J["joypad/state"] --> G["hexapod_gait"]
  S["gait/settings"] --> G
  G -->|"gait/state"| B["hexapod_bridge"]
  B -->|"port 5558"| M["Maya rig"]
  G -.->|"not written yet"| K["inverse kinematics, joint_command"]
```

## Controls

| Input | Effect |
|---|---|
| L3 forward, back | walks. How far it leans sets the speed |
| L3 left, right | turns. Together with forward it walks along a curve |
| Square, Circle | walks sideways, to the left, to the right |
| L3 pressed in | goes to the next gait: ripple, wave, tripod, ripple. It starts with ripple |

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
  apart), and a body that leans or is moved to a side.

## Settings

`src/hexapod_gait/config/gait.yaml` holds the length, height and time of a step, the range of the
first two, the resting places of the feet and the response of the stick. The node refuses to start on a wrong value.

The place in `gait/state` is counted from the steps, not measured: a robot that slips is
somewhere else.

## Before the real robot walks

- At 100% the joints of the rig turn at up to about 400°/s straight ahead and 500°/s sideways.
  That is scaled from what was measured with 8 cm steps of 0.13 s, not measured again. The
  robot allows 30°/s and takes 0.9 s to update its 18 servos: it cannot follow yet.
- **The 10 cm step has not been played on the rig.** By the lengths of the leg it reaches in
  every direction with the body centred, and no longer sideways with the body fully raised and
  pushed 2 cm or more to that side. The panel stops and names the leg when one cannot reach.
- Nothing connects `gait/state` to the inverse kinematics of `hexapod_model`, and the angles
  of the real joints are not measured. See [the tasks](../TODO.md#walking).

## Sources

- [OpenSHC](https://arxiv.org/pdf/2006.04424), and [its code](https://github.com/csiro-robotics/syropod_highlevel_controller):
  the gaits as shares of a cycle, and the swing that matches the speed of the ground
- [How fruit flies walk](https://arxiv.org/pdf/1704.05738): steps that run from the back to
  the front, and from wave to tripod as speed grows

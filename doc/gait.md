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

A step lasts 0.33 s in all three, and is 10 cm long. In the tripod each leg is in the
air for 40% of the cycle, so all six feet stand for a moment between two steps. In the ripple
and the wave the legs of a side step from the back to the front, half a cycle apart from the
other side, as insects do. The table is in `gait_table.h`.

## What it guarantees

The tests in `src/hexapod_gait/test` check each of these, for every gait:

- **A foot on the ground does not slide.**
- **A foot does not drag as it lands or lifts.** It meets the ground at the speed of the
  ground: under 4 mm of drag for each step, below 3 mm of height.
- **Speed changes gradually**, over the time of a step.
- **A foot never jumps**, not even when the stick does.
- **A new gait begins with all feet down**, and only then lifts one.
- **Letting go puts every foot down at rest.** So does a joypad that is silent for 0.5 s. The
  base stops within 0.4 s. The feet then come down in turn: up to 1.1 s after letting go in the
  tripod, 1.5 s in the ripple and 2.5 s in the wave.

If a foot would reach the end of its step before the cycle lifts it, the base waits.

## Settings

`src/hexapod_gait/config/gait.yaml` holds the length, height and time of a step, the resting
places of the feet and the response of the stick. The node refuses to start on a wrong value.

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

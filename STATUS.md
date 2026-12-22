# Status

Last updated: **22 December 2026**, on `feature/maya-link`.

Every bar counts finished items out of the total beside it; none is an estimate.
Update the date and the counts in the change that alters them.

| Mark | Meaning |
| --- | --- |
| 🟢 | works, within the limits noted |
| 🟡 | partly done, or not checked on the hardware |
| 🔴 | not started |

## Progress

| Area | Progress | Count |
| --- | --- | --- |
| Maya link, steps of the design | `██░░░░░░░░` | 1 of 5 |
| Joypad to Maya, tasks of the plan | `█████████░` | 7 of 8 |
| Packages with tests of their behaviour | `████████░░` | 5 of 6 |
| Project files | `██████████` | 4 of 4 |

## The chain

```mermaid
flowchart LR
  JOY[PS3 joypad] --> REMAP[hexapod_joypad]
  REMAP --> BRIDGE[hexapod_bridge]
  MAYA[Maya or Blender] -->|poses, 5556| BRIDGE
  BRIDGE -->|joypad, 5557| MAYA
  BRIDGE -->|joint_command| SERVO[hexapod_servomotor]
  SERVO --> PWM[2 x PCA9685]
  GAIT[Gait and inverse kinematics] -.->|not started| SERVO
```

## Components

| Component | State | Note |
| --- | --- | --- |
| Joypad remapping | 🟡 | L3 and R3 button names may be swapped |
| Poses from Maya or Blender | 🟡 | one pose takes about 900 ms to write, too slow to follow an animation |
| Joypad to Maya | 🟡 | loopback passed; not checked with the real controller |
| Arming, stop and speed limit | 🔴 | designed; the robot follows a stream as soon as it arrives |
| Camera and streaming | 🟡 | no tests of its behaviour |
| URDF model | 🟢 | tests cover the model and its meshes |
| Gait and inverse kinematics | 🔴 | the joypad cannot walk the robot |
| CI pipeline | 🔴 | the local checks are the only gate |

## Tests

The results saved from 21 December 2026 show **97 test cases and no failures**.
`colcon test-result` reported 103 because it also counts the CTest entries. No test
touches the hardware.

| Package | Cases |
| --- | --- |
| `hexapod_bridge` | 35 |
| `hexapod_joypad` | 30 |
| `hexapod_servomotor` | 20 |
| `hexapod_description` | 6 |
| `hexapod_msgs` | 6 |
| `hexapod_perception` | 0 |

## Next

The motion limiter and the motion gate, which are deployed together. The full list is
in [TODO.md](TODO.md), and what has already changed is in
[CHANGELOG.md](CHANGELOG.md).

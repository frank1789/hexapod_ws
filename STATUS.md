# Status

Last updated: **25 December 2026**.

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
| Maya link, steps of the design | `██████░░░░` | 3 of 5 |
| Joypad to Maya, tasks of the plan | `█████████░` | 7 of 8 |
| Packages with tests of their behaviour | `█████████░` | 9 of 10 |
| Project files | `██████████` | 4 of 4 |
| Vision, steps of [the plan](doc/vision.md#order-of-work) | `░░░░░░░░░░` | 0 of 5 |

## The chain

```mermaid
flowchart LR
  JOY[PS3 joypad] --> REMAP[hexapod_joypad]
  REMAP --> BRIDGE[hexapod_bridge]
  MAYA[Maya or Blender] -->|poses, 5556| BRIDGE
  BRIDGE -->|joypad, 5557| MAYA
  BRIDGE -->|joint_command, motion_enabled| SERVO[hexapod_servomotor]
  SERVO --> PWM[2 x PCA9685]
  REMAP --> GAIT[hexapod_gait]
  GAIT --> BRIDGE
  BRIDGE -->|walk, 5558| MAYA
  GAIT -.->|not connected| MODEL[hexapod_model]
  MODEL -.->|not connected| SERVO
```

## Components

| Component | State | Note |
| --- | --- | --- |
| Joypad remapping | 🟡 | every button is mapped, in the order of the driver; not all pressed yet to check |
| Poses from Maya or Blender | 🟡 | follows slowly at the default speed; a faster one has to be proven on the bench |
| Joypad to Maya | 🟡 | moves the rig with the real controller; `start` and `playstation` not checked |
| Maya panel | 🟡 | sends to the simulated robot; the mapping to the real one is not measured |
| Camera and streaming | 🟡 | 30 Hz colour and depth on USB 3; a lost camera needs a container restart; no tests of its behaviour |
| IMU of the camera | 🟡 | not in ROS: tested, but it pauses and sometimes reads double |
| People and object detection | 🔴 | researched: about 80 ms for each picture on this Pi |
| Visual SLAM | 🔴 | researched: not proven to fit a Pi 4 |
| Places as Gaussian splats | 🔴 | researched: record on the robot, train on a workstation |
| Arming, stop and speed limit | 🟡 | checked against simulated boards; not on the robot |
| Raspberry Pi OS Bookworm | 🟡 | runs in the container with the joypad, bridge and camera; servos switched off |
| URDF model | 🟢 | tests cover the model and its meshes |
| Inverse kinematics | 🟡 | `hexapod_model` solves the legs, but nothing uses it yet |
| Walking | 🟡 | tripod, ripple and wave in ROS, and the Maya rig follows; the real robot cannot follow yet |
| CI pipeline | 🔴 | the local checks are the only gate |

## Tests

On 25 December 2026 **all 119 test cases of the four packages that changed passed** in the dev
container, and clang-tidy had nothing to say about the changed files. `hexapod_servomotor` last
ran on 24 December and the others on 22 December, and passed. The style checks of
`hexapod_perception` failed, so `colcon test-result` reports failures for the workspace; its totals also count style checks and CTest
entries. No test touches the hardware.

| Package | Cases |
| --- | --- |
| `hexapod_bridge` | 47 |
| `hexapod_gait` | 32 |
| `hexapod_joypad` | 33 |
| `hexapod_model` | 21 |
| `hexapod_servomotor` | 44 |
| `hexapod_description` | 9 |
| `hexapod_convert` | 73 |
| `hexapod_dashboard` | 18 |
| `hexapod_msgs` | 8 |
| `hexapod_perception` | 0, and its style checks fail |

`hexapod_convert`, `hexapod_gait` and `hexapod_description` ran on 26 December 2026 in the dev
container, `hexapod_convert` against its system libraries. The USD file it writes for this
robot was also read back with OpenUSD 26.11: 218 comparisons with the URDF, none off, and no
finding from OpenUSD's own validators. No physics engine has loaded it.

`hexapod_dashboard` ran the same day. Its bridge was read by a WebSocket client standing in
for Foxglove; the layout was never opened in Foxglove itself, and the overlay was never seen
over a picture.

The Maya panel has its own tests, outside `colcon test`: on 25 December 2026 its 98 unit
tests and its 96 checks in standalone Maya 2025 and 2026 passed. The three gaits of the real
engine were also played on the rig, in six directions: no leg was out of reach and no standing foot
slid by more than 0.0003 cm. `tools/servo_bench/bench.py`, which runs both nodes against simulated
boards, passed on 24 December.

## Camera

Measured on 24 December 2026 on the robot, with the D455 on a USB 3 port. Details and
method are in [the vision notes](doc/vision.md).

| Stream | Asked for | Delivered |
| --- | --- | --- |
| Colour, 640×480 | 30 Hz | `██████████` 30.0 Hz |
| Depth, 848×480 | 30 Hz | `██████████` 29.8 Hz |
| Depth aligned to colour | 30 Hz | `██████████` 29.8 Hz |

## Next

Measuring the mapping of the 18 joints, and the bench test of the update speed. Both need
the robot, with the body supported. The full list is in [TODO.md](TODO.md), and what has
already changed is in [CHANGELOG.md](CHANGELOG.md).

# Status

Last updated: **31 December 2026**.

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
| Packages with tests of their behaviour | `██████████` | 12 of 12 |
| Services of `compose.yaml` run on one machine | `██████████` | 4 of 4 |
| Services run across two machines | `██████████` | 4 of 4: `motion` and `camera` on the Pi, `streaming` and `dashboard` on the station, one graph over wired Ethernet |
| What has crossed between the two machines | `███████░░░` | 2 of 3: the control topics and the raw pictures; no command to a servo |
| Parts of the dashboard mockup with data behind them | `████████░░` | 8 of 10; no battery sensor, no planner |
| The same, shown by the viewer | `██████████` | 8 of 8. The gyroscope and the horizon were seen with the real IMU, at rest; the servo bars, a walk and a pose of the model in 3D with recorded messages only |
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
  GAIT --> MODEL[hexapod_model]
  MODEL -.->|off by default| BRIDGE
```

## Components

| Component | State | Note |
| --- | --- | --- |
| Joypad remapping | 🟡 | every button is mapped, in the order of the driver; not all pressed yet to check |
| Poses from Maya or Blender | 🟡 | follows slowly at the default speed; a faster one has to be proven on the bench |
| Joypad to Maya | 🟡 | moves the rig with the real controller; `start` and `playstation` not checked. Since 2 January 2027 the tilt of the joypad goes along, and Select makes the rig follow it: tests only |
| Maya panel | 🟡 | sends to the simulated robot, and with a worked-out mapping to the 3D robot of a robot without servos; holds the last valid pose while the rig is out of a servo's range (neither tried in Maya); the mapping to the real one is not measured |
| Containers | 🟡 | four services; all four ran on one machine, about 17 % of a core with nobody watching. `scripts/configure-machine.sh` chose rightly on the LattePanda and on the Pi. The two machines were joined into one graph over a cable on 27 December 2026: `gait/state` of the Pi reached the dashboard on the station at 50 Hz. Since 29 December the raw pictures of the camera on the Pi do too, once ROS was kept off Tailscale. The servos were off |
| Camera | 🟡 | 30 Hz colour and depth on USB 3; raw pictures only, aligned depth and infrared on request. The depth preset can be set by name, `HEXAPOD_DEPTH_PRESET`; on 29 December 2026 the camera of the LattePanda read 4 back after a start with `high_density`. Size and rate can be set, `HEXAPOD_DEPTH_PROFILE` and `HEXAPOD_COLOR_PROFILE`; 15 Hz for the depth ran for twenty minutes |
| Camera watchdog | 🟡 | restarted the `camera` service after a frozen node and after a real stall, the second a quarter of an hour late because it watched the depth alone; it watches colour too now, and logs that both deliver; no colour stream has stopped alone under it yet. With the IMU on it watches the gyroscope since 30 December 2026, after the IMU had stopped alone on the Pi, cause unknown; tried on made-up messages only. The stalls come beside a compilation, seven in ten minutes, and did not in fifteen with the priority the camera has since 28 December 2026; one came with it on 29 December, during an image build, so it is no cure; the incomplete frames are unexplained |
| Streaming | 🟡 | the node is C++ now and runs on the station: 3.8 % of a core for colour against 10.2 % for the Python one, 6.2 % against 58.3 % for depth; not measured on the Pi |
| Dashboard | 🟡 | a viewer of our own, in Godot, as a web page and a Linux program, laid out like the mockup: the live picture, the lines of text, the obstacles, the feet and the telemetry were seen in both on 28 December 2026, on the station itself, at 26 to 31 pictures a second, with the new gateway on the running robot; the gyroscope was fed one recorded sample then, and the servo bars nothing. The layers `Depth` and `IR` were seen over the running camera that evening, from nodes beside the services. The servo bars wait for poses. The Windows program was exported and never started. The model in 3D and the four layouts were seen on 29 December 2026 in the Linux program, with recorded messages and, without a pose, on the live gateway; since that day it is the owner's new export, with its pictures and no known fault, seen in the Linux program and in a browser with recorded messages. `hexapod_gateway` feeds it. The services still run the older image. The depth and the obstacles are laid over the colour picture since 29 December 2026, on recorded pictures; not seen with the live camera yet. Since 30 December 2026 a `?` opens a guide of the joypad with its live buttons, and the 3D robot walks over the ground with the camera behind it: seen in pictures the engine drew on the CPU from a recorded walk, in no browser and not with the real joypad |
| Log of the robot | 🟡 | `hexapod_logger` writes what happens on the graph to files of the station, 1 GB at most, and `tools/robot_log/robot_log.py` says what happened between two times. Tried on 30 December 2026 with the real bridge, gait, model, joypad and dashboard nodes, a made-up joypad and no servos, on a graph of its own; since 31 December it runs in the `dashboard` service on the live graph. There it took 11.6 % of a core and more; it now takes 1.7 to 2.0 % on a made-up graph with the topics of the live one, where it took 9.7 to 12.5 %, see [doc/logging.md](doc/logging.md). **The new version was not measured on the live graph** |
| IMU of the camera | 🟡 | on the Pi not in ROS: it pauses and sometimes reads double. On a PC it works in the `camera` service, as the user of the image, with `compose.imu.yaml` and the udev rules; but there too the accelerometer read double after one start of five |
| People and object detection | 🔴 | researched: about 80 ms for each picture on this Pi |
| Visual SLAM | 🔴 | researched: not proven to fit a Pi 4 |
| Places as Gaussian splats | 🔴 | researched on 28 December 2026, nothing run: record on the machine with the camera, train on the workstation from colour and depth. The splat is to grow while the robot moves: a producer for that was researched on 29 December 2026, nothing run. The one found ready for ROS 2 closes no loops and holds 60,000 Gaussians; proposed are poses from RTAB-Map and a small mapper of our own, each route with a one-day trial in `TODO.md` |
| A splat from the camera | 🟡 | `tools/splat`, since 1 January 2027: records the D455 for a second and makes one Gaussian for each depth pixel with a colour. One real recording gave 173,689. The reader of the viewer and `hexapod_voxelise` take it, and its ceiling lies level. The owner saw it drawn on 1 January 2027, dark, as the room was; a recording with the lights on followed on 2 January, not yet looked at. One viewpoint, not trained, not aligned to the robot, see [doc/splat-from-camera.md](doc/splat-from-camera.md) |
| Splats in the viewer | 🟡 | since 1 January 2027 the Linux and the Windows program take a splat from a file and hand it to GDGS v3.3.0, when started for it: then they draw with Forward+, and otherwise with OpenGL as before. The owner saw one drawn in the Windows program on 1 January 2027, a dark one of a dark room; its shape and the look of the robot under Forward+ nobody has judged. The plugin hung the Intel graphics here, so the viewer asks for a graphics card of its own. In the trial of the plugin alone the workstation drew 1M splats at 372 fps, see [the results](docs/research/09h-gdgs-trial-results.txt). Nothing aligns the splat with the robot. The web page has none of it, and will not get GDGS: tried in the owner's browsers, 300k splats turn at 9 fps in Opera and 0.7 fps on the iPhone. Points instead, in a trial page on 2 January 2027: 500k at 59 fps in Opera and 60 fps on the iPhone, where the owner reloaded the page before its end. Since then the viewer shows points, see the next row |
| The points of a room in the viewer | 🟡 | since 2 January 2027: `tools/splat` makes coloured points of a recording of the camera, the gateway serves the file when `HEXAPOD_POINTS_FILE` names one, and the switch `points` shows them in the web page and in the programs, with their date. The real recording gave 174,172. One viewpoint, not live, not aligned to the robot. **Nobody has seen them drawn in the viewer**, see [doc/points-from-camera.md](doc/points-from-camera.md) |
| Voxels and mesh from the splat | 🟡 | `hexapod_voxelise` turns a splat into a collision mesh, in one full pass, since 29 December 2026: tried on made-up splats only, on Linux only. In a made-up room most of a rough floor came out as invented, which has to be settled before a navmesh, see [doc/voxel.md](doc/voxel.md). The incremental version is designed, not built; `splat-transform` itself was not run |
| Paths and goals from the client | 🔴 | decided, nothing built but the step, which can be set: click a goal; the LattePanda is the fallback. The gait cannot follow a path yet |
| Write path of the gateway | 🟡 | a client of the local network or Tailscale can arm, stop, set the gait, its speed and the step and slow the servos down, without a password; a stop wins, and no client can send a pose. Tried on 28 December 2026 with the real bridge, gait and servo nodes against simulated boards, from a desktop window and a web page, on a ROS domain of its own. **Not on the robot and not in the services**, which run an older, read-only image. Arming needs a stream of poses, from Maya or, where switched on, from the walk |
| Arming, stop and speed limit | 🟡 | checked against simulated boards; not on the robot |
| Raspberry Pi 4, Debian 12 | 🟡 | `hexapod-motion` built there in about 1 h 15 min, in about 25 minutes the second time with the cache warm, and runs healthy with the joypad, bridge and gait, servos switched off by choice; never run with the servos on. The camera is on it since 29 December 2026 |
| URDF model | 🟡 | tests cover the model and its meshes; seven floating joints, placeholder limits and heavy collision meshes are open, see [TODO.md](TODO.md) |
| Inverse kinematics | 🟡 | `hexapod_model` solves the legs for every step of the walk, and gives the bridge the angles when `HEXAPOD_WALK_FROM_GAIT` is on; the mapping to the servos is unverified on the robot |
| Walking | 🟡 | tripod, ripple and wave in ROS, and the Maya rig follows. Length and height of a step change while it walks, without a stop since 31 December 2026 and so during a drag of the slider as well, within a range worked out and not measured; the real robot cannot follow yet. Since 30 December 2026 it walks without Maya too, off by default, tried with the real nodes and no servos, not in the services. Triangle brings it back to rest: tests only, not tried with the joypad or in Maya. R2, L2, L1, R1, R3 and, since 31 December 2026, the arrows move its body as they move that of the rig, and a walk that a leg cannot follow freezes as it does in Maya, which the dashboard says: tests only, the directions seen by nobody. Since 31 December 2026 Select makes the body follow the tilt of the joypad: tests with made-up samples only |
| CI pipeline | 🔴 | the local checks are the only gate |

## Tests

On 25 December 2026 **all 119 test cases of the four packages that changed passed** in the dev
container, and clang-tidy had nothing to say about the changed files. `hexapod_servomotor` last
ran on 24 December and the others on 22 December, and passed. `colcon test-result` also counts
style checks and CTest entries in its totals. No test touches the hardware.
On 31 December 2026 the cases of `hexapod_logger`, `hexapod_gateway`, `hexapod_gait`, `hexapod_model` and
`hexapod_msgs`, the 51 launch tests of `hexapod_bridge` and those of the viewer ran for the log of the robot,
outside the dev container, on the image of the services. The other cases of `hexapod_bridge` did not run that day.

| Package | Cases |
| --- | --- |
| `hexapod_bridge` | 139 |
| `hexapod_gait` | 149 |
| `hexapod_joypad` | 67 |
| `hexapod_model` | 51 |
| `hexapod_servomotor` | 44 |
| `hexapod_description` | 13 |
| `hexapod_convert` | 73 |
| `hexapod_dashboard` | 39 |
| `hexapod_gateway` | 124 |
| `hexapod_logger` | 137 |
| `hexapod_viewer`, outside `colcon test` | 389 |
| `hexapod_msgs` | 13 |
| `hexapod_perception` | 82 |
| `hexapod_voxel` | 83 |

`hexapod_convert`, `hexapod_gait` and `hexapod_description` ran on 26 December 2026 in the dev
container, `hexapod_convert` against its system libraries. The USD file it writes for this
robot was also read back with OpenUSD 26.11: 218 comparisons with the URDF, none off, and no
finding from OpenUSD's own validators. No physics engine has loaded it.

On 27 December 2026 `hexapod_perception` replaced its style checks, which failed, with 39 gtest
cases in `test_stream`, none of which needs a camera. `colcon test` for `hexapod_perception` and
`hexapod_description` in the robot image that day: **54 tests, 0 errors, 0 failures** —
`test_stream` 39 of 39, `test_urdf` 13 of 13, four of them new, and the two CTest entries. The
first run was 38 of 39 and found a real defect: `StreamNodeName` named a node after the query of
its address. It is fixed, and the test stays. The two packages were compiled for that run from
the sources of the workspace, inside a container of the image, so the 54 include the fix. They
were run once more on the final tree, in the image built from it, with the same result.

clang-tidy was run on `hexapod_perception` that day, outside the dev container: Ubuntu LLVM
18.1.3 in a throwaway container of the image, with the repository's `.clang-tidy`, where the
dev container has LLVM 21. 34 findings in the first run, all fixed; one in the second, fixed;
the third run, on the final tree, has none. The other packages were not analysed in that session.

Later that day the dashboard gained its status, the way walked and the feet, and the depth
preview its obstacles. `colcon test` for `hexapod_dashboard` and `hexapod_msgs`: 62 tests,
0 failures. For `hexapod_perception`: 59 tests, 0 failures, 58 of them gtest cases, 19 new.
clang-tidy, LLVM 18.1.3 again, had no findings in any of the three. The new topics were
checked live on a separate ROS domain with the gait node, and the obstacles against the
camera; neither on the graph of the robot, and neither in a viewer. The change of the
watchdog to both streams was **not run**.

Both were made good on the rebuilt image the same day. The four services ran on the
LattePanda, the servos and the joypad off and the robot standing, and the topics of the
dashboard were read and drawn by the viewer of the time. The watchdog logged that it watches
both streams and that each is delivering. Still open: a colour stream that stops alone, and
the way walked with a robot that walks. On the Pi the second build took about 25 minutes and
`hexapod-motion` was recreated from it, servos still off; the corrected right stick was not
moved there.

Later still the old viewer was removed, the overlay became lines of text and the obstacles a
message of `hexapod_msgs`. `colcon test` for `hexapod_msgs`, `hexapod_description`,
`hexapod_dashboard` and `hexapod_perception`: **132 tests, 0 errors, 0 failures**, and no
finding from clang-tidy, LLVM 18.1.3, in a throwaway container out of which the packages of the
old bridge had been taken first. The two topics were read there from the real nodes, fed a made
up depth picture, and the health check of `dashboard` was seen to fail and to pass. None of it
ran in the services or on the robot: the images were not rebuilt.

On 28 December 2026 the gateway and the viewer were added. `colcon test` for `hexapod_gateway`,
in a container with the dependencies of vcpkg: **45 tests, 0 errors, 0 failures**, 43 of them
gtest cases, and no finding left from clang-tidy 21.1.8, with one check of the analyser off for
the code that calls uWebSockets (`src/hexapod_gateway/src/.clang-tidy`). The viewer has 39 tests
of its scripts and a check of the real window against the real gateway, run by
`scripts/check-viewer.sh`; both passed on Godot 4.8. That check was broken on purpose four ways
and failed each time.

Later that day the viewer got the panels of the mockup and the gateway seven more topics. `colcon
test` for `hexapod_gateway`: **58 tests, 0 errors, 0 failures**, 56 of them gtest cases, and no
finding from clang-tidy 21.1.8. The viewer: 104 tests, 0 failed, and the check of the window, which
now sends a recorded message of every topic and reads what each panel says, passed. Thirteen faults
put into the scripts on purpose, a wrong formula and a wrong sign among them, were each found.
`scripts/check-viewer.sh` passed on the image built from it, in 17 minutes. In its build
stage `hexapod_perception`, whose launch file changed, has 60 tests, 0 failures, 59 of them gtest cases. An earlier build that day
took every core and the watchdog restarted the camera; the build is limited since, the load stayed
below 5.4 and the camera ran on. The services still run the older image.

A test that failed now and then showed that a viewer could freeze in the middle of a picture:
uWebSockets forgets the rest of a long frame sent from its own callback. The gateway now sends
from outside it, and a test that pauses a client sixty times passed 40 runs of 40.

Then the gateway learnt to take commands. `colcon test` for `hexapod_gateway`, `hexapod_gait` and
`hexapod_bridge`: **167 tests, 0 errors, 0 failures**, 84 of them the cases of the gateway. Nine faults
put into its C++ on purpose were each found. The viewer: 120 tests, 0 failed.
`scripts/check-viewer.sh` passed on the image built from it: it now commands the real bridge and gait
node, and is refused from an address that may not. `tools/servo_bench/bench.py` passed. clang-tidy
21.1.8 found nothing in what changed, and six old findings in `message_json.cc` and `test_wire.cpp`,
names that are too short and joined texts, which were left alone.

Two reviews then found that an arm held up on the network could undo a stop, first between the gateway and the
bridge, then between the viewer and the gateway, and that a second stop waited for the first. The bridge now
hands out tickets for arming, the viewer sends the one it held at the press, and the gateway sends every stop at
once. `colcon test` for the eight packages that use `hexapod_msgs`, itself included: **395 tests, 0 errors, 0
failures**. Of 34 faults put into the bridge, the gateway and the viewer on purpose, each was found. The viewer: 135
tests, 0 failed. `bench.py` and `scripts/check-viewer.sh` passed. With the real bridge and simulated boards, an
arm that was held back on a connection its viewer had left was refused after a stop on another
connection; so were tickets from before a stop of the joypad and older than a second. None of it has run on
the robot, in the running services, or over a radio link that really broke.

In the evening the viewer got its layers `Depth` and `IR`. `colcon test` for `hexapod_perception` and
`hexapod_gateway`: **194 tests, 0 errors, 0 failures**, 189 of them cases. The viewer: 151 tests, 0 failed.
Three faults put into the C++ on purpose were each found. `scripts/check-viewer.sh` passed: its window asks the real
gateway for both layers and shows recorded pictures of each. **The compilation inside it was left out that time**,
because the watchdog had restarted the camera again and again during builds on that machine: the image took the two changed
packages from the container they were tested in, and the rest from the image of the same day. clang-tidy 21.1.8 has no finding in what
changed. The layers were also seen over the running camera; the services still run the older image.
Afterwards `hexapod.launch.py` was started in isolated containers without devices: with every switch off, with only
servos and camera off, and with the preview and the gateway. `test_robot_launch` now checks what each switch starts and
that the arguments of the depth reach the nodes. **Not started: the launch file from an image built of this branch.**

On 29 December 2026, with one list of camera profiles, the check of the declared rate and the comparison of the two CPU weights:
`hexapod_perception` and `hexapod_bridge`, **198 test cases, 0 failures**, 111 and 87, and no finding from clang-tidy 18.1.3. With the real
MediaMTX and ffmpeg and a made-up camera at 15 a second, the stream node warned when told 30 and was silent when told 15.

The same day `hexapod_voxel` was added. `colcon test` for it, in a container of the robot image: **84 tests, 0 errors, 0
failures**, 83 of them gtest cases, and no finding from clang-tidy 18.1.3. 26 faults put into the C++ on purpose were
each found, one of them only after its test was made stricter. A made-up room of a million Gaussians took 15.5 s at 2 cm
on the busy LattePanda, 5.1 s with a box around the room. No real splat, no Windows, no Godot yet.

Also that day the step of the walk could be set from a client. `colcon test` for `hexapod_msgs`, `hexapod_gait`, `hexapod_bridge`,
`hexapod_gateway`, `hexapod_dashboard` and `hexapod_description`, in a container of the robot image: **337 tests, 0 errors, 0 failures**,
328 of them cases. The viewer: 186 tests, 0 failed. 23 faults put into the engine, the node, the bridge, the gateway and the
viewer on purpose were each found. The check of the real window set the step of the real gait node through the real gateway and was
refused one outside its range; it ran from the same `check.sh` as `scripts/check-viewer.sh`, but without building an image, which was not
allowed there. `tools/servo_bench/bench.py` passed on the
second run; the first ended with "the bridge did not start" on the loaded machine, and why was not found. clang-tidy 18.1.3 has no finding
left in the new code, and four in older lines of `hexapod_gateway` (`message_json.cc`, `test_wire.cpp`).
**Not tried: the robot, Maya, a browser and the Windows program**, and nobody saw the two sliders on a screen.

A review of that change found that a new length made the base leap: by up to 0.13 m/s faster or 0.17 m/s slower from one tick to
the next. It stops first and eases in now, and stays within 0.017 m/s. `colcon test` for `hexapod_gait` after it: **52 tests, 0 errors, 0 failures**, 50 of them cases. A new
gait and a stick thrown the other way still change the speed by up to 0.20 m/s at once, as before: see `TODO.md`.

Last of that day, the depth was laid over the colour picture on the station. `colcon test` for `hexapod_perception`, `hexapod_gateway` and
`hexapod_bridge`, in a container of the robot image: **356 tests, 0 errors, 0 failures**, 349 of them cases. The viewer: 187 tests, 0
failed, and its window passed the check against the real gateway, run from the same `check.sh` as `scripts/check-viewer.sh` without
building an image. The faults put into the unit, the node, the launch files and the viewer on purpose were each found, one only after its test was made
stricter. Against the aligned depth of the camera node, on four recorded pictures, 99.3 to 99.5 % of the pixels agree once the distortion
of the lens is left out as there; why it is kept is in `doc/vision.md`. **Not tried: the live camera, the running services and an image built of this branch**, which
needs one more package.

On 30 December 2026 the infrared picture was laid over the colour picture too, by the places of the depth. `colcon test` for
`hexapod_perception`, `hexapod_gateway` and `hexapod_bridge` in a container of the robot image: **364 tests, 0 errors, 0 failures**, 357 of
them cases. The viewer: 198 tests, 0 failed. `scripts/check-viewer.sh` failed on a wrong
expectation in the check itself; corrected, the check passed in the same image, which was not built again. On three recorded pictures about 60 % of it is filled; the
rest is a hole, drawn in violet. **Not tried: the live camera and the running services.**

The watchdog of the camera got the gyroscope to watch. `colcon test` for `hexapod_perception` in a container of the robot
image: **157 tests, 0 errors, 0 failures**, 153 of them cases. The real launch file ended when made-up samples stopped, and did not when none
had come or the IMU was off. **Not tried: a camera, and the Pi.**

Also that day the robot learnt to walk without Maya, behind a switch that is off. `colcon test` for `hexapod_model`,
`hexapod_dashboard` and `hexapod_bridge` in a container of the robot image: **212 tests, 0 errors, 0 failures**, 206 of them cases, and
no finding from clang-tidy 18.1.3. In every gait and eight ways to walk, the feet of the
URDF turned by the angles of the walk come within 0.1 mm of where the walk puts them. The faults put in on purpose were each found. The real nodes walked by a made-up joypad with no
servos, and `tools/servo_bench/bench.py`, which now hands the robot from Maya to the walk and back, passed, both in containers without a network.
**Not tried: the robot, a real joypad, Maya, the running services, and nobody has seen the 3D robot walk this way.**

The viewer got the guide of the joypad, and its robot learnt to walk over the ground. `colcon test` for `hexapod_gateway` in a container of the
robot image: **122 tests, 0 errors, 0 failures**, 120 of them cases. The viewer: 226 tests, 0 failed, and its window passed `check.sh` against the
new gateway, the real bridge and the real gait node; `scripts/check-viewer.sh` was not run, and `check.sh` not again after the last change of `robot_motion.gd`. The real gait, model, bridge and dashboard nodes
walked by a made-up joypad with moves of the body, and what the gateway sent was recorded: drawn from it, no standing foot slides more than 2.8 mm, and
22.8 mm when the angles are not matched with their moment of the walk. **Not tried: a browser, a phone, the real joypad and the running services.**

The sliders of the walk act while they are dragged since that day, and a button puts the step and the speed back. `colcon test` for `hexapod_model`,
`hexapod_gait` and `hexapod_gateway` in a container: **288 tests, 0 errors, 0 failures**. The viewer: 243 tests, 0 failed, and its window passed
`check.sh` against the new gateway, the real bridge and the new gait node. Eight drags of a second each, all on the busy LattePanda, from the first move
to the first changed step in the `gait` feed: 1.05 to 1.19 s before and 0.07 to 0.08 s now at rest, 1.47 to 1.67 s and 0.53 to 0.67 s while it
walks, where a new length waits for the feet. Nine or ten changes were sent for each and none refused. The last value was in the feed 0.02 to 0.09 s after
the finger lifted at rest, and 0.15 to 0.42 s walking. **Not tried: a finger, a phone, a browser, a slow link, the robot and the running services**;
`scripts/check-viewer.sh` was not run.

On 31 December 2026 one button took the place of `STOP` and `Arm`. The viewer: 297 tests, 0 failed, with those of the log, and its window passed `check.sh` against the new gateway, the
real bridge and the gait node, with presses on the button by made-up events: two in a hurry, one right after an arm, one that slid off, one the window lost, and a second finger beside a first,
also with each list and the menu of the address open. 73 faults put into the viewer
on purpose were each found, eight only after their test was made sharper. The drawn window, 1440×900 with a mouse and 375×720 with touch, both made up, armed and stopped a real bridge that
followed the walk, without a servo node: the button kept its place and size. The page in Chromium, with made-up touches: a cancelled one sent nothing, a tap sent an arm, and a second finger on `STOP`
stopped, also with the gait list open, which the versions before did not do.
**Not tried: a finger, a phone, Safari, the robot and the running services**; `scripts/check-viewer.sh` was not run.

The guide of the joypad shows the joypad since that day, each control in its place. The viewer: 312 tests, 0 failed, and its window passed `check.sh` against the
gateway, the bridge and the gait node of the image. The tests lay the drawing out at every ninth width from 300 to 1300: no two labels, places or lines meet. 26
faults put in on purpose were each found. The drawn window was looked at in five sizes, from 1440×900 to a phone in both directions, with a recorded joypad.
**Not tried: a browser, a phone and the real joypad**; `scripts/check-viewer.sh` was not run.

On 31 December the walk learnt to take a new length of the step without stopping. `colcon test` for `hexapod_model`, `hexapod_gait` and
`hexapod_dashboard` in a container: **211 tests, 0 errors, 0 failures**; the tools for Maya: 180 tests, OK. In the engine alone, a drag of 3 s over
the whole range covered 1.2, 0.9 and 0.4 cm before, in the tripod, the ripple and the wave, and covers 33, 24 and 9 cm now. With the length left alone
the walk is the same to the last bit, over 60 000 ticks of a stick thrown about with each of three lengths. **Not tried: the viewer against the new walk,
the running services, Maya, the robot and its servos.**

On 31 December Select became the switch by which the body follows the tilt of the joypad. `colcon test` for `hexapod_msgs`, `hexapod_joypad`, `hexapod_gait`,
`hexapod_dashboard`, `hexapod_logger`, `hexapod_gateway` and `hexapod_bridge`, in a container with the dependencies of the system: **633 tests, 0 errors, 0 failures**, 616 of them cases. The viewer: 299 tests, 0 failed, and
its window passed `check.sh`, run by hand, against the new gateway, the real bridge and the gait node. The tools for Maya: 180 tests, OK. 39 faults put into the code of the joypad and of the walk on purpose were each found, four only after their tests were made sharper.
The accelerometer was made up in all of this. **Not tried: a real joypad, so neither the reading of its device nor which way its axes point; the new row of the guide seen by eye; the running
services; the robot and its servos.**

Later that day a review let the tilt go on only while the armed robot follows the walk, and end when Maya takes over, when the values of the sensor stand still for 3 s and when a second
joypad is there. `colcon test` for `hexapod_joypad`, `hexapod_gait`, `hexapod_dashboard` and `hexapod_bridge`: **395 tests, 0 errors, 0 failures**; the viewer 299 and
the tools for Maya 180, all passed, and `check.sh` of the viewer. 25 faults put in on purpose were each found. The real bridge, gait and model nodes went through arming, Maya taking over and falling silent, and a stop, with a joypad and a Maya that were made up and
no servo node. The two joypads were a made-up folder, and the frozen sensor made-up samples.

Together with the drawing of the joypad, where the tilt has its place between the handles and is lit only while the body follows, `colcon test` for `hexapod_msgs`, `hexapod_joypad`,
`hexapod_gait`, `hexapod_dashboard`, `hexapod_logger`, `hexapod_bridge` and `hexapod_gateway`: **648 tests, 0 errors, 0 failures**, 631 of them cases. The viewer: 314 tests, 0 failed, and `check.sh` passed.
The guide was looked at in two rendered pictures, 1440x900 and 375x720. **Not tried: whether the mode ends for a joypad on a table.**

With poses of Maya the 3D robot now moves its body over standing feet. The viewer: 342 tests, 0 failed, and `check.sh` passed. It was held against 66 poses of the log of the robot
in which the body was moved in the rig, and 49 in which one foot was: with the first no foot is more than 0.4 mm from its place, up to 93 mm before. 39 faults put in on purpose were each found,
some only after a test was added or sharpened. Feet lifted straight up, one, two or three that stand apart, leave the body within 1.5 mm; with a whole side or four feet up it ends level and says that feet can slide.
Two poses were looked at in rendered pictures, one with three feet up. **Not tried: Maya itself, the running services, a browser and a phone**; `scripts/check-viewer.sh` was not run.

On 31 December the arrows learnt to push the body of the walk. `colcon test` for `hexapod_msgs`, `hexapod_model`, `hexapod_gait`, `hexapod_dashboard`, `hexapod_logger`,
`hexapod_bridge`, `hexapod_joypad` and `hexapod_gateway`, in a container with the dependencies of the system: **710 tests, 0 errors, 0 failures**, 690 of them cases. The viewer: 316 tests, 0 failed, and
`check.sh` passed. The tools for Maya: 183 tests, OK. 28 faults put in on purpose were each found.
The real gateway, bridge, gait and model nodes walked under a pushed body with a made-up joypad and no servo node; the test of the viewer that no foot slides draws that recording.
**Not tried: a real joypad, the way of the arrows seen by eye in the viewer or in Maya, the running services, the robot and its servos.** A body pushed that far comes to the edge of its
standing feet, see [doc/gait.md](doc/gait.md#how-close-the-body-comes-to-the-edge-of-the-feet).
Together with the logger that fetches its messages, `colcon test` for `hexapod_msgs`, `hexapod_description`, `hexapod_model`, `hexapod_gait`, `hexapod_logger` and `hexapod_gateway`:
**501 tests, 0 errors, 0 failures**, 487 of them cases, and the viewer: 316 tests, 0 failed.
With the body of Maya's poses and the arrows in one tree, `scripts/check-viewer.sh` passed: 344 tests of the viewer, 0 failed, the real window against the real gateway, and its commands.

The same day the panel of Maya learnt to stay on when the rig asks a joint for more than its servo can do (the owner's decision): it goes on sending the last pose that was valid, names the joint at the top and
in red in the table, and follows the rig again by itself. No angle is clamped, and every other failure switches it off as before. The tools for Maya: 204 tests, OK; each new behaviour was seen failing
for a fault put in on purpose. The files are on the workstation. **Not tried: Maya itself, `integration_test.py` included, and no pose was sent to a robot.**

On 31 December the feet of the 3D robot stopped sliding after a gap in the messages. Gaps of 100, 250, 400, 550 and 1000 ms, of `gait`, of `joints`, of both and of everything, lost or late in a burst, were
cut into three recordings. In a separate run at 16 phases of 2.5 s, whose script is not in the repository, the furthest any standing foot slid was **3.2 mm**, and 112 mm before at two of these phases. `test_gaps.gd` has one phase for each length and allows 4. The third recording is new, tripod and wave
under a pushed body, by the real gateway, bridge, gait, model and dashboard nodes with a made-up joypad and no servo node. The viewer: 376 tests, 0 failed, and `check.sh` passed. Eleven of the new
tests failed on the code before, and 43 faults put in on purpose were each found, some only after a test was added. **Not tried: a phone, a browser, a real link with gaps, and a walk faster than speed 1.**
By the owner's decision of the same day `NOT LIVE` now stands over the robot when messages have been missing for 0.3 s, and for 1 s at least, where the review had asked for 1 s of silence first.

On 1 January 2027 the programs learnt to take a splat, drawn with Forward+ when they are started for one. The viewer: 393 tests, 0 failed, and `scripts/check-viewer.sh` passed; 45 faults put in on purpose were each
found, three only after cases were added. That check draws nothing. An earlier state of the same day was looked at by hand, in the Linux project: Forward+ on the Intel graphics of the LattePanda,
`gl_compatibility` on its processor, and the web page in Chromium, whose picture did not change by one pixel. **Not tried: a splat on the screen, the Windows program and its `.bat`, any graphics card with its own memory, and the
light of the robot with a splat by the owner's eye.**

The same day `tools/splat` made a splat of the real D455, and no window drew it. `colcon test` for `hexapod_perception`, in the image of the viewer check: **200 tests, 0 errors, 0 failures, 0 skipped**, 42 of them for
the splat, among them the reader of the viewer and `hexapod_voxelise`; clang-tidy was not run, as no C++ changed. 35 faults put in on purpose were each found, one of them, a splat upside down
in `hexapod_voxelise`, only after its test was made stricter. After a review the converter no longer writes into the recording or over a file unasked: four more tests, the 46 of the splat pass there, the rest
of the package was not run again, and eight more faults were each found. **Not tried: the splat on a screen, and any distance in it against a tape.**

On 2 January 2027 the points of a room came into the viewer. `colcon test` for `hexapod_gateway`, in a container of the image: **140 tests, 0 errors, 0 failures, 0 skipped**; no finding of clang-tidy, LLVM 18,
in the new files. The viewer: 412 tests, 0 failed, and `scripts/check-viewer.sh` passed, with the points fetched by the real window from the real gateway. The tools for points and splats: 59 tests passed in the same image; the rest of
`hexapod_perception` was not run again. Of 59 faults put in on purpose 56 were found; of the other three one became a test, and two change nothing, as another check holds the same. The points of the real recording went through gateway and viewer without a window, and are
byte for byte those the owner looked at in the trial page. **Not tried: the points on any screen, in a browser or on a phone, and `HEXAPOD_POINTS_FILE` in the running service.**

On 2 January 2027 the Maya rig learnt to follow the tilt of the joypad. `colcon test` for `hexapod_bridge` and `hexapod_gait`, in a container with the dependencies of the system: **299 tests, 0 errors, 0 failures**, 293 of them cases, and clang-tidy 18 found nothing in the two files of the bridge that changed.
The tools for Maya: 239 tests, OK, and the viewer, where one line of help changed: 393 tests, 0 failed. The mode of the panel and that of the robot, `TiltMode` and `BodyMoves` in C++, went through the same
20 000 made-up ticks with every leg in reach: never one on and the other off, and the body in the same place to a millionth of a millionth of a degree. 42 faults put in on purpose were each found, six only after the tests were made sharper.
After a review a way back that a leg holds is given up after a second when the joypad is silent: it was pending for ever, and moved the rig whenever the leg came free.
The real bridge sent a made-up tilt on port 5557, and the panel from before it read those messages without a fault.
**Not tried: Maya itself, `integration_test.py` included, a real joypad, and so which way the rig leans, and the running services.**

A lesson of 29 December: `pre-commit run --all-files` sees tracked files only. Six new files of
`hexapod_perception` and four words were committed unchecked, and corrected afterwards.
Stage new files first. The LattePanda has no git hook installed at all.

`pipx run pre-commit run --all-files` passes every hook on the files of this change. Three
hooks — `shebang-executable`, `black`, `flake8` — fail on files under `docs/research/scratch/`
that predate it and were left alone.

The URDF was also read with `check_urdf`, `kdl_parser` and
`robot_state_publisher` 3.3.4: one tree of 26 links and 25 joints, 18 revolute and 7 floating.

The Maya panel has its own tests, outside `colcon test`: on 25 December 2026 its 98 unit
tests and its 96 checks in standalone Maya 2025 and 2026 passed. The three gaits of the real
engine were also played on the rig, in six directions: no leg was out of reach and no standing foot
slid by more than 0.0003 cm. `tools/servo_bench/bench.py`, which runs both nodes against simulated
boards, passed on 24 December, and since then as told above.

On 30 December 2026 Triangle was made to bring the walk back to rest. `colcon test` for `hexapod_gait`, in a container of
the robot image: **61 tests, 0 errors, 0 failures**, 59 of them gtest cases, and no finding from clang-tidy 18.1.3. The unit
tests of the Maya panel: 105, none failing; its test inside Maya was not run.

For the worked-out mapping, the same day: `colcon test` for `hexapod_bridge` with **136 tests, 0 errors, 0 failures**, and the
unit tests of the panel, 153, none failing. `bench.py` now also starts a bridge without a servo node, lets it follow worked-out poses, and
then starts one: they no longer reach `joint_command`, and no servo is written. Two of the last three runs passed all 54 checks. The third
missed "the robot is moving before freezing the bridge", from a [stall that was there before](TODO.md#maya-link). Nothing of it was tried in Maya, on the robot or with its dashboard.

## Camera

Measured on 24 December 2026 on the robot, with the D455 on a USB 3 port. Details and
method are in [the vision notes](doc/vision.md).

| Stream | Asked for | Delivered |
| --- | --- | --- |
| Colour, 640×480 | 30 Hz | `██████████` 30.0 Hz |
| Depth, 848×480 | 30 Hz | `██████████` 29.8 Hz |
| Depth aligned to colour | 30 Hz | `██████████` 29.8 Hz |

Measured on 27 December 2026 on a LattePanda 3 Delta, in a privileged test container, with the
processor held at 400 MHz of 2900 by a thermal limit, so every figure is pessimistic:

| Stream | Asked for | Delivered |
| --- | --- | --- |
| Colour, 640×480 | 30 Hz | `██████████` 30.0 Hz |
| Depth, 848×480 | 30 Hz | `██████████` 29.1 Hz, 23 of 745 pictures lost |
| Infrared, left and right | not recorded | 27.4 Hz |
| Gyroscope | not recorded | 200.1 Hz |
| Accelerometer | not recorded | 63.6 Hz |

That day the camera also **stopped for about 49 minutes** after two corrupted frames, with its
node still running. It stalled again that afternoon, the colour stream first, with the
processor no longer throttled. The cause is not known, and the kernel log shows the first was
not a replug; a watchdog now restarts the service. Aligned depth, in the first table, is off by default since
then.

With the rebuilt image, librealsense 2.59.2 and everything on that one machine:

| Read through a WebSocket bridge, since removed | Delivered |
| --- | --- |
| Colour preview, JPEG | `██████████` 30.0 of 30 a second, 2.94 MB/s |
| Depth preview | `█████████░` 4.7 of 5 a second, 0.96 MB/s |
| Infrared, compressed | `██████████` 30.0 of 30 a second, 3.40 MB/s |
| Full depth, for comparison | `██████░░░░` 16.5 of 30 a second, 13.4 MB/s |

## Next

Measuring the mapping of the 18 joints, and the bench test of the update speed. Both need
the robot, with the body supported. The full list is in [TODO.md](TODO.md), and what has
already changed is in [CHANGELOG.md](CHANGELOG.md).

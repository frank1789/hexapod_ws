# Changelog

Notable changes, newest first. Nothing has been tagged yet, so everything since the
move to ROS 2 is under `Unreleased`.

Add an entry in the same change as the code. Before running `cz bump`, save the
`Unreleased` section: the command replaces it with a list generated from the commit
subjects.

## Unreleased

### Added

- `hexapod_dashboard`: the robot in Foxglove. `joint_states` under the names of the URDF, so
  the model moves with the pose asked of the servos; an overlay for the picture of the camera
  with the heading, the gait, the sticks and whether the robot may move; and a bridge on port
  8765 that a viewer can read and cannot write to. Off by default, `HEXAPOD_WITH_DASHBOARD=true`
  starts it. The layout is `tools/foxglove/hexy.json`. See `doc/dashboard.md`
- `hexapod_convert`, a command-line tool that will convert the description of the robot
  between URDF, USD and FBX. `inertia` derives the mass, centre of mass and inertia of every
  link from its meshes, and `usd` writes the URDF as one USD text file with the UsdPhysics
  schema, for a walking robot or one on a stand. See `doc/convert.md`
- `assimp` and `pugixml` in `vcpkg.json`, with `kubazip` held at 0.3.16: the archive of the
  0.3.14 in the baseline no longer matches its hash
- `hexapod_gait`, the walking cycle in ROS, with three gaits: tripod, ripple and wave. L3
  pressed in goes to the next one, and so does **Gait** in the Maya panel. See `doc/gait.md`
- The walk goes out on ZeroMQ port 5558, and a change of gait or speed arrives on 5559
- The joypad sends L3 and R3 pressed in, in `joypad/state` and on port 5557. They were the
  only two buttons missing
- The Maya rig walks: L3 walks and turns, Square and Circle walk sideways. The walk moves
  `Base_main_secondary_ctrl`, and the panel shows how far the robot is from its start. The
  arrows now move the body, as L3 did
- L1 and R1 now turn the Maya rig, and R3 left and right tilts it sideways: they were the
  other way round
- **Rig speed** in the Maya panel: how fast the joypad moves the rig, from 5% to 200%. 100% is
  3 times as fast as before
- How far a stick leans now multiplies the speed of the Maya rig along a curve: almost 0
  just past the dead zone, 1 at full lean. `stick_curve` in `link_config.json` sets it
- Vision notes: what the D455 delivers on the robot, which detectors a Pi 4 can run, and
  the plan for object detection, visual SLAM and Gaussian splatting
- Vision notes: how to update the firmware of the D455, now at 5.17.3.10, and why its IMU is
  not published yet
- Maya panel in `tools/maya`, which moves the rig with the joypad and sends the pose of
  the rig to the bridge, with simulators to try it without the robot
- The Maya panel shows the joint angles of the rig before anything is sent
- Optional `link_local.json`, which gives the Maya panel the addresses of a workstation
- Joypad state published as JSON on ZeroMQ port 5557, for the Maya rig to follow,
  with the `JoypadState` message and the `joypad_endpoint` parameter
- Arming: the robot moves only after `start` on the joypad or the `~/arm` service, and
  `playstation`, `~/stop`, silent poses or a restarted node stop it until it is armed again
- Speed limit for every joint, `max_joint_speed_deg_s`: the robot approaches a pose
  instead of jumping to it
- Update speed that can be tuned: `stream_write_interval_ms` on the robot,
  `write_interval_ms` in the ZeroMQ message, and **Robot update interval** in the Maya
  panel. The robot keeps a floor of its own, `min_write_interval_ms`
- `calibrate_mapping.py`, which measures on the robot the mapping the Maya panel needs
- `tools/servo_bench`, which runs the real nodes against two simulated servo boards
- What is known about the HXT12K servos, and a bench procedure, in `doc/servos.md`
- `hexapod_bridge`, which drives the joints from Maya or Blender over ZeroMQ
- Intel RealSense D455 support in `hexapod_perception`, with a permission check
- Camera streaming over RTSP, HLS and WebRTC, with depth shown as a heatmap
- `hexapod_model`, the forward and inverse kinematics of the six legs, configured in
  `legs.lua`. Nothing connects it to the servos yet
- RViz configuration, and a browser desktop in the dev container to run it without a
  GPU
- Container image and `compose.yaml` for the robot, and a `dry` profile that needs
  no hardware
- Switches to start without the servos, joypad, bridge, camera or streaming
- Setup script for the Raspberry Pi 4B and 5
- Tests that run without the robot, git hooks, and clang-tidy during the build
- Constitution in `CLAUDE.md`, and the `TODO.md`, `SECURITY.md`, `CHANGELOG.md` and
  `STATUS.md` project files

### Changed

- The walk is half as fast and its steps are longer: 10 cm in 0.33 s instead of 8 cm in
  0.13 s. At full speed ripple does 15 cm/s, tripod 20 and wave 6. A node started without a
  `gait` setting now walks in ripple, as `gait.yaml` already asked
- In the Maya panel R2 and L2 raise the body by up to 5 cm and lower it by up to 6, instead of
  2 cm each way. Lowered fully, 3 cm stay between the body and the ground
- The Maya rig follows the walk of the Raspberry Pi instead of making its own, so it needs
  the new image of the robot to walk. The walk starts with ripple. At
  full speed ripple does 30 cm/s, tripod 40 and wave 12, instead of 6; **Rig speed** can double it.
  The arrows move the body at 12 cm/s instead of 4
- The walk starts, stops and turns back gradually
- **Breaking:** the workspace runs on ROS 2 (Jazzy) instead of ROS 1 Noetic
- **Breaking:** the generic `joy` node replaces the ROS 1 `ps3joy` driver
- **Breaking:** the servo node no longer goes to rest when it starts. Its outputs stay
  off until the robot is armed, so it needs the bridge
- **Breaking:** using the joypad no longer freezes the stream. `override_timeout_ms`,
  `thumbstick_deadzone`, `write_rate_hz` and their variables are gone; `stream_timeout_ms`
  is new
- `settle_time_ms` is the pace of the move to rest only
- The servo node validates its configuration and stops with an error instead of
  continuing on a guess
- vcpkg is the first source of the C++ dependencies, with their versions pinned
- LuaJIT runs the Lua scripts when it is installed, so they must stay Lua 5.1
- `compose.yaml` moved to the root of the workspace

### Fixed

- A foot no longer drags as it lands or lifts: it was about 16 mm in every step of the Maya rig
- Left and Right of the arrows were swapped in every joypad message, so the arrows moved the
  Maya rig the wrong way sideways. `joypad/button` also swapped L3 with R3 and L2 with R2
- The README said that the robot must run Ubuntu. Raspberry Pi OS Bookworm works too, in
  the container, and the README now says how
- Build without vcpkg: the fetched cppzmq header is on the include path
- Container access to the I²C, input and video devices of the host
- Container health check, including on a loaded Raspberry Pi
- Delay before the servo node restarts after an I²C failure
- L3 moved the Maya rig the wrong way round, on both axes
- The Maya panel offered the invented test mapping for the real robot, and then refused it.
  It now picks the mapping from the robot address
- `hexapod_joypad.launch.py` waits before restarting the servo node, as the other launch
  files do
- Camera profile names that did not exist

## Before the changelog

The ROS 1 version, from 2021 to 2023, is only in the git history.

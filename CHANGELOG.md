# Changelog

Notable changes, newest first. Nothing has been tagged yet, so everything since the
move to ROS 2 is under `Unreleased`.

Add an entry in the same change as the code. Before running `cz bump`, save the
`Unreleased` section: the command replaces it with a list generated from the commit
subjects.

## Unreleased

### Added

- Vision notes: what the D455 delivers on the robot, which detectors a Pi 4 can run, and
  the plan for object detection, visual SLAM and Gaussian splatting
- Maya panel in `tools/maya`, which moves the rig with the joypad and sends the pose of
  the rig to the bridge, with simulators to try it without the robot
- The Maya panel shows the joint angles of the rig before anything is sent
- Optional `link_local.json`, which gives the Maya panel the addresses of a workstation
- Joypad state published as JSON on ZeroMQ port 5557, for the Maya rig to follow,
  with the `JoypadState` message and the `joypad_endpoint` parameter
- `hexapod_bridge`, which drives the joints from Maya or Blender over ZeroMQ. Using
  the joypad freezes the stream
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

- **Breaking:** the workspace runs on ROS 2 (Jazzy) instead of ROS 1 Noetic
- **Breaking:** the generic `joy` node replaces the ROS 1 `ps3joy` driver
- The servo node validates its configuration and stops with an error instead of
  continuing on a guess
- vcpkg is the first source of the C++ dependencies, with their versions pinned
- LuaJIT runs the Lua scripts when it is installed, so they must stay Lua 5.1
- `compose.yaml` moved to the root of the workspace

### Fixed

- Build without vcpkg: the fetched cppzmq header is on the include path
- Container access to the I²C, input and video devices of the host
- Container health check, including on a loaded Raspberry Pi
- Delay before the servo node restarts after an I²C failure
- Camera profile names that did not exist

## Before the changelog

The ROS 1 version, from 2021 to 2023, is only in the git history.

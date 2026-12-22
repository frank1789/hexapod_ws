# Changelog

Notable changes, newest first. Nothing has been tagged yet, so everything since the
move to ROS 2 is under `Unreleased`.

Add an entry in the same change as the code. Before running `cz bump`, save the
`Unreleased` section: the command replaces it with a list generated from the commit
subjects.

## Unreleased

### Added

- Joypad state published as JSON on ZeroMQ port 5557, for the Maya rig to follow,
  with the `JoypadState` message and the `joypad_endpoint` parameter
- `hexapod_bridge`, which drives the joints from Maya or Blender over ZeroMQ. Using
  the joypad freezes the stream
- Intel RealSense D455 support in `hexapod_perception`, with a permission check
- Camera streaming over RTSP, HLS and WebRTC, with depth shown as a heatmap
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
- `compose.yaml` moved to the root of the workspace

### Fixed

- Build without vcpkg: the fetched cppzmq header is on the include path
- Container access to the I²C, input and video devices of the host
- Container health check, including on a loaded Raspberry Pi
- Delay before the servo node restarts after an I²C failure
- Camera profile names that did not exist

## Before the changelog

The ROS 1 version, from 2021 to 2023, is only in the git history.

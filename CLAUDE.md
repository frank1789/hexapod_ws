# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

ROS 2 workspace for a 18-DoF hexapod robot (6 legs × coxa/femur/tibia), driven by a PS3 joypad and
actuated through two Adafruit PCA9685 PWM boards over I²C on a Raspberry Pi.

Everything is ROS 2 (`ament_cmake` + `rclcpp`). The workspace was ported from ROS 1 Noetic on the
`feature/upgrade-ros-2` branch; no catkin/roscpp code remains. The ROS 1 history is still in git if
you need to compare behaviour.

## Build & run

The supported environment is the dev container (`.devcontainer/`, Ubuntu 24.04 + ROS 2 Jazzy).
`ROS_DISTRO` is exported inside the image, so nothing below hard-codes a distro.

```sh
./build_exapod.sh                              # colcon build of the whole workspace (Release)
colcon build --symlink-install --packages-select hexapod_servomotor   # single package
source install/setup.bash

ros2 launch hexapod_joypad hexapod_joypad.launch.py                   # joy + remapper + servos
ros2 launch hexapod_joypad hexapod_joypad.launch.py with_servos:=false  # no I²C hardware needed
ros2 launch hexapod_servomotor hexapod_servomotor.launch.py
ros2 launch hexapod_description display.launch.py                     # RViz + joint sliders

ros2 run hexapod_servomotor hexapod_servomotor_node --ros-args --log-level debug
```

In containers the robot is four services of `compose.yaml`, all the same image running
`hexapod.launch.py` with different switches, in two profiles: `robot` (`motion`: joypad,
gait, bridge, servos; `camera`: the D455, raw pictures only) and `station` (`streaming`:
MediaMTX and the stream node; `dashboard`: what a viewer reads, the previews, the logger, and the gateway
that serves the Godot viewer on port 8090). **Without a profile
nothing starts.** `scripts/configure-machine.sh` is the entry point: run once on a machine,
it looks at it (a Pi, a RealSense on USB), writes `COMPOSE_PROFILES` and the device GIDs to
`.env`, and plain `docker compose up -d` then starts the right services. Each service is
also a profile of its own name. `scripts/realsense-viewer.sh` runs Intel's viewer and the
`rs-*` tools out of the image; it needs the `camera` service stopped.
All four use the host's network and IPC namespace, so there is no `ports:` list. The
container names are `hexapod-motion`, `-camera`, `-streaming`, `-dashboard`. Two machines
share one ROS graph over a cable (`HEXAPOD_ROS_PEERS`), raw pictures included since 29 December
2026; **servos on have not been tested**. The script then adds `compose.peers.yaml`, whose Fast DDS
profile, `docker/fastdds-peers.xml`, keeps ROS on the wired interface: with a second path no picture arrives.
A profile Fast DDS cannot read opens ROS to the whole network without stopping, so run
`scripts/check-ros-link.sh` after a change to it. See
[doc/docker.md](doc/docker.md).

Upgrading ROS 2 or clang is a one-line change in `.devcontainer/devcontainer.json`
(`ROS_DISTRO`, `LLVM_VERSION`); the Dockerfile derives everything else from those ARGs.

### Dependencies

**vcpkg first, `FetchContent` only when a dependency is not packaged.** `vcpkg.json` is the
manifest; the dev container and `docker/Dockerfile` both bootstrap vcpkg and resolve it once while
the image is built, into `/opt/vcpkg_installed`. `build_exapod.sh` picks the toolchain up from
`VCPKG_ROOT` on its own and falls back to the system packages when vcpkg is absent, so a bare host
and a Pi set up by `scripts/install-raspberrypi.sh` still build.

Every CMake dependency lookup follows the same shape: config package first, then a fetch. Do not
add a `FetchContent` for something vcpkg already carries.

**Neither image installs a manifest dependency from apt on purpose.** `.devcontainer/Dockerfile.ros2`
and `docker/Dockerfile` ask for the same short list — `libi2c-dev` and `liblua5.3-dev`, neither of
which vcpkg can supply — and take the other seven from the manifest. Adding `libfmt-dev` or
`libzmq3-dev` back "so it builds without vcpkg" gives `find_package()` a second, differently
versioned answer and stops the dev container predicting what the robot builds. The system-package
fallback is for a bare host and the Pi, not for the images.

"On purpose" is the operative phrase: `libfmt-dev` 9.1.0 is still in the dev image as a transitive
dependency of `libspdlog-dev`, which ROS itself pulls in. It loses anyway — the vcpkg toolchain
puts `/opt/vcpkg_installed` first, and `fmt_DIR` resolves there — but do not read a `dpkg -l` hit
as proof the policy was broken. Check `build/<pkg>/CMakeCache.txt` for the `*_DIR` value instead.

Two facts about manifest mode, both verified by running it, both easy to get wrong:

- `-DVCPKG_MANIFEST_MODE=OFF` in `build_exapod.sh` and both Dockerfiles does **not** mean the
  manifest is unused. It is resolved once per image, for the whole workspace; `OFF` stops every
  colcon package re-resolving it into its own build directory.
- **The dependency versions are locked in `vcpkg-configuration.json`, not in `vcpkg.json`.** It
  names microsoft/vcpkg as a `kind: "git"` default registry with a fixed `baseline`, so both images
  install the same versions however far master has moved. Bumping the set is a one-line change to
  that baseline. Both Dockerfiles must copy the file next to the manifest — it is read from the
  manifest root, and a missing one silently reverts to whatever master offers.
- **Do not replace it with `builtin-baseline`.** Same intent, and it cannot work here: that one is
  read out of the local `--depth 1` clone, so it fails with
  `failed to git show versions/baseline.json` as soon as master moves past the commit. The git
  registry is fetched into vcpkg's own cache and does not care. Both were tested against the same
  absent commit; only the git registry resolved.

**Architecture, and the CMake both images install.** The vcpkg triplet is derived from `uname -m`,
so x86-64 and arm64 hosts — an Intel Mac, an Apple Silicon Mac, a Pi — need no configuration.

Both Dockerfiles install **CMake from Kitware's apt repository**, not from Ubuntu, and both set
`VCPKG_FORCE_SYSTEM_BINARIES=1`. Those two go together and neither may be changed alone: vcpkg's
port scripts need CMake ≥ 3.31 (`string(JSON ... STRING_ENCODE)`) and Ubuntu 24.04 ships 3.28, so
forcing vcpkg onto Ubuntu's CMake fails every port on *every* architecture, arm64 included. Kitware
publishes `noble` packages for amd64 and arm64 alike, which is what makes one arrangement work on
all three machines. Each `apt-get install` ends in `cmake --version` so the build log records it.

`hexapod_servomotor` needs a Lua runtime, `libi2c-dev` and sol2. **LuaJIT is preferred** — CMake
finds it through pkg-config and defines `SOL_LUAJIT=1` — and the reference interpreter is the
fallback, selected automatically or forced with `-DHEXAPOD_ENABLE_LUAJIT=OFF`. The configure log
says which one was chosen:

```
-- Lua runtime: LuaJIT 2.1.x
```

**Consequence for `config/*.lua`: keep them Lua 5.1.** LuaJIT tracks 5.1, so `//`, `goto`, bitwise
operators and the integer subtype build against the reference interpreter and then fail on the
robot. The `lua-syntax` hook runs `luac5.3 -p`, which accepts 5.3-only syntax — it will not catch
this for you.

### Graphical tools without a GPU

Docker passes no GPU and no X socket into its virtual machine on macOS, so the container carries
its own display: `scripts/start-gui.sh` starts Xvfb, fluxbox, x11vnc and noVNC, and the
`postStartCommand` in `devcontainer.json` runs it. Point a browser at `http://localhost:6080`.
Rendering is Mesa llvmpipe on the CPU — usable for this model, and the reason
`src/hexapod_description/rviz/hexapod.rviz` keeps the TF display off and the grid small.

`display.launch.py` opens that configuration by default. Without it RViz starts with no
RobotModel display and a Fixed Frame of `map`, which this model does not have, and draws nothing.
See [doc/simulation.md](doc/simulation.md).

### Tests

```sh
colcon test --event-handlers console_direct-        # run everything
colcon test --packages-select hexapod_servomotor    # one package
colcon test-result --all --verbose                  # what passed and what did not
```

Every package has tests and **none of them needs the robot**: they cover the joypad value remapping,
the motor model and angle mapping, the PCA9685 frequency arithmetic and its argument validation, the
generated message fields, and the URDF with the meshes it refers to. Anything that would open
`/dev/i2c-*` is out of scope by design — keep it that way, so the suite stays runnable on a laptop.

`colcon test` succeeds silently when a package builds nothing; always confirm with `test-result`,
which reports the actual counts.

## Language standard

**C++20, strict ISO, no compiler extensions.** Every package sets `CMAKE_CXX_STANDARD 20`,
`CMAKE_CXX_STANDARD_REQUIRED ON` and `CMAKE_CXX_EXTENSIONS OFF`, so the compiler is invoked with
`-std=c++20` rather than `-std=gnu++20`. Do not reach for GNU extensions (statement expressions,
`typeof`, zero-length arrays, nested functions, anonymous structs); if a construct only builds with
extensions on, it does not belong here.

Prose — comments, documentation, identifiers — uses **British English**. `cspell.config.yaml` sets
`language: en-GB` and carries the domain word list; the spell check runs as a pre-commit hook and the
editor reads the same file.

## Lint & commit

```sh
pre-commit install          # installs BOTH the pre-commit and commit-msg hooks
pre-commit run --all-files
pre-commit autoupdate       # refresh the pinned hook revisions
cz commit                   # guided Conventional Commit
```

`pre-commit install` runs automatically via the devcontainer `postCreateCommand`.

Hooks: file hygiene (end-of-file, trailing whitespace, line endings, XML/YAML/TOML, symlinks),
`clang-format`, `cmake-format`, `black --line-length=100`, `flake8`, `shellcheck`, `cspell`,
`commitizen`, plus three local checks that parse rather than format — Lua, C++ and the commit
message layout.

`clang-format` is the **only** C++ formatter. `ament_uncrustify` used to run alongside it with
incompatible rules, so the two rewrote every file in turn; do not add a second formatter back.

### Static analysis

**clang-tidy runs during the compilation, never as a git hook** — it needs the full include path, so
it belongs where that path exists. The build is expected to be free of findings; treat a new one as
something to fix, not to silence.

```sh
colcon build --cmake-args -DHEXAPOD_ENABLE_CLANG_TIDY=OFF   # skip it for a quick build
./scripts/merge-compile-commands.sh                          # refresh compile_commands.json
```

Each package exports its own `compile_commands.json`; `build_exapod.sh` merges them into one at the
root of the workspace, which is what clangd is pointed at.

Two exclusions in `.clang-tidy` are deliberate and documented there: `cppcoreguidelines-pro-type-vararg`
(the `RCLCPP_*` macros are printf-style, there is no alternative API) and `modernize-use-trailing-return-type`
(taste, and it would rewrite every signature). `readability-function-cognitive-complexity` is kept but
set to `IgnoreMacros`, because the logging macros expand into branches — a three-line destructor
scored 83 against a threshold of 25.

`src/main.cc` and `src/servocontroller.cc` are excluded from the analysis via `SKIP_LINTING`: the
pinned sol2 revision does not parse with clang, only with GCC. Everything else is analysed.

The two local syntax checks skip with a notice when their prerequisites are missing (no clang, no
sourced ROS, no `install/`), so committing works on a bare host — but then nothing has parsed your
C++. Run them in the dev container before you consider a change finished.

### Commit messages

Conventional Commits (`feat:`, `fix:`, `docs:`, `chore:`, `refactor:`, `build:`, `ci:`, `test:`),
with a hard layout enforced by `scripts/check-commit-message.sh` at the commit-msg stage:

- subject at most **52** characters
- one blank line after the subject
- body wrapped at **72** characters (trailers and bare URLs are exempt)

`git config commit.template .gitmessage` is set locally, so the ruler appears in the editor.
Commitizen is configured in `.cz.toml` (`cz commit`, `cz bump`).

## Architecture

Intended data flow:

```
joy_node (/joy, sensor_msgs/msg/Joy)
    → hexapod_joypad/controller_node   remaps raw PS3 values to semantic messages
    → hexapod_msgs on  joypad/button, joypad/thumbstick, joypad/trigger, joypad/state
    → hexapod_bridge/hexapod_bridge    start arms, playstation stops; armed, it forwards;
                                       joypad/state goes out on ZeroMQ PUB (JSON) to Maya
    → hexapod_gait/hexapod_gait       steps and gaits: gait/state, which the bridge sends to Maya
    → hexapod_model/hexapod_model     feet to angles: gait/joint_angles, to the bridge
                                       (only with walk_from_gait, OFF by default)
    ↑
Maya/Blender → ZeroMQ (JSON, degrees) → hexapod_bridge
    → sensor_msgs/msg/JointState on joint_command (radians), with motion_enabled
    → hexapod_servomotor/servomotors_node   → PCA9685 ×2 over /dev/i2c-1
```

**There are two sources of poses and one publisher of `joint_command`, the bridge.**
`ServoController` approaches whatever pose arrives there, while `motion_enabled` allows it, and the
3D robot of the dashboard shows it, servos or not. The poses come from Maya over ZeroMQ and, with
**`walk_from_gait` (`HEXAPOD_WALK_FROM_GAIT`), off by default**, from the walk of the joypad.
`PoseSources` in the bridge chooses: **Maya wins while its stream is alive** (owner, 30 December 2026).
A client of `hexapod_gateway` can only *arm* and *stop*, and change the walk; it sends no pose and no direction. A further
source goes through `PoseSources` and the same gate, never onto `joint_command` itself. The real robot
cannot follow the walk yet (30°/s against about 500°/s), and its servos were never on with it.

**Nothing moves unless a person armed the robot, and nothing resumes by itself.** The one thing that
goes on without a new arm is a **change of source while armed** (the owner's
decision, 30 December 2026); with no source alive the gate closes, and that, like every stop, needs a person. `MotionGate`
(bridge) and `MotionHold` (servo node) enforce that from both ends, so the servo node does not
move without the bridge: `hexapod_joypad.launch.py` alone starts the servos and leaves them off.
Deploy the two packages together.

The servo node writes **one motor per timer tick**, every `stream_write_interval_ms`, and
`MotionLimiter` keeps every joint below `max_joint_speed_deg_s`. A pass over eighteen joints
takes `18 × stream_write_interval_ms` — 900 ms at the shipped default. A sender may ask for
another interval with `write_interval_ms` on the wire, never below `min_write_interval_ms`.
Shortening it raises the current peak: that is a bench decision, see
[doc/servos.md](doc/servos.md). `tools/servo_bench/bench.py` runs both real nodes against
simulated boards; run it after any change to either.

### Packages

- **`hexapod_msgs`** — ten messages and a service (`JoypadButton`, `JoypadThumbstick`, `JoypadTrigger`,
  `JoypadState`, the whole controller in one message, `GaitState`, `GaitSettings`,
  `DashboardStatus`, `DashboardObstacles`, `DashboardLog`, `ArmTicket` and `ArmWithTicket.srv`), all primitive fields
  but for the time stamps of the obstacles and of the log, generated with `rosidl`. Changing one requires rebuilding
  every consumer.
- **`hexapod_joypad`** — the `Joypad` node subscribes `/joy` and republishes. Raw PS3 axis/button
  indices live in `buttonsmap_ps3joy.h`, human names in `buttonsname.h`; the remap normalizes
  triggers to 0..1 and thumbsticks to Cartesian −1..1, adding magnitude/angle. It also reads the accelerometer of the joypad, an evdev device
  found **by name** and only in the controller of the single joystick, and sends its roll and pitch in `joypad/state` (`NamedSensor`, `TiltFilter`, free of ROS; `config/joypad.yaml`).
  Nothing wrong with the tilt may end this node: it has the stop button. The signs are unverified. The ROS 1
  `ps3joy` driver has no ROS 2 release — the generic `joy` node is used instead, reading the
  controller from `/dev/input/js<N>` once it is paired over Bluetooth.
- **`hexapod_bridge`** — `BridgeNode` receives JSON poses over a ZeroMQ `SUB` socket opened with
  `ZMQ_CONFLATE` (only the newest message survives, so a stalled link cannot make the robot replay
  stale motion), validates every field, and republishes as `sensor_msgs/msg/JointState` while
  `MotionGate` is armed: `start` or `~/arm` opens it; `playstation`, `~/stop`, a stream silent
  for `stream_timeout_ms` or a servo node that is not ready closes it. **What arms over a network
  calls `~/arm_with_ticket`, never `~/arm`**: it needs the ticket of `~/arm_ticket`, which `ArmTickets`
  ends at every stop or closure and after `arm_ticket_ms`, so a late arm is refused. The wire format is
  degrees, `JointState` is radians — the conversion happens here. Going the other way, it
  publishes every `joypad/state`, the tilt included, in radians, as JSON on a `PUB` socket at `joypad_endpoint` (default port 5557), so the Maya rig can follow the joypad.
  The walk goes out on `gait_endpoint` (5558) and changes to it arrive on `gait_settings_endpoint` (5559).
  With `walk_from_gait` it also takes `gait/joint_angles`; it says whom it follows on `pose_source`.
  The walk says in `servos` whether there is a servo node: `absent` only if started so (`without_servos`, which `hexapod.launch.py` sets
  from `with_servos`), after 5 s of watching, and with none ever seen; else `present` or `unknown` (`ServoPresence`). **Poses marked
  `"mapping": "worked_out"` are refused unless it is `absent`**, from the moment the bridge has found the node: their signs were never measured.
  Anything that subscribes to `write_interval` or offers `servo_ready` counts as a servo node, until the bridge restarts.
  `calibrate_mapping.py` records a measurement only on `present`.
  `WireFormat`, `JoypadWire`, `ArmTickets`, `PoseSources`, `CheckWalkAngles` and `MotionGate` are free of ROS and of ZeroMQ so the tests
  exercise them without opening a socket.
- **`hexapod_gait`** — the walking cycle, and the only place that knows a gait. `GaitEngine`,
  `gait_table.h` and `JoypadDrive` are free of ROS; `GaitNode` publishes `gait/state` at 50 Hz.
  `BodyMoves` moves the body over the feet as the Maya panel does (R2/L2, L1/R1, R3, the arrows; **Triangle alone recentres it, here and in the panel**, owner, 2 January 2027). Select is `TiltMode`, which `TiltMode` in `hexapod_link_core.py` mirrors for the rig, with a switch of its own that the box of the panel allows and not the arming: change the two together. The body follows the tilt of the joypad (`BodyDrive::lean`) until a second press, Triangle or a silent sensor, and
  **only while the armed robot follows the walk** (`motion_enabled` and `pose_source`, read for that alone; silence counts as no). And
  `WalkReach` asks the kinematics of `hexapod_model` whether the legs reach. `BodyWalk` joins the two **by the pose of the moment, as the
  panel does (owner, 30 December 2026)**: a walk whose next moment is out of reach **freezes, perhaps with a foot in the air**, goes on being
  published, says the leg in `frozen_by`, and goes on by itself; with everything let go the body gives way until the feet are down. A move towards
  the rest is never refused. **The pace only scales the time of the walk**
  (`GaitEngine::Advance`): use it nowhere else, or a change of it throws a foot in the air. `test_panel_agrees` holds `gait.yaml` and `tools/maya/link_config.json` together.
  The step changes while it walks, and **the base does not stop for it (owner, 31 December 2026)**: a foot in the air finishes the step it began, each leg
  takes the newest length at its own next lift (`Stride`), and the speed follows, never above what the legs with a shorter step can bear (`LengthToGoBy`). Its range is in
  `gait.yaml` **alone**, not measured on the robot, and travels in `GaitState`: copy it nowhere. What the walk began with
  goes out once a second on `gait/defaults` (`GaitSettings`), for the reset button of the viewer.
  By itself it reaches no servo: `hexapod_model` works out its angles. The Maya panel follows it and must not grow a cycle of its own. "Ahead"
  is where the robot walks to; which motors that end has is still unsettled, see `TODO.md`.
- **`hexapod_model`** — the kinematics of the legs, lengths in `config/legs.lua`, and `WalkNode`, which turns each
  `gait/state` into eighteen angles on `gait/joint_angles`. Feet without a solution give **no message**, never a clamped
  one; the silence closes the gate. At rest the body is level at the height of the zero pose; `body_x` to `body_yaw` move it over the feet.
  **The one table of motors and URDF joints is `kModelJoints` in `joint_map.cc`, the one list of signs
  `config/joints.yaml`**: who commands and who shows a pose link and read the same. So a wrong sign, or a wrong A, B, C, cancels out
  on the 3D robot of a walk: only Maya's poses or the real robot show it. `test_walk_loop`, in `hexapod_gait`, goes from `GaitEngine` through the
  angles to the feet of the URDF.
- **`hexapod_servomotor`** — `ServoController` is an `rclcpp::Node` owning two
  `adafruit::PCA9685`: the `left_driver_address` board (default `0x40`) drives every motor whose name
  starts with `L`, `right_driver_address` (default `0x41`) drives the rest — `WriteOnMotor` dispatches
  purely on the name prefix. Angle→PWM: `map(angle, 0..180 → 650..2350 µs)` scaled by frequency × 4096.
  Parameters: `i2c_bus`, `left_driver_address`, `right_driver_address`, `pwm_frequency`,
  and those of the update speed.
  `MotionLimiter`, `MotionHold` and `WriteInterval` are free of ROS and of I²C.
- **`hexapod_perception`** — the RealSense D455 (`realsense_d455.launch.py`: raw pictures;
  aligned depth, infrared and IMU are switches, all off by default) and three C++ nodes:
  `hexapod_stream_node`, which MediaMTX starts for each RTSP path somebody watches and which
  feeds an ffmpeg; `hexapod_depth_preview_node`, which with `image_transport republish` makes
  the light pictures of the dashboard (`camera_preview.launch.py`), lays the depth, and by its places
  the infrared of the same stamp, over the colour picture (`DepthAlignment`; an infrared pixel without a
  depth is a violet hole, never a guess; switch `depth_alignment`: **without the whole calibration it publishes
  nothing**, and it refuses a depth the camera node aligned) and finds near things in
  the depth preview (`dashboard/obstacles`: not a map, and nothing acts on it); and
  `hexapod_camera_watchdog_node`, whose exit ends the launch when either stream of a camera
  that was streaming goes silent (`topics`: depth and colour `camera_info`; with the IMU on, `imu_topics`: the gyroscope). **The watchdog ends everything its launch started, so it stays off (0) wherever
  the servos run in the same launch**; only the `camera` service sets it. `StreamOptions`,
  `DepthHeatmap`, `FrameConverter`, `FfmpegCommand`, `ChildProcess`, `Decimate`, `DepthAlignment`, `RateGate`,
  `ObstacleGrid` and `StallDetector` are free of ROS, and `test_stream` exercises them without a camera.
  clang-tidy ran on it once, with LLVM 18 outside the dev container; see `STATUS.md`.
- **`hexapod_dashboard`** — publishes what a viewer of the robot needs: `joint_states` under
  the names of the URDF (`ModelPose` of `hexapod_model`), the same joints as commanded
  (`dashboard/joint_degrees`), the lines of text `dashboard/hud` (`std_msgs/msg/String`),
  `dashboard/status` (how long ago each topic was heard: staleness, not network latency), and
  the way walked from `gait/state` (`gait_odom` → `gait_base`, `dashboard/track`,
  `dashboard/footholds`: counted from the steps, neither a plan nor a measurement, and joined
  to no frame of the URDF on purpose). See [doc/dashboard.md](doc/dashboard.md).
- **`hexapod_gateway`** — serves the dashboard to viewers that have no ROS: the web viewer over
  HTTP and the topics over a WebSocket, on one port (8090), with uWebSockets. A client may also
  command, from a closed list in `command.cc`: `stop`, `arm`, `gait_settings`, `servo_speed`. **The
  rule that lives here: nothing a client sends can reach `joint_command`, and the gateway offers
  the ROS graph nothing beyond the named command endpoints**, those of `CommandRelay`, not even
  `/rosout`. `test_gateway_node` asks the graph for the exact list; do not weaken it, a viewer must
  not be a second source of poses. The same test holds the list it reads: it must neither read `write_interval` nor offer
  `servo_ready`, or the bridge takes it for a servo node. `allow_commands` false creates none of them. Who may command is
  decided by the TCP address alone (`peer_address.h`: private and Tailscale), without a login. A stop
  is never limited, and goes out at once from the server thread. An arm carries the ticket
  its client held at the press (feed `arm_ticket`), so the bridge refuses it after a stop, wherever it was
  held up; **the gateway must never put a newer one in its place**. Each client has one place per topic
  (`Outbox`), so a slow one misses frames and delays nobody; answers are queued instead. The protocol
  is written down in [doc/gateway-protocol.md](doc/gateway-protocol.md); its recorded frames in
  `test/fixtures` test the C++ and the GDScript alike. Only `gateway_node.cc`, `command_relay.cc` and
  `message_json.cc` know ROS. It also serves one file of points of a room (`points_file`, off by default) and its sheet, `PointsFile`: read by the
  ROS timer, never by the server thread, and nothing of it on the graph. A sheet whose `crc32` is not that of the points is left out.
- **`hexapod_logger`** — writes down what happens on the graph, as JSON lines: `/rosout`, events, rates, and poses and steps a few
  times a second; the last lines go out on `dashboard/log` for the viewer. It runs in the `dashboard` service. **It listens and does nothing
  else, and must never read `write_interval`, under any namespace** (the bridge would take it for a servo node), nor `gait/settings` (the gateway would take it for the gait node, and accept a change nobody obeys), nor a picture, a point
  cloud or `dashboard/obstacles` (which would start the preview and pull raw depth over the cable): `WhyNotCounted` in `topic_rules.cc` holds the list, and
  `test_logger_node` asks the graph. **The camera sends its IMU and each `camera_info` only while somebody reads it**, so those are left alone too, but for `camera_info_topics` in `logger.yaml`. No message wakes the node: a timer empties the queues ten times a second (`Fetch`):
  9.7 to 9.9 % of a core became 2.6 % by that, and 1.7 to 2.0 % by leaving the IMU and the infrared `camera_info` alone. A new subscription goes through `Hear` or `HearBytes`; no executor waits for it,
  so rclcpp warns of nothing: `LookAtPublishers` does. A new topic whose readers its publisher counts belongs in the list: `test_topic_rules` lists every such count in the sources and fails at a new one. The reasons of a stop are read out of the
  words of the bridge in `/rosout`: a test fails when those change. All but `logger_node.cc` is free of ROS. **To find out what happened, start with
  `tools/robot_log/robot_log.py --last 10`**; the format is in [doc/logging.md](doc/logging.md), and a change of it needs the fixture
  `each_kind.jsonl` and the script.
- **`hexapod_viewer`** — the Godot project, a client of the gateway; no ROS package, so colcon
  ignores it. `docker/Dockerfile` pins the engine, always the latest stable release
  (`scripts/check-godot-release.sh`), and exports the web page into the image;
  `scripts/export-viewer.sh` writes the Linux and Windows programs to `dist/viewer`.
  `scripts/check-viewer.sh` runs its tests and the real window against the real gateway: run it
  after a change to the viewer, the gateway, the protocol or the version of Godot. `colcon test`
  does not cover it. `main.gd` hands each topic to its panel (`*_panel.gd`); what a panel works out
  is in scripts without a node, each with a test. **It never shows a value nobody measured**: no
  source is `n/a`, silence `NO DATA`, an old picture `NOT LIVE`. Every word is in `labels.gd`, and
  a new topic needs a recorded frame in the fixtures of the gateway. `robot_motion.gd` puts the angles and the walk
  together, so that the feet of the 3D robot stand still while it goes over the ground, counted from the steps; the body
  moves as the walk says, or, with poses that are not the walk's (Maya), as `body_fit.gd` works it out from the
  angles so that the standing feet stay: never measured, said with the number of feet, and level when nobody can
  tell which feet stand. A new field of `JoypadState` needs a row in the guide (`joypad_controls.gd`)
  and a place on its drawing of the joypad (`joypad_layout.gd`). `points_*.gd` show the points of a room the gateway serves, in the web page too;
  `splat_*.gd` are in the programs only. Points are a recording: the line says their date, and that nobody measured where they are beside the robot.
  One recording makes a splat or points (`tools/splat`, PTS1, `doc/points-from-camera.md`); recordings, splats and points show the home and never enter git or an image.
- **`hexapod_voxel`** — `voxel_core`, from a Gaussian splat (`.ply`) to a collision mesh (`.glb`), and
  the program `hexapod_voxelise` around it. No ROS, no Godot, no GPU, only the standard library, and
  it must stay buildable with plain CMake, without ament, for the workstation. One file per
  step: `density`, `cleanup`, `exterior`, `carve`, `mesh`, `glb`; `full_pass` runs them. The sums are
  whole numbers so that the order of the Gaussians does not matter. **Faces the carve invented stay
  apart from faces the splat shows** (`CollisionMesh`): an invented one is not a floor. Only the
  full pass exists, and no real splat was tried. See [doc/voxel.md](doc/voxel.md).
- **`hexapod_description`** — URDF + Blender/DAE meshes + the RViz configuration, all installed to
  the package share directory because the URDF refers to its meshes through `package://` URIs and
  `display.launch.py` resolves the RViz file the same way. Its joint names are
  `<L|R>_<front|mid|back>_<coxa|femur|tibia>_jnt` and **do not match the motor names in
  `motors.lua`** (`<L|R>_<coxa|femur|tibia><A|B|C>`), nor the angle convention: the URDF centres
  each joint on 0 rad within ±1.5708, the wire format runs 0–180° with 90° as the rest pose.
  `joint_map.cc` in `hexapod_model` bridges the two, for the walk and for display. `robot_state_publisher` sends no
  transform for the seven `floating` joints, so `root_jnt` and the foot links are not in TF:
  the fixed frame of a viewer is `body_jnt`. `A`, `B`, `C` are the
  front, middle and back legs by the word of the owner (20 December 2026), **not checked on the robot**.
- **`src/adafruit` is gone.** It was a divergent duplicate of the I²C/PCA9685 drivers and was
  removed; the drivers live in `hexapod_servomotor/{include,src}`, under the `adafruit`
  namespace.

### Motor configuration lives in Lua, not C++

`config/motors.lua` generates the motor table (name + pin) and `config/homing.lua` maps each motor to
its rest angle; both are executed through sol2 at startup, loaded from the package share directory via
`ament_index_cpp::get_package_share_directory()`. Retuning homing angles or pin assignment needs no
recompilation — but the scripts are installed, so re-run `colcon build` (or use `--symlink-install`)
after editing them.

`config/servoconfiguration.yaml` holds ROS 2 node parameters only. It does **not** describe the
motors: Lua is the single source of truth for the motor table.

Motor naming is `<L|R>_<coxa|femur|tibia><A|B|C>`, pins 0–8 per driver — this convention is relied on
by the Lua generator, the homing table, and the driver dispatch, so renaming a motor touches all three.

## Constitution — how to work in this repository

These rules are binding. They exist because this workspace has no CI and drives real hardware: the
test suite is the only automatic check, and it deliberately stops at the edge of the I²C bus.

### Principles

All fifteen are mandatory. The sections after them hold the concrete rules for this repository.

1. **Quality first.** Prioritise simplicity, quality, correctness, security, readability and
   maintainability.
2. **Architecture before code.** Plan the architecture before implementing. Apply design patterns
   where they fit, and use object-oriented programming where it brings a clear benefit without
   unnecessary complexity.
3. **Verified dependencies.** Check every SDK, library and API against its official documentation
   before integrating it. Document the version, the constraints and the reason for the choice.
4. **Tests that can fail.** Define and maintain testing standards. Tests validate actual behaviour,
   cover critical workflows and failure cases, and detect regressions; a test that only passes proves
   nothing. The suite still never opens `/dev/i2c-*`.
5. **Automated debugging and validation.** Build repeatable workflows that identify a problem,
   investigate its root cause and verify the fix. Every fixed defect leaves behind a check that stops
   it from recurring.
6. **Every check before every commit.** Run formatting, linting, applicable type checks, the build and
   the relevant tests automatically, without waiting to be asked, and resolve failures rather than
   bypassing them. *The git hooks do not build the workspace or run its tests yet*; until they do, run
   both yourself before every commit, following the workflow below.
7. **Reliable CI/CD.** Maintain consistent pipelines that enforce these standards, run effective
   checks and tests, and stop invalid changes from being merged or deployed. *No pipeline exists yet*;
   until one does, the local workflow below is the only gate.
8. **Measured performance.** Define performance requirements, measure relevant workloads, and optimise
   only verified bottlenecks, without compromising correctness or maintainability.
9. **Consistent user experience.** Keep interfaces, interactions, terminology, feedback and error
   handling consistent. Here that covers topics, parameters, launch arguments, scripts and log
   messages as well as any graphical interface.
10. **Scoped subagents.** Delegate clearly scoped tasks, with explicit responsibilities and sufficient
    context, and verify what comes back before relying on it.
11. **Skills and UI sources.** Use the Superpowers and Impeccable plugins and skills wherever they are
    available and fit the task, and use the `unslop` skill. Update and refactor existing components
    where needed. If a named skill is not installed, say so instead of implying it ran. Pick UI
    components from [UI sources](#ui-sources).
12. **Current documentation.** Write technical and user documentation, and update it in the same
    change as the code, so that it matches the implementation, configuration, workflows and known
    limitations.
13. **Project files.** Maintain the four files below as clear, concise, easy-to-update documents, with
    checklists and references where they help. Update them in the same change as the work they describe.

    | File | Purpose |
    | --- | --- |
    | `TODO.md` | outstanding work, as a checklist |
    | `SECURITY.md` | how to report a vulnerability, and the known security constraints |
    | `CHANGELOG.md` | notable changes per release |
    | `STATUS.md` | state of the project at a glance, with progress bars and graphical elements |

14. **Consistent icons.** Use the same icon for the same section across the README and all other
    documentation.
15. **Regular clean-up.** Find and remove dead code, unused dependencies, obsolete files and redundant
    implementations, and verify that the expected behaviour is preserved. Clean-up goes in its own
    change, never mixed into another one.

### UI sources

The workspace contains no web or mobile interface today, so this applies once one is added. Prefer one
library per project area and copy components in as editable source. Before adding anything, verify its
licence and current install command in the library's own documentation: the commands below are
starting points, not verified facts.

| Need | Source | Notes |
| --- | --- | --- |
| Animation engine | motion.dev, animejs.com | |
| Component libraries already in use | bklit.com, kokonutui.com | not used in this repository today |
| App UI and theming | daisyUI (daisyui.com) | Tailwind CSS 4 plugin with semantic classes (`btn`, `card`, `modal`); see below |
| Animated components on shadcn/ui: hover, tooltip, scroll-driven marketing sections | Animate UI (animate-ui.com, MIT) | `npx shadcn@latest add "https://animate-ui.com/r/<name>"` |
| As above | Vengeance UI (vengenceui.com, note the spelling) | `npx shadcn@latest add https://www.vengenceui.com/r/<name>.json` |
| SaaS blocks and templates | Forge UI (forgeui.in) | free tier plus Pro; no Pro assets without a licence |
| Single elements with no dependencies: buttons, loaders, toggles | Uiverse (uiverse.io, MIT) | no npm package: copy the element and own the code |
| Web and React Native | Uilora (uilora.com) | has MCP support; check free against paid before using |
| Framer or React animated sections | Originkit (originkit.dev, beta) | through its MCP plugin, `vellum-ai/originkit`; fetching source needs a free API key |
| Particle heroes and backgrounds | AI Particle Simulator (particles.casberry.in) | WebGL2 with code export |

For daisyUI, install the official skill with
`npx skills add saadeghi/daisyui --agent claude-code --yes` and say "use daisyUI skill" in prompts. Its
documentation is at daisyui.com/llms.txt, or through the Context7 and GitMCP servers. Blueprint MCP is
paid: use it only if a licence is configured.

When no component fits, build the effect with motion.dev or anime.js. The vocabulary: smooth loader,
entrance or pixel reveal, parallax, hover card fan, 3D scroll-and-drag motion, liquid cursor reveal,
particle assembly, 3D page flythrough, 3D product flip, grain dissolve, colour flood and brushstroke
transitions, and SDF smooth-min "glass" micro-interactions with spring physics.

### Be analytical, assume nothing

- **Verify before you state.** Do not infer behaviour from a file name, a comment, or a `.yaml` that
  looks authoritative. This repo has a history of punishing assumptions: a `.yaml` that read like the
  motor configuration but was dead data, an `ENV` in the Dockerfile that silently disabled a whole
  block of setup, a launch file naming a URDF that did not exist. Open the file that actually
  executes and follow the call chain.
- **Read the whole path, not the symbol.** Before changing anything in `hexapod_servomotor`, trace
  `main.cc → ServoController → Lua script → Motor → PCA9685 → i2cPeripheral`. Before changing a
  message, find every publisher and subscriber of that topic.
- **A hypothesis is not a finding.** If you cannot prove a claim from the code, say it is unverified
  and say what would verify it. Never present a plausible reconstruction as fact.
- **Report reality.** If the build fails, paste the failure. If a step was skipped, say so. Never
  describe work as done when it was only attempted.

### Error handling

- **No silent failures.** Lua script loading, script execution and every lookup into a Lua table are
  checked and raise `std::runtime_error`; the joy callback rejects messages carrying fewer axes than
  the remap indexes. Keep that discipline: fail loudly rather than degrading into a default. The
  original code printed to `stderr` and carried on, which drove every motor to angle 0.
- **Validate what comes from outside C++.** Lua tables, ROS parameters and YAML are untyped and
  unversioned here. Check that a motor name resolved, that an angle is within 0–180, that a pin is in
  range, that a parameter was actually present — then act.
- **Hardware is stateful and unforgiving.** Code touching `/dev/i2c-1` or PWM registers can damage
  servos. Never change pulse-width bounds, frequency, or homing angles as a side effect of another
  change, and state explicitly when a change alters what the hardware physically does.
- **Preserve the existing contracts.** `main.cc` catches `std::runtime_error`, `std::exception` and
  `...` separately and returns non-zero; keep exceptions escaping to that boundary rather than
  swallowing them mid-stack.

### Workflow (in this order, every time)

1. **Understand first.** Locate the real code path and read it.
2. **Change minimally.** One concern per change. Do not reformat, rename, or "tidy" unrelated code:
   with two formatters in the hook chain, incidental reformatting produces diffs that hide the real
   edit.
3. **Check syntax before committing — always.** Formatters do not compile. Run a real parse on every
   C/C++ file you touched, then build the affected package:
   ```sh
   colcon build --symlink-install --packages-select <pkg>
   colcon test --packages-select <pkg> && colcon test-result --all --verbose
   luac5.3 -p src/hexapod_servomotor/config/*.lua   # Lua is executed at runtime; parse it up front
   python3 -m py_compile src/*/launch/*.launch.py   # launch files fail only when launched
   ```
   A change that has not been parsed by a compiler is not finished. Outside the container, where
   `rclcpp` headers are absent, `clang++ -fsyntax-only` reports a cascade of
   `'rclcpp/rclcpp.hpp' file not found` errors — that is a missing environment, not a code defect;
   build in the container instead of chasing it.
4. **Run the hooks.** `pre-commit run --all-files` and fix what it reports. Never `--no-verify`.
   `--all-files` sees tracked files only: `git add` new files first, or they go unchecked.
5. **Verify the behaviour, or declare it unverified.** Much of this code only runs on the Pi against
   real I²C hardware. If you could not execute it, say exactly what remains untested.

> The hook chain now parses as well as formats (`cpp-syntax`, `lua-syntax`), which closes the gap that
> once let a `body.h` that could not compile reach the repository. Those two hooks **skip silently on a
> host without ROS or without a built workspace** — a pass on the host is not evidence that anything
> compiled. Step 3 is still yours to run in the dev container.

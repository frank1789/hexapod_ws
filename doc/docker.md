# Running in a container

The image builds the workspace and ships only what is needed to run it. It is
the intended way to put the robot on a Raspberry Pi 4 Model B or a Raspberry
Pi 5 without installing a toolchain there.

```sh
scripts/configure-machine.sh      # once on each machine: writes .env
docker compose up -d --build      # starts what that file names
docker compose --profile dry up   # no I2C hardware
```

Without a profile nothing starts, and the script is what chooses them. See
[services and profiles](#services-and-profiles).

## The stages

```
┌─ builder ────────────────────────────────┐    ┌─ runtime ──────────────────┐
│ ros:jazzy-ros-base                       │    │ ros:jazzy-ros-base         │
│  + compiler, ninja, git                  │    │  + libi2c0, liblua5.3-0    │
│  + cmake from Kitware (vcpkg needs ≥3.31)│──▶ │  + joy, robot_state_pub    │
│  + vcpkg  ── fmt, ZeroMQ, cppzmq, Eigen, │    │                            │
│              nlohmann-json, LuaJIT, sol2 │    │  COPY /ws/install          │
│  + colcon build --merge-install          │    │                            │
└──────────────────────────────────────────┘    └────────────────────────────┘
      discarded: sources, objects, vcpkg              shipped to the robot
```

Beside the builder, `viewer-build` exports the [viewer](dashboard.md) with a pinned Godot,
and only the web page goes into the image, some 10 MB compressed and 32 MB not. The engine and
its templates stay behind. They are a stage and not a script with a cache of its own, so that
one `docker compose build` makes an image whose gateway and page belong together, and the
layer cache keeps the 1.4 GB download. The stage comes before the sources of the workspace
are looked at, so editing C++ does not export again, and editing the viewer does not compile.

On the LattePanda the `colcon build` of the eleven packages took about 22 minutes on 28 December 2026 and 54 min 24 s on the 29th, when
tests ran beside it for a part of the time. How much of the difference was theirs was not measured.

| Target | Makes | Used by |
|---|---|---|
| none, the last stage | the image of the robot | `docker compose build` |
| `viewer-apps` | the Linux and the Windows program, as files | `scripts/export-viewer.sh` |
| `viewer-check` | that image with the engine and the tests of the viewer | `scripts/check-viewer.sh` |

**On arm64 there is no Godot stage to speak of**: it downloads nothing, the page stays out, and
the gateway tells a browser so. The Pi serves no viewer; the station does.

The compiler, vcpkg's build trees and the workspace sources never reach the
runtime image. vcpkg links its libraries statically, so fmt, ZeroMQ and the rest
need no runtime packages at all; only Lua and I2C come from the distribution.

CMake comes from Kitware rather than from Ubuntu because vcpkg's port scripts
call `string(JSON ... STRING_ENCODE)`, which needs CMake 3.31; the base image
carries 3.28. `.devcontainer/Dockerfile.ros2` does the same thing for the same
reason — see [running without a robot](simulation.md#macos-on-apple-silicon--m1-and-later).

## Layer order is the maintenance story

`vcpkg.json` is copied **before** `src/`, on purpose. Editing a source file
invalidates the layers after the copy, but not the one that compiled the
third-party libraries — so a rebuild after changing the bridge is quick, while a
rebuild after changing a dependency is not. That is the right way round.

## How much of the machine a build takes

The robot software may be running on the machine that builds its image. Left to itself colcon
takes every core, one file of `hexapod_perception` takes 1.3 GB to compile, and on 28 December 2026
that made the LattePanda swap until the watchdog restarted the camera. So the Dockerfile compiles
one package at a time and two files of it. A machine with nothing else to do can ask for more:

```sh
docker compose build --build-arg COLCON_WORKERS=4 --build-arg MAKE_JOBS=4
```

| Argument | Default | Is |
|---|---|---|
| `COLCON_WORKERS` | 1 | the packages compiled at once |
| `MAKE_JOBS` | 2 | the files compiled at once for each of them |

Changing one compiles the workspace again, not the libraries. **The libraries of `vcpkg.json` are
not limited by either**: their layer is built once, by as many jobs as the machine has cores, and
again when the manifest changes. Do not let that happen while the robot is in use.

## Building for the Pi from a workstation

The Dockerfile picks the vcpkg triplet from `uname -m`, so the same file builds
natively on the robot and cross-builds under emulation:

```sh
docker buildx build --platform linux/arm64 -f docker/Dockerfile -t hexapod:latest .
```

Building on the Pi itself is simpler and needs no emulation, but compiling
ZeroMQ and the ROS packages there takes a while — and on a 2 GB Pi 4B the
parallelism has to be capped, which
[`install-raspberrypi.sh`](../scripts/install-raspberrypi.sh) does.

## Services and profiles

`compose.yaml` holds one service for each area of the robot, one profile for each
machine, and one more for each service. All four are the same image running the same launch file,
`hexapod.launch.py`, with different switches, so two machines cannot disagree about
a message or a parameter.

| Profiles | Service | Container | Runs | Listens on |
|---|---|---|---|---|
| `robot`, `motion` | `motion` | `hexapod-motion` | joypad, walking cycle, ZeroMQ bridge, servos | 5556 to 5559 |
| `robot`, `camera` | `camera` | `hexapod-camera` | the RealSense D455, published as the sensor gives it | nothing |
| `station`, `streaming` | `streaming` | `hexapod-streaming` | MediaMTX, and a stream node for each path somebody watches | 8554, 8888, 8889 |
| `station`, `dashboard` | `dashboard` | `hexapod-dashboard` | `robot_state_publisher`, the dashboard node, the previews, the gateway of the viewer | 8090 |
| `dry` | `hexapod-dry` | `hexapod-dry` | bridge and walking cycle, no hardware | 5556 |

The **robot** is the computer in the body, a Raspberry Pi. The **station** is the
computer with power to spare, a LattePanda or a PC. The robot moves its legs and
sends pictures; encoding, compressing and serving a viewer happen on the station.

**Without a profile nothing starts**, and compose cannot look at the machine to choose
one. `scripts/configure-machine.sh` does the looking, once, and writes the answer to
`.env` next to `compose.yaml`, where compose reads it by itself:

```sh
scripts/configure-machine.sh                    # look at the machine and decide
scripts/configure-machine.sh robot              # or say it: robot, station, all
scripts/configure-machine.sh camera dashboard   # or name the services
docker compose up -d
```

| The machine is | It chooses |
|---|---|
| a Raspberry Pi | `motion` |
| anything else | `streaming` and `dashboard` |
| either, with a RealSense on USB | `camera` as well: a camera plugged in here is published from here |

Each service is also a profile of its own name, beside `robot` or `station`, so the
script can name exactly the services it found: for instance
`COMPOSE_PROFILES=streaming,dashboard,camera`. Run it again when what is plugged in
changes. It replaces only its own lines of `.env` and leaves the rest. `.env` is in
`.gitignore`: it describes one machine.

Where the IMU of a D455 can be read it writes what [the IMU overlay](#the-imu-overlay) needs, too.

It also writes `HEXAPOD_I2C_GID`, `HEXAPOD_INPUT_GID` and `HEXAPOD_VIDEO_GID` from
`getent`, because the numbers differ from one distribution to the next. A group the
machine lacks gets 1000, the group the image's user is in already. Leaving it out would
bring back the default of the Pi, and that number may belong to another group: 994 is
`i2c` on the Pi and `input` on Ubuntu, and compose refuses a `group_add` that names one
group twice. That was hit on the LattePanda.

Compose reads `.env` from the directory of the project whoever runs it, so
`sudo docker compose up -d` starts the same services.

Tested on 27 December 2026 on both machines:

- **On the LattePanda** the script found `streaming`, `dashboard` and `camera`, and plain
  `docker compose up -d` then ran exactly those three.
- **On the Raspberry Pi 4** it said `a Raspberry Pi, no RealSense on USB` and chose
  `motion`, with 994 for `i2c`, 102 for `input` and 44 for `video`.

### The first run on the robot

The Pi is a Raspberry Pi 4 with 8 GB, aarch64, on Debian 12. On 27 December 2026:

- **The image built on the Pi from an empty cache in about 1 h 15 min.** A second build
  that day, with the cache warm, took about 25 minutes, and `hexapod-motion` was recreated
  from it. That image has the correction of the right stick; nobody has moved the stick on
  the Pi since, so it is not confirmed there.
- `hexapod-motion` started and reported healthy, with `HEXAPOD_WITH_SERVOS=false` in
  `.env`, which was the owner's choice. The joy, joypad, bridge and gait nodes were up,
  and the PS3 controller was opened.
- **The servos were not switched on.** Nothing has moved under the new services.
- The old single container, `hexapod`, was stopped and not removed. Compose reports it as
  an orphan; `docker rm hexapod` clears that once nobody wants it back.
- The Pi had no camera that day. The D455 moved to it on 29 December.
- **The two machines were then joined into one graph**, each naming the other in
  `HEXAPOD_ROS_PEERS`, and the control topics crossed: see [two machines](#two-machines).

The profiles can also be named by hand, without the script:

```sh
docker compose --profile robot up -d                     # on the robot
docker compose --profile station up -d                   # on the station
docker compose --profile robot --profile station up -d   # one machine does both
docker compose --profile robot up -d motion              # a robot without a camera
```

Then the GIDs are the defaults of `compose.yaml` unless set, see
[below](#what-each-container-is-given).

There is no `HEXAPOD_WITH_CAMERA`, `HEXAPOD_WITH_STREAMING` or
`HEXAPOD_WITH_DASHBOARD` any more: starting the service is the switch.

On two machines the control topics and the raw pictures crossed, see
[two machines](#two-machines). On one machine all four ran, below.

### All four on one machine, measured

On the LattePanda 3 Delta on 27 December 2026, with
`docker compose --profile robot --profile station up -d`, the servos and the joypad
switched off because neither is attached there, and the image built from this tree:

- **4 of 4 started.** `motion`, `streaming` and `dashboard` reported healthy; `camera`,
  which has no health check, logged `RealSense Node Is Up!`.
- **Topics crossed the containers**, from `camera` to `dashboard` and to `streaming`:
  the host's network with the host's IPC namespace works on one machine.

With nobody watching, in percent of one core, read from `/proc` over 10 to 14 s:

| Process | Service | Share of one core |
|---|---|---|
| `hexapod_bridge_node` | `motion` | 4.5 % |
| `realsense2_camera_node` | `camera` | 4.4 % |
| `hexapod_dashboard` | `dashboard` | 3.0 % |
| `hexapod_gait_node` | `motion` | 1.8 % |
| a WebSocket bridge, since removed | `dashboard` | 1.7 % |
| `robot_state_publisher` | `dashboard` | 0.7 % |
| camera watchdog | `camera` | 0.7 % |
| depth preview | `dashboard` | 0.1 % |
| `republish` | `dashboard` | 0.0 % |
| `mediamtx` | `streaming` | 0.0 % |
| **everything** | | **about 17 %** |

The processor was held at 400 MHz of 2900 by a thermal limit, so these are pessimistic.
What a viewer adds is in [the dashboard](dashboard.md#what-a-viewer-costs) and
[streaming the camera](camera-streaming.md#what-it-costs).

### One network, one shared memory

All four services use `network_mode: host` and `ipc: host`, for two reasons that
`compose.yaml` records:

- **They are one ROS graph**, and DDS finds its peers by address. Behind Docker's
  bridge network each container has an address of its own, and the camera would
  publish to nobody.
- **Fast DDS moves messages between two processes of one machine through shared
  memory**, and it decides that they are on one machine from the address, which
  host networking makes the same. Each container has its own `/dev/shm` unless told
  otherwise, so the two agree on a segment only one of them can see: they discover
  each other and nothing arrives. Sharing the host's IPC namespace makes the
  segment the same.

The consequence: **there is no `ports:` list**. A port a service listens on is a
port of the machine, on every interface. To move one, change the port itself: the
variables below for ZeroMQ, `config/mediamtx.yml` for the three of the
camera. `HEXAPOD_RTSP_PORT`, `HEXAPOD_HLS_PORT` and `HEXAPOD_WEBRTC_PORT` are gone.
What this means for who can reach the robot is in [SECURITY.md](../SECURITY.md).

`hexapod-dry` is the exception. It keeps Docker's network, a published port and a
graph of its own.

## What each container is given

| Service | Given | Why |
|---|---|---|
| `motion`, `camera` | `/dev` bind-mounted | Every device node, including ones plugged in after the container started |
| `motion` | cgroup rule `c 89:*` | `/dev/i2c-*`, the two PCA9685 boards |
| `motion` | cgroup rule `c 13:*` | `/dev/input/*`, the joystick `js<N>` and its motion sensor `event<N>`, whose numbers change when it is re-paired. **The rule covers every input device of the host**, a keyboard too; the node opens only the one named in `joypad.yaml` |
| `motion` | groups `i2c` and `input`, by GID | The device nodes belong to host groups the image's user is not in |
| `camera` | cgroup rule `c 81:*` | `/dev/video*`, the RealSense D455 |
| `camera` | cgroup rule `c 189:*` | `/dev/bus/usb/*`, the camera's control channel |
| `camera` | group `video`, by GID | As above |
| `streaming`, `dashboard` | no device | They read topics and serve sockets |
| all four | the host's network and IPC namespace | See [above](#one-network-one-shared-memory) |

The split narrowed the reach of each container: the service that holds the I2C bus
cannot open the camera, and the one that reads the camera cannot reach the I2C bus.

The GIDs default to those of the Pi the robot runs on: 994 for `i2c`, 102 for
`input`, 44 for `video`. Another host may have others; `HEXAPOD_I2C_GID`,
`HEXAPOD_INPUT_GID` and `HEXAPOD_VIDEO_GID` override them, and
`scripts/configure-machine.sh` writes all three into `.env`.

`devices:` would have been the obvious way to pass the hardware, and it is the
wrong one here: it is checked before the container is created, so a single
unplugged camera stops the service from starting at all.

```sh
$ docker run --device /dev/video99 hexapod:latest true
error gathering device information while adding custom device
"/dev/video99": no such file or directory
```

Bind-mounting `/dev` removes that precondition and, as a bonus, propagates
hot-plugged devices into a running container. It does not widen what the
container may touch: the cgroup rules above are the access policy, and anything
outside them is refused even to root — `/dev/mem` is visible inside and answers
`Operation not permitted`. The process runs as an unprivileged user.

## Configuration

Nothing robot-specific is baked into the image. Every value in the compose file
is an environment variable that the launch file turns into a ROS parameter
override. These belong to `motion`:

| Variable | Overrides | Default |
|---|---|---|
| `HEXAPOD_BRIDGE_PORT` | the port of `endpoint`, poses in | `5556` |
| `HEXAPOD_JOYPAD_PORT` | the port of `joypad_endpoint`, joypad out | `5557` |
| `HEXAPOD_GAIT_PORT` | the port of `gait_endpoint`, walk out | `5558` |
| `HEXAPOD_GAIT_SETTINGS_PORT` | the port of `gait_settings_endpoint`, gait and speed in | `5559` |
| `HEXAPOD_SERVO_WRITE_INTERVAL_MS` | `stream_write_interval_ms` | `50` |
| `HEXAPOD_SERVO_MIN_WRITE_INTERVAL_MS` | `min_write_interval_ms` | `0` |
| `HEXAPOD_SERVO_MAX_JOINT_SPEED_DEG_S` | `max_joint_speed_deg_s` | `30.0` |
| `HEXAPOD_JOYPAD_TILT_ROLL_SIGN` | `tilt_roll_sign`: 1, or -1 when the body [leans to the wrong side](gait.md#the-tilt-of-the-joypad). Anything else switches the tilt off, with an error in the log | `1` |
| `HEXAPOD_JOYPAD_TILT_PITCH_SIGN` | `tilt_pitch_sign`: the same for front and back | `1` |

The four port variables used to choose the port Docker published; they now set the
port the bridge binds, always on `0.0.0.0`. An address in front of the number, as in
`127.0.0.1:5556`, no longer works. The other values of the bridge are written in
`compose.yaml` itself and are changed there:

| Variable in the container | Overrides | Value |
|---|---|---|
| `HEXAPOD_BRIDGE_ENDPOINT` | `endpoint` | `tcp://0.0.0.0:<HEXAPOD_BRIDGE_PORT>` |
| `HEXAPOD_BRIDGE_JOYPAD_ENDPOINT` | `joypad_endpoint` | `tcp://0.0.0.0:<HEXAPOD_JOYPAD_PORT>` |
| `HEXAPOD_BRIDGE_GAIT_ENDPOINT` | `gait_endpoint` | `tcp://0.0.0.0:<HEXAPOD_GAIT_PORT>` |
| `HEXAPOD_BRIDGE_GAIT_SETTINGS_ENDPOINT` | `gait_settings_endpoint` | `tcp://0.0.0.0:<HEXAPOD_GAIT_SETTINGS_PORT>` |
| `HEXAPOD_BRIDGE_BIND` | `bind` | `true` |
| `HEXAPOD_BRIDGE_OUTPUT_TOPIC` | `output_topic` | `joint_command` |
| `HEXAPOD_BRIDGE_POLL_PERIOD_MS` | `poll_period_ms` | `5` |
| `HEXAPOD_BRIDGE_STREAM_TIMEOUT_MS` | `stream_timeout_ms` | `500` |

Changing one is an edit and a restart, not a rebuild. The defaults behind them
live in `bridge.yaml`, `joypad.yaml` and `servoconfiguration.yaml`, which are the single source of
truth — the compose file only overrides what varies between deployments.

A variable that is set but cannot be read stops the launch instead of falling
back to the file value, so a typo in the compose file surfaces immediately.

### Switches

Which service runs is decided by starting it. Inside a service, these decide which
part is used, so a board that is not wired is a choice rather than a wall of
respawn errors:

| Variable | Service | Starts | Default |
|---|---|---|---|
| `HEXAPOD_WITH_SERVOS` | `motion` | The servomotor node, on the I2C bus | `true` |
| `HEXAPOD_WITH_JOYPAD` | `motion` | The joystick driver and the remapper | `true` |
| `HEXAPOD_WITH_BRIDGE` | `motion` | The ZeroMQ bridge | `true` |
| `HEXAPOD_WITH_GAIT` | `motion` | The walking cycle | `true` |
| `HEXAPOD_WALK_FROM_GAIT` | `motion` | The walk as a source of poses: the armed robot walks from the joypad when Maya is silent, see [without Maya](gait.md#without-maya). **Off unless you turn it on, and with the servos on it moves the real legs** | `false` |
| `HEXAPOD_WITH_ALIGNED_DEPTH` | `camera` | Depth warped onto the colour picture, `/d455/aligned_depth_to_color` | `false` |
| `HEXAPOD_WITH_INFRARED` | `camera` | The left infrared picture, for the layer `IR` of the viewer | `false` |
| `HEXAPOD_WITH_IMU` | `camera` | The gyroscope and the accelerometer of the camera; needs `compose.imu.yaml`, see [the IMU on a PC](vision.md#on-a-pc-the-imu-through-the-kernel) | `false` |
| `HEXAPOD_DEPTH_PRESET` | `camera` | Not a part but a setting: how the camera computes the depth, by [name](vision.md#the-depth-preset). A name it does not know ends the service | `as_is` |
| `HEXAPOD_DEPTH_PROFILE` | `camera`, `streaming` | Width x height x pictures a second of the depth and of the infrared, out of [the list](vision.md#the-profiles). Any other ends the service | `848x480x30` |
| `HEXAPOD_COLOR_PROFILE` | `camera`, `streaming` | The same for the colour picture | `640x480x30` |
| `HEXAPOD_CAMERA_WATCHDOG_S` | `camera` | Seconds of silence, of the colour, the depth or, with `HEXAPOD_WITH_IMU=true`, the gyroscope of a camera that was sending it, after which the service ends and is restarted; `0` turns the watchdog off. See [health](#health) | `15` |
| `HEXAPOD_CAMERA_CPU_SHARES`, `HEXAPOD_MOTION_CPU_SHARES`, `HEXAPOD_CGROUP_PARENT` | `motion`, `camera` | Who gets the processor first, see [below](#who-gets-the-processor-first) | `10240`, `262144`, `hexapod.slice` |

```sh
HEXAPOD_WITH_SERVOS=false docker compose --profile robot up -d   # boards not wired yet
```

The aligned depth of the camera used to be always on. It is work the camera node does for every
picture, on the robot, whether or not anybody reads the result: leave it off unless
something subscribes to it. The dashboard does not: it lays the depth over the colour picture itself.

Unlike the port variables, these are arguments of the launch file, or settings of the container itself, baked into the
container when it is created — `up -d` with a different value recreates it, a
reboot brings back whatever was set last.

### The other services

| Variable | Service | Meaning | Default |
|---|---|---|---|
| `HEXAPOD_STREAM_ENCODER` | `streaming` | ffmpeg encoder, see [streaming the camera](camera-streaming.md#parameters) | `libx264` |
| `HEXAPOD_STREAM_DEPTH_MIN_M` | `streaming` | near end of the depth heatmap, metres | `0.3` |
| `HEXAPOD_STREAM_DEPTH_MAX_M` | `streaming` | far end of the depth heatmap, metres | `4.0` |
| `HEXAPOD_GATEWAY_PORT` | `dashboard` | the port of the web viewer and of the programs, see [the gateway](gateway-protocol.md#parameters) | `8090` |
| `HEXAPOD_GATEWAY_ADDRESS` | `dashboard` | the address it listens on; `127.0.0.1` keeps it to the machine | `0.0.0.0` |
| `HEXAPOD_GATEWAY_HOSTS` | `dashboard` | the names a browser may open it by, with commas between them; an IP address always works, see [which pages](gateway-protocol.md#which-pages-may-read-it) | none |
| `HEXAPOD_GATEWAY_COMMANDS` | `dashboard` | whether viewers on a private network or Tailscale may arm the robot, stop it and set its walk, see [commands](gateway-protocol.md#commands); `false` makes the gateway read-only | `true` |
| `HEXAPOD_POINTS_FILE` | `dashboard` | the name of a file of [points of a room](points-from-camera.md) in the folder below, such as `room.pts`. **Whoever reaches the port can then fetch it**; empty serves none | empty |
| `HEXAPOD_POINTS_DIR` | `dashboard` | the folder of this machine it is in, mounted read-only. Docker makes a missing one as root | `./points` |
| `HEXAPOD_DEPTH_ALIGNMENT` | `dashboard` | whether the depth, the obstacles and the infrared picture are laid over the colour picture, on the station, see [the previews](dashboard.md#the-previews); `false` shows them as their own lens saw them | `true` |
| `HEXAPOD_DEPTH_TOPIC` | `dashboard` | the depth they are made from. `/d455/aligned_depth_to_color/image_raw`, aligned by the camera node, needs `HEXAPOD_DEPTH_ALIGNMENT=false` | `/d455/depth/image_rect_raw` |
| `HEXAPOD_WITH_LOGGER` | `dashboard` | whether [what happens is written down](logging.md) | `true` |
| `HEXAPOD_LOG_DIR` | `dashboard` | the folder of this machine the files go to. Any other than the default has to exist and belong to user 1000 | `./robot_logs` |
| `HEXAPOD_LOG_TOTAL_MB` | `dashboard` | the most all those files take together, megabytes, 40 at least: with less the logger does not start | `1000` |
| `HEXAPOD_LOG_DATA_RATE_HZ` | `dashboard` | how often at most a pose and a step are written, 0.1 to 10 a second | `10.0` |
| `HEXAPOD_ROS_DISCOVERY_RANGE` | all four | `ROS_AUTOMATIC_DISCOVERY_RANGE`; no effect with `compose.peers.yaml` | `LOCALHOST` |
| `HEXAPOD_ROS_PEERS` | all four | the IPv4 address of the other machine, see [two machines](#two-machines) | empty |
| `HEXAPOD_ROS_INTERFACE` | all four | the interface that leads there, written by `scripts/configure-machine.sh`; `any` for all of them | empty |
| `ROS_DOMAIN_ID` | all four | the DDS domain | `0` |
| `HEXAPOD_TAG` | all | the tag of the image | `latest` |

## Who gets the processor first

The camera loses pictures when it is not served in time, so `camera` and `motion` get a branch
of the processor of their own, `hexapod.slice`, and inside it `motion` comes first.

| Variable | Default | Is |
|---|---|---|
| `HEXAPOD_CGROUP_PARENT` | `hexapod.slice` | the branch both services are in. `system.slice` puts them back among the other containers |
| `HEXAPOD_CAMERA_CPU_SHARES` | `10240` | the weight of `camera` in it, 2 to 262144; 1024 is that of a container nobody gave any |
| `HEXAPOD_MOTION_CPU_SHARES` | `262144` | the weight of `motion` in it, the most Docker takes |

**Shares alone would not have been enough.** With cgroup v2 the kernel divides the processor
from the top: first between `system.slice`, where Docker puts every container beside the services of the
host, and `user.slice`, where a desktop and its terminals run. Shares count only
[among neighbours](https://www.kernel.org/doc/html/latest/admin-guide/cgroup-v2.html#weights), so
they lift the camera over `streaming` and `dashboard` and not over a terminal. In a slice of its own
beside those two, it has a claim to a third of the processor when both want all of it, and to more when they
do not: 1.3 cores of 4, of which the camera uses 0.6.

**The same rule makes `nice` weak**: it orders the processes of one container. A compilation under `nice -n 19` in a
container of its own weighs as much as the camera did, 100. To make a container give way, start it with
`docker run --cpu-shares 2`.

**Nobody is starved, and the legs least of all.** Weights matter only while the processor is full, and
what one group leaves is free for the rest. On a machine that runs both, `motion` weighs 10000 and
`camera` 639. No value of the camera outranks the most Docker takes; only somebody who lowers
`HEXAPOD_MOTION_CPU_SHARES` or takes one service out of the slice can undo that. **With the shares of `motion` below
those of `camera` in `.env`, `motion` does not start**: its launch file compares the two and ends with an error that names both.
It is checked there because that runs on the robot at every start; `configure-machine.sh` runs once, before anybody edits the file. It
compares what `.env` of that machine says, not what the kernel did.

**The first `docker compose up -d` after this change recreates `motion`**, because its slice and its weight are new. The servo node ends
with the old container and the new one starts stopped. Do it with the robot supported and disarmed.

| Considered | Not taken, because |
|---|---|
| `cpuset`, a core of its own | takes a quarter of the machine from everybody, the camera's own other threads included, on both machines, also when the camera is idle |
| `cap_add: SYS_NICE` with a nice value | nice does not reach beyond the container, and the process is not root, so the capability would not reach it without a change to the image |
| a real-time class, `ulimits: rtprio` | it needs a budget. `cpu_rt_runtime` is not available: this kernel is built without `CONFIG_RT_GROUP_SCHED`, and cgroup v2 cannot limit real-time processes. A thread that spins would hold a core |

Docker turns shares into the `cpu.weight` of cgroup v2, and **the rule changed with
[runc 1.3.2](https://github.com/opencontainers/runc/releases/tag/v1.3.2)**: 1024 shares used to become 39, less than the 100 of a
container nobody gave any, and become 100 now. 10240 is above 100 by either rule, 391 or 639, which is why it is the
default and not 2048, which the old rule makes 79.

Read on the LattePanda on 28 December 2026: Docker 29.1.3, Compose 2.40.3, runc 1.4.0, cgroup v2 with the
systemd driver. With the driver `cgroupfs` a parent without a leading `/` lies
[below the group of the daemon](https://docs.docker.com/reference/cli/dockerd/#default-cgroup-parent): use
`/hexapod.slice` there. **Not tried on the Pi**, whose driver and runc were not read.

- **Rootless Docker was not tried.** It may use a weight only if the CPU controller was delegated to the user, and its slice may lie below that of the
  user: check the slice and the weight the container really got.
- **cgroup v1 was not tried.** It has no `cpu.weight`: check `cpu.shares` of the container, and which group is its parent.

Look with

```sh
docker info | grep -i cgroup
systemd-cgls /hexapod.slice
cat /sys/fs/cgroup/hexapod.slice/docker-*/cpu.weight
```

In the runs of 28 and 29 December 2026 the camera [stalled](vision.md#a-camera-that-stops) seven times in ten minutes beside one
compilation without this, and not once in fifteen with it. **It is not a cure**: that same night it stalled once with the priority on,
during an image build. The [table](vision.md#priority-and-rate-measured) also has
what did not change.

## Two machines

> **Raw pictures cross the cable, since 29 December 2026.** Colour, depth and infrared of the
> camera on the Pi reach the dashboard on the LattePanda, see [measured](#raw-pictures-measured).
> Wi-Fi, Tailscale as the link and servos that are switched on are unverified.

With the default, `HEXAPOD_ROS_DISCOVERY_RANGE=LOCALHOST`, DDS stays on the machine,
which is right when one computer runs everything. With a robot and a station, connect the
cable and name the other machine in `.env` of each. **On the robot**, the address of the station:

```sh
echo HEXAPOD_ROS_PEERS=192.168.1.63 >> .env
```

**On the station**, the address of the robot:

```sh
echo HEXAPOD_ROS_PEERS=192.168.1.41 >> .env
```

Then, on both:

```sh
scripts/configure-machine.sh
docker compose up -d
scripts/check-ros-link.sh     # once they are up
```

Those are the wired addresses of the LattePanda and of the Pi, as they were that day. The
script finds the interface that leads to the other machine and writes two lines:
`HEXAPOD_ROS_INTERFACE`, and `compose.peers.yaml` in `COMPOSE_FILE`. **Both machines need
it.** No image has to be built: the settings are in `docker/fastdds-peers.xml`, which the
containers read when they start. A machine alone uses neither file.

What the profile does, for Fast DDS 2.14.8 and `rmw_fastrtps` 8.4.6, those of the image:

- **ROS speaks over that interface and the loopback, and to that one address.** Nothing goes
  through Tailscale or Wi-Fi, and no multicast is opened.
- It asks for a receive buffer of 4 MB, which the kernel cuts to `net.core.rmem_max`: 4194304 on
  the LattePanda, 212992 on the Pi, where nothing large arrives.

Its limits:

- **One peer**, an IPv4 address on the network of the interface. With several, a name, an address
  behind a router, one of Tailscale or the machine's own, the script says so, ends with 1 and
  leaves `.env` as it was. It does the same when the cable is out, so running it then takes nothing away.
- **ROS on every interface has to be asked for**, with `HEXAPOD_ROS_INTERFACE=any` in `.env`. The script then
  leaves the profile out, and with more than one way to the peer no picture arrives.
- **`HEXAPOD_ROS_DISCOVERY_RANGE` has no effect with it.**
- **The interface needs its address when the containers start.** Fast DDS looks for it once. Without
  one, after a reboot with the cable out or a late DHCP lease for example, the node is left with the loopback
  and hears nothing of the other machine, also when the address comes later, and logs no error.
  `scripts/check-ros-link.sh` names such processes. `docker compose restart` puts it right, once
  `ip -4 addr show dev eth0`, or whatever `HEXAPOD_ROS_INTERFACE` is, shows an address. On the robot that restarts `motion`
  too: support it first. This was read in the source; neither a reboot nor pulling the cable out was tried.
- **Fast DDS does not stop at a profile it cannot read.** It logs `XMLPARSER` errors and opens
  itself to every interface and to multicast, and the topics still arrive. This happened here with one
  wrong word. `scripts/check-ros-link.sh` looks at the sockets and finds it.

`HEXAPOD_ROS_DISCOVERY_RANGE=SUBNET`, without peers, is the other way: every machine of the network that runs ROS on
this domain joins, wanted or not. **None of this is authentication.** A machine that can reach the robot can
publish on its topics, `joint_command` and `motion_enabled` included: read
[SECURITY.md](../SECURITY.md) before a robot with servos is put on a network it
shares. **That is no longer a plan: the peers are set on the Pi.** Its servos are off,
`HEXAPOD_WITH_SERVOS=false`, and nothing else stands between the network and them.

### Why no picture arrived

On 29 December, with the peers set and no profile, the Pi sent 696 Mbit/s and three pictures in
a minute reached a reader on the station. The two halves of the cause:

- **Every picture was sent twice.** Each machine announces all its addresses, and Fast DDS sends to each:
  once over the cable and once through Tailscale, 173 Mbit/s, for which `tailscaled` took 1.3 cores of the
  Pi and still lost parts.
- **The parts that were lost blocked the rest.** A picture goes out as UDP datagrams of 64 kB, which
  the kernel cuts into fragments of 1.5 kB. Those of an incomplete datagram wait 30 s for the missing one
  (`net.ipv4.ipfrag_time`) in a memory of 4 MB (`ipfrag_high_thresh`) that all interfaces share. It was full, 4194664
  bytes of 4194304, and then the fragments that came by the cable were thrown away too: 212 datagrams put together and 2.6
  million failures in 45 s. The pictures that did arrive were 30 s apart. The ROS documentation
  [describes it](https://docs.ros.org/en/jazzy/How-To-Guides/DDS-tuning.html) for Wi-Fi.

`grep FRAG /proc/net/sockstat` on the station shows that memory. It should be near 0 and is not a
setting to raise first: here one path less was enough.

### Raw pictures, measured

On 29 December 2026, 60 s each, the camera on the Pi with infrared and IMU on, the servos off. "Dashboard" is one viewer with
every layer open; the reader beside it is a Python node that takes the three raw topics as well.

| | Peers alone, before | With the profile |
|---|---|---|
| Raw colour, depth, infrared at the reader, beside the dashboard | 0.03, 0.07, 0.12 Hz | 22.6, 27.0, 29.9 Hz, the cable full |
| Colour, depth, infrared at the viewer, dashboard alone | 0.07, 0.07, 0.05 a second | 30.0, 4.5, 8.3 a second |
| `camera_info` of colour and depth, dashboard alone | 17.3, 20.6 Hz | 30.0, 29.5 Hz |
| `gait/state`, dashboard alone: rate, longest gap | 50 Hz, 44 ms | 50 Hz, 43 ms |
| Sent by the Pi on `eth0`, dashboard and reader | 707 Mbit/s | 888 Mbit/s |
| Sent by the Pi on `eth0`, dashboard alone | 607 Mbit/s | 550 Mbit/s |
| Sent by the Pi on `tailscale0` | 180 Mbit/s | 0.6 Mbit/s |
| `tailscaled`, camera node, on the Pi | 135 %, 80 % of a core | 2.4 %, 83 % |
| Datagrams put together, failures, in 45 s | 434, 2.7 million | 49252, 0 |
| Pi: temperature, throttled | 67 °C, no | 62 °C, no |

The viewer gets depth and infrared slower by design, [5 and 10 a second](dashboard.md#the-previews) at most.

**About 870 Mbit/s is what the cable carries**, and beyond it pictures are lost, colour first. That is reached by the
dashboard with a second reader of all three: `gait/state` still came at 50 Hz, with gaps up to 75 ms. With the colour and
the depth stream watched beside the dashboard, the cable was as full and the LattePanda busy to 94 %: the viewer
got 24 colour pictures a second, and `gait/state` came at 49.5 Hz with a longest gap of 129 ms.

Two other ways were tried that day and not taken:

| Tried | Result |
|---|---|
| Datagrams of 1472 bytes, which need no putting together | 18 colour pictures a second: a system call for each took 132 % of a core of the Pi, and its camera node could not keep up |
| TCP, as in the mode `LARGE_DATA` of Fast DDS | 30 a second, but after one start in four the gateway got no colour at all, and nothing said so |

`FASTDDS_BUILTIN_TRANSPORTS`, where `LARGE_DATA` is normally chosen, would have had no effect: in the range `LOCALHOST` the RMW
puts its own transports in place of the built-in ones.

**The camera node hung once while it started**, at two cores and without a picture, with an earlier version of the
profile. It did not in the twenty or so starts with the profile that followed, nor in ten without it. The cause is not known, and the
watchdog does not see it, because that camera never streamed: `docker compose restart camera` ended it.

### The first run, control topics only

On 27 December 2026, wired Ethernet, `ROS_DOMAIN_ID` 0 on both, the discovery range left
at `LOCALHOST` on both. ufw is active on the LattePanda and did not get in the way; the Pi
runs no firewall.

- **From the `dashboard` container on the LattePanda** the nodes of the Pi are listed
  beside its own: `hexapod_gait`, `hexapod_bridge`, `controller_node`, `joy_node`.
- **`/gait/state` arrives at 50.003 Hz**: 555 messages, 12 to 25 ms apart, standard
  deviation 0.8 ms. `/joypad/state` arrives at 16 Hz.
- `ros2 topic info -v /gait/state` shows one publisher, `hexapod_gait` on the Pi, and two
  subscribers: `hexapod_bridge` on the Pi and `hexapod_dashboard` on the LattePanda.
- `/dashboard/status` reads `gait_state_age_s` 0.020, `joypad_state_age_s` 0.097 and
  `motion_enabled_age_s` 0.067.
- Through the WebSocket bridge of the time `/gait/state` came at 49.7 a second, `/dashboard/track` and
  `/dashboard/footholds` at 10.0 each: the walk on the dashboard is that of the robot.
- **From the `motion` container on the Pi** the camera topics of the LattePanda are
  listed, `/d455/color/image_raw` among them. Listed, not received.
- **Discovery is not immediate.** A `ros2 topic list` straight after the start showed
  nothing of the other machine; a later one with `--spin-time 15` showed everything.

That day the Ethernet port of the Pi had come up at 100 Mbit/s and the camera was on the
LattePanda. Asked from the Pi for its pictures, 6.2 of 30 colour pictures a second arrived. The
port came up at 1000 on 29 December.

Not tested:

- **The servos.** They were off at the Pi by the owner's choice, so nothing was armed or
  moved across the link.
- Wi-Fi or Tailscale as the link.
- A third machine trying to join.

### What crosses the link

The camera service publishes raw pictures only: no alignment, no compression, no
encoding.

| Topic | Picture | Size on the wire |
|---|---|---|
| `/d455/color/image_raw` | 640×480, `rgb8`, 30 Hz | 27.6 MB/s |
| `/d455/depth/image_rect_raw` | 848×480, `16UC1`, 30 Hz | 24.4 MB/s |
| `/d455/infra1/image_rect_raw`, if on | 848×480, `mono8`, 30 Hz | 12.2 MB/s |

Those are the sizes of the pictures at the default [profiles](vision.md#the-profiles), worked out
from their dimensions. Half the rate is half of it. They cross only while something on the station
subscribes: a stream somebody watches, or a camera tab open in the dashboard. All three are
64 MB/s, 514 Mbit/s. **That needs the cable: wired gigabit Ethernet. Wi-Fi cannot carry it.**

**Every process that reads a picture gets a copy of its own over the cable.** The dashboard with all its layers
open takes one of each. A viewer of the `color` stream adds 221 Mbit/s, one of `depth` 195, and each further
viewer of the same stream nothing.

The research in `docs/research/00-sintesi.md` and `01-architettura-calcolo.md`
recommends compressed pictures and `rmw_zenoh` for Wi-Fi. The image has only
`rmw_fastrtps`, so that is future work, see [TODO.md](../TODO.md#containers-and-the-two-machines).

## The IMU overlay

`compose.imu.yaml` widens what the `camera` container may touch so that librealsense
can read the IMU through the kernel. It is for a host whose kernel has the HID
sensor drivers — an x86 PC, not Raspberry Pi OS, where it changes nothing:

```sh
HEXAPOD_WITH_IMU=true \
HEXAPOD_IIO_MAJOR="$(awk '$2 == "iio" {print $1}' /proc/devices)" \
  docker compose -f compose.yaml -f compose.imu.yaml --profile robot up -d camera
```

`scripts/configure-machine.sh` writes `HEXAPOD_IIO_MAJOR` and
`COMPOSE_FILE=compose.yaml:compose.imu.yaml` to `.env` when the kernel shows the IMU of the camera and
[the udev rules](vision.md#on-a-pc-the-imu-through-the-kernel) were applied to it. Then
`HEXAPOD_WITH_IMU=true` in `.env` is all that is missing. It removes the two again when the
IMU is gone, and leaves a `COMPOSE_FILE` of your own alone.

**Run it again after an update of the kernel**, before the camera is recreated. The kernel gives
the number out when it starts, and with an old one the camera node gives up colour and depth along with the IMU.

What the three lines of that file lift, what was tried and what was not, are in
[the IMU on a PC](vision.md#on-a-pc-the-imu-through-the-kernel).

## The dry profile

`--profile dry` runs the same image with `with_servos:=false` and
`with_joypad:=false`. It opens the ZeroMQ port and publishes `joint_command`
without touching the I2C bus, which is what to use on a workstation, or on a Pi
before anything is wired. It keeps Docker's own network, `shm_size: 256m` and
`ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST`, so its graph is its own. Here
`HEXAPOD_BRIDGE_PORT` is still the port Docker publishes — the same port `motion`
binds, so beside `motion` one of the two needs another `HEXAPOD_BRIDGE_PORT`.

## Health

No health check asks the ROS graph. Three ask about a socket their service binds, and
`dashboard` about its other programs as well:

| Service | Probe | Every |
|---|---|---|
| `motion` | connects to the joypad port of the bridge, 5557, and closes | 30 s |
| `streaming` | looks for a listening socket on the RTSP port, 8554, in `/proc/net/tcp` | 30 s |
| `dashboard` | asks the gateway for `/healthz`, and looks for its other four programs, each running for ten seconds or more, with `pgrep` | 30 s |
| `camera` | none; a [watchdog](#health) ends the service when the camera stalls | |

```sh
bash -c 'exec 3<>/dev/tcp/127.0.0.1/5557'
```

A node that has crashed on start-up still leaves a running container if you only
check for a process; a socket nobody bound catches it. For `motion` it used to be
`ros2 topic list --no-daemon --spin-time 5 | grep joint_command`, which answers the same
question through the ROS graph. Measured in the container on 27 December 2026, that
probe cost 7.6 s of CPU and 22 s of wall time, against 0.02 s for this one.
Neither notices a node that hangs with its sockets open.

**`dashboard` looks for its programs**: the dashboard node, `robot_state_publisher`, the
depth preview and `republish`. The launch file starts again a program that ends, so one that
cannot start may well be there when somebody looks, but not ten seconds old. The check
does not notice one of these four hanging, and says nothing about whether a topic arrives.

The gateway is asked over HTTP. It answers `503` when its ROS side has not moved for five
seconds, so a gateway that hangs is noticed, in either half.

`bash` is named because `CMD-SHELL` runs `/bin/sh`, which is `dash` in this image and
has no `/dev/tcp`. The probe sends nothing: a `PUB` socket ignores a peer that never
completes the ZeroMQ greeting.

**`streaming` does not connect**, though it did at first: MediaMTX logged two INFO lines a
probe, every 30 s for ever, in the log somebody reads to find a real error. Its check now
reads the table of the kernel for a socket in the state LISTEN on the port, which nobody
logs. `motion` still connects: a ZeroMQ `PUB` socket says nothing about it.

**The camera has no health check; it has a watchdog instead.** Its node listens on
no socket, and the only other question to ask is one of the ROS graph, at 7.6 s of
CPU an answer. A health check would also only mark the container: Docker does not
restart one for being unhealthy.

`hexapod_camera_watchdog_node` runs beside the camera node and listens to the
`camera_info` of the depth and of the colour stream, a few hundred bytes sent with
every picture, so the camera copies no picture for it. It says nothing about a
stream until its first picture arrives: a camera that is not plugged in is not a
camera that froze, and restarting for it would only loop. When pictures that were
arriving on either stream stop for `HEXAPOD_CAMERA_WATCHDOG_S` seconds, or with `HEXAPOD_WITH_IMU=true` the samples
of the gyroscope, it exits with 1, its exit ends the whole
launch, and `restart: unless-stopped` starts the container again, which resets the
camera (`initial_reset`). Why it exists is in
[a camera that stops](vision.md#a-camera-that-stops).

- **It ends everything its launch started.** `camera_watchdog_s` of
  `hexapod.launch.py` is 0, off, by default, and must stay off wherever the servos
  run in the same launch. Only the `camera` service sets it.
- **Tested on 27 December 2026** by freezing the camera node with `SIGSTOP`: 15 s later
  the watchdog logged `no picture on /d455/depth/camera_info any more: the camera has
  stalled`, the launch ended, Docker restarted the container (`RestartCount` 0 to 1),
  and `RealSense Node Is Up!` came 34 s after the freeze.
- **It then met a real stall and restarted the camera, but late**: it watched the depth
  alone, and the colour had stopped a quarter of an hour before. It watches both
  streams since, through its parameter `topics`. On the rebuilt image it logged that it
  is watching both and that each is delivering. **A colour stream stopping alone has not
  been provoked**, and nothing was tried on the Pi.

## Looking at a running robot

The container names are fixed, so plain `docker` reaches each one whichever profile
is set:

```sh
docker ps --filter name=hexapod-                 # which are up, and their health
docker logs -f hexapod-motion                    # or -camera, -streaming, -dashboard
docker exec -it hexapod-camera /usr/local/bin/entrypoint.sh bash   # a shell with ROS sourced
docker restart hexapod-camera                    # after the camera was lost
```

`docker exec` does not pass through the entrypoint, which is what puts ROS and the
workspace on the path: name it, as above, or source `/opt/ros/$ROS_DISTRO/setup.bash`
and `/opt/hexapod/setup.bash` by hand.

With `COMPOSE_PROFILES` in `.env`, which `scripts/configure-machine.sh` writes,
`docker compose ps` and `docker compose logs -f` cover the services of that machine.

To look at the camera itself with Intel's own tools, see
[the vision notes](vision.md#looking-at-the-camera-with-intels-tools).

## Upgrading ROS

One line:

```sh
ROS_DISTRO=kilted docker compose build
```

`ROS_DISTRO` is a build argument threaded through both stages, and nothing in
the Dockerfile hard-codes a distribution — the same property the dev container
has.

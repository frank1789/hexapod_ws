# hexapod_ws

ROS 2 workspace for an eighteen degree-of-freedom hexapod. Poses come from an
animation package over ZeroMQ or from a PS3 joypad, and drive eighteen servos
through two Adafruit PCA9685 boards on the I²C bus of a Raspberry Pi.

![How the nodes interact](doc/images/data-flow.svg)

The robot moves only after a person arms it: `start` on the joypad arms, `playstation`
stops, and nothing resumes by itself. See [the ZeroMQ bridge](doc/zeromq-bridge.md), and
[the servos](doc/servos.md) for how fast it follows.

- [Requirements](#requirements)
- [Build](#build)
- [Container](#container)
- [Test](#test)
- [Install](#install)
- [Run](#run)
- [Packages](#packages)
- [Documentation](#documentation)
- [Licence](#licence)

## Requirements

| | |
|---|---|
| ROS 2 | Jazzy (any distribution works; nothing hard-codes one) |
| Compiler | C++20, strict ISO, no GNU extensions |
| C++ packages | [vcpkg](https://vcpkg.io) manages `fmt`, `zeromq`, `cppzmq`, `eigen3`, `nlohmann-json`, `luajit`, `sol2` — see [`vcpkg.json`](vcpkg.json), with the versions pinned in [`vcpkg-configuration.json`](vcpkg-configuration.json) |
| Lua runtime | [LuaJIT](https://luajit.org) when it is installed, the reference interpreter otherwise. The scripts in `config/` stay Lua 5.1 so both work |
| System libraries | `libluajit-5.1-dev`, `liblua5.3-dev`, `libi2c-dev`, and `libzmq3-dev`, `libfmt-dev`, `nlohmann-json3-dev` when building without vcpkg |
| Fetched at configure time | [sol2](https://github.com/ThePhD/sol2) and [cppzmq](https://github.com/zeromq/cppzmq), only when neither vcpkg nor the system provides them |
| Workstation | Python with `pyzmq`, inside Maya or Blender |
| Hardware | Raspberry Pi with I²C enabled, two PCA9685 boards, separate 5 V servo supply |

The supported environment is the dev container in
[`.devcontainer`](.devcontainer), which pins Ubuntu 24.04, ROS 2 Jazzy and
clang. Upgrading either means changing `ROS_DISTRO` or `LLVM_VERSION` in
`devcontainer.json` and rebuilding the image; nothing else is version-specific.

Outside the container, install the dependencies with `rosdep`:

```sh
source /opt/ros/$ROS_DISTRO/setup.bash
rosdep install --from-paths src --ignore-src -y
```

### On a Raspberry Pi

The operating system on the card decides how to install:

| Operating system | How |
| --- | --- |
| Raspberry Pi OS Bookworm, 64-bit | [in a container](#raspberry-pi-os-in-a-container) |
| Ubuntu Server 24.04 LTS, 64-bit | [natively](#ubuntu-server-natively), or in a container |

#### Raspberry Pi OS, in a container

ROS 2 has no packages for Raspberry Pi OS, so the robot runs in a container that brings
its own Ubuntu. Install [Docker Engine](https://docs.docker.com/engine/install/debian/)
with the Compose plugin, and turn on I²C with `sudo raspi-config` under *Interface
Options*. Then, from the root of the workspace:

```sh
scripts/configure-machine.sh                             # once: writes .env for this machine
HEXAPOD_WITH_SERVOS=false docker compose up -d --build   # first start, servos off
docker compose up -d                                     # with the servos
```

The script finds that the machine is a Pi and chooses the `motion` service, and `camera`
if a RealSense is plugged in. Without the `.env` it writes, or `--profile robot` on the
command line, compose starts nothing. On the Pi of the robot it chose `motion`, and the
service started with the servos switched off; with the servos on it has not been run.

The first build compiles the C++ libraries from source and takes a while; later ones
reuse them. The switches and the configuration are under [Container](#container).

#### Ubuntu Server, natively

One command takes a freshly flashed Raspberry Pi 4 Model B or 5 to the point
where the workspace builds — packages, ROS 2, `rosdep`, the I²C interface, and a
build sized for the memory the board actually has:

```sh
./scripts/install-raspberrypi.sh          # --dry-run first, if you prefer
```

Run it as your normal user, not with `sudo`. It is idempotent, so re-running it
after a failure or a reboot only does the work still missing.

The script needs **Ubuntu Server 24.04 LTS, 64-bit**. Raspberry Pi OS is
Debian based and `packages.ros.org` publishes no suite for it, so ROS 2 cannot
be installed from apt there at all — the script checks and stops rather than
leaving a half-configured system. See
[the Raspberry Pi notes](doc/raspberry-pi.md) for the flags, what resolves
itself, and what to do when a step fails.

## Build

```sh
./build_exapod.sh                 # colcon build of the whole workspace, Release
```

or, for one package at a time:

```sh
source /opt/ros/$ROS_DISTRO/setup.bash
colcon build --symlink-install --packages-select hexapod_msgs
colcon build --symlink-install --packages-select hexapod_servomotor
```

`--symlink-install` is worth having: the Lua scripts and the launch files are
read from the install tree, so with symlinks an edit takes effect without
rebuilding.

`build_exapod.sh` uses vcpkg automatically when `VCPKG_ROOT` points at a
bootstrapped copy — which both the dev container and `docker/Dockerfile`
install — and falls back to the system packages when it does not. To do it by
hand:

```sh
colcon build --cmake-args \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_MANIFEST_MODE=OFF \
    -DVCPKG_INSTALLED_DIR="$VCPKG_INSTALLED"
```

Install the git hooks once per clone (the dev container does it for you):

```sh
pre-commit install
pre-commit run --all-files
```

## Container

The image builds the workspace and ships only what is needed to run it, which
is the intended way to put the robot on a Pi without installing a toolchain
there:

```sh
scripts/configure-machine.sh      # once on each machine: looks at it and writes .env
docker compose up -d --build      # starts the services that file names
docker compose --profile dry up   # no I2C hardware
```

The work is split by area and by machine. The **robot**, the Raspberry Pi in the body,
runs two services: `motion` (joypad, walking cycle, ZeroMQ bridge, servos) and `camera`
(the RealSense D455, published as the sensor gives it). The **station**, a LattePanda or a
PC, runs `streaming` (RTSP, HLS, WebRTC) and `dashboard` (the viewer and
what it reads). One machine can run both profiles: all four services ran together on a LattePanda on 27 December 2026.

Compose cannot look at the machine, so `scripts/configure-machine.sh` does: `motion` on a
Raspberry Pi, `streaming` and `dashboard` on anything else, `camera` wherever a RealSense
is on USB. It also writes the group numbers of the devices. To choose by hand instead,
give it `robot`, `station`, `all` or service names, or skip it and name a profile:

```sh
docker compose --profile robot up -d     # on the robot: legs and camera
docker compose --profile station up -d   # on the station: streaming and dashboard
```

Without a profile and without `.env`, nothing starts.

Two machines share one ROS graph through `HEXAPOD_ROS_PEERS`, and raw pictures between
them need wired gigabit Ethernet. Since 29 December 2026 the Pi sends the control topics and
the raw pictures of its camera to the station that way; **the servos were off**. DDS has no authentication: read [running in a container](doc/docker.md#two-machines) and
[SECURITY.md](SECURITY.md) first.

Each service starts with whatever hardware happens to be attached, and inside `motion`
each part is a switch, so an unwired board costs nothing:

```sh
HEXAPOD_WITH_SERVOS=false docker compose --profile robot up -d   # PCA9685 boards not wired
docker compose --profile robot up -d motion                      # no camera on this robot
```

The `streaming` service serves what the camera sees over RTSP, for Frigate, Home
Assistant or a browser:

```text
rtsp://<station>:8554/color       rtsp://<station>:8554/depth
http://<station>:8889/color/      in a browser, no plugin
```

**The dashboard** is served by the station on port 8090:

```text
http://<station>:8090/     on the local network: the address of the station
                           over Tailscale: its Tailscale address
```

It shows the camera and what the robot says about itself, and can arm the robot, stop it and set
its walk. The same viewer
exists as a program for Linux and one for Windows, which need neither ROS nor Docker:
`scripts/export-viewer.sh` writes both to `dist/viewer`, and the address of the station goes
into the field at the top, or after `-- --server=`. A browser is refused under a name
of the station until `HEXAPOD_GATEWAY_HOSTS` in `.env` lists it; its IP address always works. The Windows one has never been
started. The robot in 3D shows the commanded pose, not a measured one. The gyroscope needs the IMU of the camera and the layer
`IR` its infrared picture, both off by default; the layer `Depth` works as it is. The port
has no password, so **any device on the local network or Tailscale can arm the robot**;
`HEXAPOD_GATEWAY_COMMANDS=false` in `.env` takes that away. Read [SECURITY.md](SECURITY.md), and [the dashboard](doc/dashboard.md) for the
rest.

The depth path carries a heatmap rather than measurements: sixteen-bit
millimetres do not fit through H.264, so they are mapped onto a colour ramp for
the stream only — `/d455/depth/image_rect_raw` keeps its millimetres. Nothing is
encoded until somebody watches. Details in [streaming the
camera](doc/camera-streaming.md).

The size and the rate of its pictures are `HEXAPOD_DEPTH_PROFILE` and `HEXAPOD_COLOR_PROFILE` in `.env`, and
the camera and the legs have a share of the processor of their own, as large as that of the other containers together
or of the desktop: see [running in a container](doc/docker.md#who-gets-the-processor-first).

**Plug the D455 into a blue USB 3 port.** On USB 2 it is found but cannot deliver the
depth profile the robot asks for. `lsusb -t` must show it at `5000M`.
`scripts/realsense-viewer.sh` opens Intel's RealSense Viewer out of the image, with
nothing installed on the host. What the camera
delivers, and the plan for recognising people and objects, visual SLAM and Gaussian
splats, are in [the vision notes](doc/vision.md).

Configuration is environment variables in the compose file, turned into ROS
parameters by the launch file, so changing the ZeroMQ endpoint or the
update speed is an edit and a restart rather than a rebuild. Details in
[running in a container](doc/docker.md).

## Test

```sh
colcon test --event-handlers console_direct-
colcon test-result --all --verbose
```

**No test needs the robot.** They cover the joypad value remapping, the motor
model and the angle-to-pulse mapping, the PCA9685 frequency arithmetic taken
from the data sheet and its argument validation, the generated message fields,
and the URDF together with every mesh it refers to. Anything that would open
`/dev/i2c-*` is deliberately out of scope, so the suite runs on a laptop.

Run one package on its own with `--packages-select`, for instance:

```sh
colcon test --packages-select hexapod_servomotor
```

`colcon test` exits quietly when a package has nothing to run, so read the
counts from `colcon test-result` rather than trusting the exit code.

## Install

The workspace installs into `install/` and is used as an overlay:

```sh
source install/setup.bash
```

Add it to your shell profile to get it in every terminal:

```sh
echo "source $(pwd)/install/setup.bash" >> ~/.bashrc
```

### On the robot

The servo node needs access to the I²C bus.
[`scripts/install-raspberrypi.sh`](scripts/install-raspberrypi.sh) does this as
part of the setup: it enables the interface, loads `i2c-dev` at boot and adds
you to the `i2c` and `input` groups. By hand, the same thing is:

```sh
sudo raspi-config          # Interface Options -> I2C -> enable
sudo usermod -aG i2c "$USER"
```

Either way a reboot — or at least a fresh login — is required before the group
takes effect.

Check that both boards answer before running anything:

```sh
sudo apt install i2c-tools
i2cdetect -y 1             # expect 40 and 41
```

If only `40` appears, the second board still has its stock address: solder its
`A0` jumper. See [the wiring notes](doc/pca9685.md#wiring).

## Run

Everything at once — joystick driver, remapper, ZeroMQ bridge and servos:

```sh
ros2 launch hexapod_bridge hexapod.launch.py
```

Each part can be left out with `with_servos:=false`, `with_joypad:=false`,
`with_gait:=false` or `with_bridge:=false`. The parts that are off by default are added
with `with_camera:=true`, `with_streaming:=true`, `with_dashboard:=true`,
`with_preview:=true` and `with_gateway:=true`; with the camera, `with_aligned_depth`, `with_infrared` and `with_imu`
add what their names say, and `depth_preset` chooses [how it computes the depth](doc/vision.md#the-depth-preset). The container starts this same file once for each service, each
with its own switches. The older joypad-only launch still exists:

```sh
ros2 launch hexapod_joypad hexapod_joypad.launch.py
```

Sending poses from a workstation, with the sender that runs inside Maya or
Blender:

```sh
python3 tools/hexapod_pose_sender.py --endpoint tcp://raspberrypi.local:5556
ros2 topic echo /joint_command          # on the robot, to watch them arrive
```

Nothing moves yet: the robot has to be armed, with `start` on the joypad or

```sh
ros2 service call /hexapod_bridge/arm std_srvs/srv/Trigger      # ~/stop stops it
```

Without the hardware, on a development machine:

```sh
ros2 launch hexapod_joypad hexapod_joypad.launch.py with_servos:=false
ros2 topic echo /joypad/thumbstick
```

### Without the robot, on a laptop

The dev container carries its own display, so RViz works with nothing installed
on the host — on Linux, on an Intel or Apple Silicon Mac, or on Windows, where
Docker exposes neither a GPU nor an X socket:

```sh
bash scripts/start-gui.sh                          # already run for you on container start
ros2 launch hexapod_description display.launch.py  # then open http://localhost:6080/vnc.html
```

![The hexapod URDF in RViz](doc/images/sim-rviz.png)

The picture was taken before the Fixed Frame of the RViz configuration was corrected on
27 December 2026, and has to be taken again.

See [running without a robot](doc/simulation.md) for the whole picture — what
each host does differently, what can and cannot be simulated, the native-window
route, and how to keep it smooth on an older machine.

Individual pieces:

```sh
# servos only, with the parameters from config/
ros2 launch hexapod_servomotor hexapod_servomotor.launch.py

# the URDF model in RViz, with joint sliders
ros2 launch hexapod_description display.launch.py

# a different RViz configuration
ros2 launch hexapod_description display.launch.py rviz_config:=/path/to/other.rviz

# a different joystick device, i.e. /dev/input/js1
ros2 launch hexapod_joypad hexapod_joypad.launch.py device_id:=1

# verbose, showing every register write
ros2 run hexapod_servomotor hexapod_servomotor_node --ros-args --log-level debug
```

> **Bench test.** `perform_startup_test:=true` sweeps every joint across its
> whole travel at startup. It is off by default because it knocks an assembled
> robot over. Only enable it with the body supported and the legs free.

The node validates its configuration and the I²C bus before moving anything, and
exits with a message rather than a guess if either is wrong. On exit — including
a crash — both boards switch their outputs off, so the joints are left
unpowered instead of holding their last command.

## Packages

| Package | Role |
|---|---|
| `hexapod_msgs` | `JoypadButton`, `JoypadThumbstick`, `JoypadTrigger`, `JoypadState`, `GaitState`, `GaitSettings`, `DashboardStatus`, `DashboardObstacles`, `ArmTicket`, the service `ArmWithTicket` |
| `hexapod_joypad` | Remaps `sensor_msgs/msg/Joy` into those messages, and reads how the PS3 controller is held |
| `hexapod_gait` | Turns the joypad into steps, with three gaits. It moves no servo by itself |
| `hexapod_model` | The kinematics of the legs: turns the steps of the walk into angles for the servos, and holds the table of motors and joints |
| `hexapod_bridge` | Receives poses over ZeroMQ, and from the walk where that is switched on, and decides whose count and whether the robot may move |
| `hexapod_servomotor` | Drives the servos through two PCA9685 boards |
| `hexapod_description` | URDF model and meshes |
| `hexapod_convert` | Command-line tool: derives mass and inertia of the URDF from its meshes and writes the URDF as USD; reading USD and FBX is planned |
| `hexapod_perception` | The RealSense D455, its RTSP streams, the light pictures and the obstacles for the dashboard, and a watchdog for a camera that stops |
| `hexapod_dashboard` | Publishes what a viewer needs: joints under the names of the URDF and as commanded, a status, the way walked and the feet, lines of text for the camera picture |
| `hexapod_logger` | Writes down what happens on the ROS graph, to files and for the viewer: what the nodes say, arms and stops, buttons, topics that fall silent, poses and steps |
| `hexapod_gateway` | Serves the dashboard on one port: the web viewer over HTTP, the topics and a closed list of commands over a WebSocket |
| `hexapod_voxel` | Command-line tool: turns a map of Gaussian splats into a mesh for collisions and paths. Tried on made-up splats only |
| `hexapod_viewer` | The viewer, a Godot project without ROS: a web page, a Linux and a Windows program. Not a ROS package |

Subscribing to the remapped topics:

```cpp
#include "hexapod_msgs/msg/joypad_trigger.hpp"

// inside a class deriving from rclcpp::Node
subscriber_ = create_subscription<hexapod_msgs::msg::JoypadTrigger>(
    "joypad/trigger", 10,
    std::bind(&Clss::functionCallback, this, std::placeholders::_1));
```

The PS3 button and axis layout is documented in
[the architecture notes](doc/architecture.md#the-joypad-chain). To pair the
controller, follow [this guide](https://pimylifeup.com/raspberry-pi-playstation-controllers/).

## Documentation

| Document | Contents |
|---|---|
| [Setting up a Raspberry Pi](doc/raspberry-pi.md) | The install script, the supported image, I²C, build memory, troubleshooting |
| [Running without a robot](doc/simulation.md) | RViz without a GPU on any host, the browser display, what can and cannot be simulated |
| [Running in a container](doc/docker.md) | The multistage image, the four services and their profiles, two machines, what each container is given |
| [The dashboard](doc/dashboard.md) | The viewer in a browser, on Linux and on Windows, what the robot publishes for it, the previews, the obstacles |
| [The gateway](doc/gateway-protocol.md) | The port the viewer connects to: its protocol, who may command the robot and how, and its settings |
| [A splat from the camera](doc/splat-from-camera.md) | `tools/splat`: a test splat out of the depth and the colour of the D455, not trained |
| [The points of a room](doc/points-from-camera.md) | `tools/splat`: the same recording as coloured points, which the viewer shows around the robot, in the browser too |
| [From a splat to a mesh](doc/voxel.md) | `hexapod_voxelise`: its steps, options and files, what it costs, and its limits |
| [The ZeroMQ bridge](doc/zeromq-bridge.md) | The animation link, the joypad override, the message format, parameters |
| [Maya and Blender transport](doc/maya-blender-bridge.md) | Why ZeroMQ rather than gRPC, and where the bridge belongs |
| [How the robot walks](doc/gait.md) | The gaits, the controls, what the walk guarantees, its settings |
| [The Maya panel](tools/maya/README.md) | The window that links the Maya rig to the joypad and the robot |
| [The PCA9685 servo board](doc/pca9685.md) | PWM generation, registers, timing, wiring, driver validation |
| [Configuring the robot](doc/configuration.md) | Node parameters, the Lua scripts, tuning, reading the logs |
| [Streaming the camera](doc/camera-streaming.md) | The D455 over RTSP for Frigate, Home Assistant and a browser |
| [Camera, detection, SLAM and splats](doc/vision.md) | What the D455 delivers, what a Pi 4 can recognise, and the plan for SLAM and Gaussian splatting |
| [Architecture](doc/architecture.md) | Packages, topics, failure behaviour |
| [Status](STATUS.md) | What works, what is unverified, progress and test counts |
| [To do](TODO.md) | Outstanding work |
| [Changelog](CHANGELOG.md) | Notable changes |
| [Security](SECURITY.md) | Reporting a vulnerability, open ports, physical safety |
| [CLAUDE.md](CLAUDE.md) | Coding standard and working rules for this repository |

## Licence

MIT — see [LICENSE](LICENSE). Copyright © 2021-2026 Francesco Argentieri.

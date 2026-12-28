# The dashboard

The dashboard is three programs exported from one Godot project, `src/hexapod_viewer`: **a web
page, a Linux program and a Windows program**. None has ROS in it. They read the robot
through `hexapod_gateway`, a read-only server on TCP port 8090, described with its protocol in
[the gateway](gateway-protocol.md).

**This is a first slice.** The viewer shows the colour picture, the lines of text of the robot,
the state of the connection, and `NO DATA` for a topic silent for two seconds. The model, the
servo bars, the gyroscope and the layers over the picture are [still to be
built](../TODO.md#dashboard), though most of their data is already published.

```mermaid
flowchart LR
  C["joint_command"] --> D["hexapod_dashboard"]
  S["motion_enabled, servo_ready,<br/>gait/state, joypad/state"] --> D
  I["camera_info of the camera"] --> D
  D -->|"joint_states"| R["robot_state_publisher"]
  R -->|"/tf, /robot_description"| N["not shown yet"]
  D -->|"dashboard/joint_degrees,<br/>dashboard/track, dashboard/footholds"| N
  D -->|"dashboard/hud, dashboard/status"| G["hexapod_gateway"]
  K["/d455/color/image_raw<br/>/d455/depth/image_rect_raw"] --> P["the two previews"]
  P -->|"dashboard/color/compressed"| G
  P -->|"dashboard/depth_preview<br/>dashboard/obstacles"| N
  G -->|"port 8090:<br/>HTTP and WebSocket"| V["the viewer: browser,<br/>Linux, Windows"]
```

## Starting it

The dashboard is the `dashboard` service of `compose.yaml`, in the `station` profile: it
runs on the machine with the power to spare, not where the servos are.

```sh
scripts/configure-machine.sh && docker compose up -d         # the script chooses it off a Pi
docker compose --profile station up -d dashboard             # or by hand, on the station
docker compose --profile robot --profile station up -d       # one machine does everything
```

The service listens on TCP port 8090. `HEXAPOD_GATEWAY_PORT` and `HEXAPOD_GATEWAY_ADDRESS`
change where; `127.0.0.1` keeps it to the machine.
With the robot on another machine, the station also needs `HEXAPOD_ROS_PEERS`, see
[two machines](docker.md#two-machines). That was done on 27 December 2026 with `motion` on
the Pi: the dashboard read `gait/state` of the robot at 50 Hz.

Without the container:

```sh
ros2 launch hexapod_dashboard hexapod_dashboard.launch.py
ros2 launch hexapod_perception camera_preview.launch.py      # the two previews
ros2 launch hexapod_gateway hexapod_gateway.launch.py        # the port the viewer opens
```

## Opening it

**In a browser**, on any machine that reaches the station, `http://<station>:8090/`: the
address of the station on the network, or its Tailscale address. A name, `raspberrypi4` say, is
refused until `HEXAPOD_GATEWAY_HOSTS` in `.env` lists it, see
[which pages](gateway-protocol.md#which-pages-may-read-it). The page finds the
gateway by itself, because the gateway served it. It needs WebGL 2, and downloads about 10 MB
the first time. An image built on arm64 has no web viewer: the gateway then answers with a
line that says so, and the two programs still work with it.

**As a program**, for a computer that has neither ROS nor Docker. On an x86-64 machine with
Docker and this repository:

```sh
scripts/export-viewer.sh         # writes dist/viewer
```

| File | For |
|---|---|
| `dist/viewer/hexapod-viewer.x86_64` | Linux, x86-64 |
| `dist/viewer/hexapod-viewer.exe` | Windows, x86-64; **exported and never started**: no Windows machine here. It is not signed, so expect SmartScreen to ask |

Each is one file; copy it where it is needed. At the first start it looks for a gateway on its
own machine. Type the address of the station at the bottom right, `192.168.1.63` or
`station:8090`, and press Enter: it is remembered. Or give it on the command line:

```sh
./hexapod-viewer.x86_64 -- --server=192.168.1.63
```

Leave the display driver alone: with `--display-driver wayland` Godot 4.8 did not end
when the window closed in 3 runs of 17 here. With X11 it ended in all of 11. The cause was not
found.

`--capture=<file.png> --seconds=30` beside it prints the rates every five seconds, saves what
the window shows, and closes it.

## What the node publishes

| Topic | Type | Holds |
|---|---|---|
| `joint_states` | `sensor_msgs/msg/JointState` | the pose asked of the servos, under the joint names of the URDF, in its radians and with `joint_signs` applied |
| `dashboard/joint_degrees` | `sensor_msgs/msg/JointState` | the same eighteen joints **as they were commanded**: degrees, 90 at rest, before `joint_signs`, not clamped |
| `dashboard/hud` | `std_msgs/msg/String` | [the lines of text](#the-lines-of-text) for the colour picture |
| `dashboard/status` | `hexapod_msgs/msg/DashboardStatus` | how long ago the node heard each topic, two rates, and the size of the picture |
| `/tf`, `gait_odom` to `gait_base` | | where the walk says the base is, from where it began |
| `dashboard/track` | `nav_msgs/msg/Path` | the way walked, in `gait_odom` |
| `dashboard/footholds` | `visualization_msgs/msg/MarkerArray` | a ball at each foot with the name of its leg, in `gait_base`: green on the ground, amber in the air |

`joint_states` and `dashboard/joint_degrees` go out 20 times a second, the others 10:
`joint_rate_hz` and `hud_rate_hz` in `config/dashboard.yaml`.

### The status

| Field | Says |
|---|---|
| `joint_command_age_s`, `motion_enabled_age_s`, `servo_ready_age_s`, `gait_state_age_s`, `joypad_state_age_s`, `camera_age_s` | seconds since the node last heard that topic; **-1 for one never heard** |
| `joint_command_rate_hz`, `camera_rate_hz` | messages a second, counted over `rate_window_ms`; 0 when silent |
| `camera_width`, `camera_height` | the size of the picture in pixels; 0 while the camera is silent |

- **The ages say how stale the view of the dashboard is. They are not the latency of the
  network, and nothing here measures one.** They are counted on the machine of the
  dashboard node, by a clock that does not jump.
- **`joint_command_rate_hz` is what the servos are being sent, not what they do**: they
  report nothing.
- With the default window of one second, one message more or less is 1 Hz.

### The walk: a frame, a track and the feet

All three come from `gait/state`, so they are **counted from the steps: the way walked as
the gait intends it**. They are not a plan, and not a measurement: a robot that slips is
somewhere else, and **no foot reports contact** — a foot is drawn as standing when the
height the walk asks of it is at or below `foot_ground_tolerance_m`.

`gait_odom` and `gait_base` are joined to **no frame of the URDF, on purpose**: how the
axes of the gait sit on the model is not settled, see `TODO.md`. They are a small tree of
their own.

| Parameter | Default | Meaning |
|---|---|---|
| `track_step_m` | 0.01 | a pose is kept once the base is further than this from the one kept last |
| `track_turn_rad` | 0.05 | or has turned more than this |
| `track_length` | 500 | poses kept, 2 to 10 000; the oldest goes first |
| `track_jump_m` | 0.1 | a pose further than this from the one before is the walk started again, or lost messages: the track starts again too |
| `foot_ground_tolerance_m` | 0.002 | height up to which a foot is drawn as standing |
| `silence_ms` | 1000 | past it the walk is not published at all, and its feet are deleted from the viewer |

## The previews

The camera publishes what the sensor gives it: 27.6 MB/s of colour and 24.4 MB/s of
depth. A viewer on a slow link cannot take either. `camera_preview.launch.py` of
`hexapod_perception`, which the `dashboard` service starts with `with_preview:=true`,
turns them into two topics it can:

| From | To | How |
|---|---|---|
| `/d455/color/image_raw` | `/dashboard/color/compressed` | `republish` of `image_transport`: JPEG, every picture |
| `/d455/depth/image_rect_raw` | `/dashboard/depth_preview` | `hexapod_depth_preview_node`: one pixel in two each way, 5 Hz |

- **The depth preview is still depth.** It stays `16UC1` in millimetres, 424×240, so
  a viewer can colour it and read a distance off it as from the full picture. Pixels are
  copied, never averaged: the mean of a wall and of a pixel the camera could not resolve,
  which is 0, would be a distance nothing is at.
- **It is about 1 MB/s** against 24.4, worked out from its size and rate.
- **Both read the camera only while somebody reads them**, so a dashboard nobody looks at
  pulls no picture off the robot. The depth node checks for a viewer twice a second.
- `depth_rate_hz` and `depth_decimation` are arguments of the launch file, 5.0 and 2.
- **The compressed depth topic of the camera node is no substitute.** Its plugin writes
  JPEG, which cannot hold sixteen bits. That is read from the source, not observed.

The size of the JPEG depends on the scene and on `color_jpeg_quality`, an argument of
`camera_preview.launch.py`, 80 by default. The plugin's own default is 95, and a dark scene full of
noise then took 144 kB a picture, 33 Mbit/s. The same picture, 640×480, measured on 28 December
2026:

| Quality | A picture | At 29 a second |
|---|---|---|
| 95 | 143 kB | 33 Mbit/s |
| 90 | 101 kB | 23 Mbit/s |
| 85 | 72 kB | 17 Mbit/s |
| **80** | 61 kB | 14 Mbit/s |
| 60 | 36 kB | 8 Mbit/s |

## Obstacles

`hexapod_depth_preview_node` also publishes `dashboard/obstacles`, a
`hexapod_msgs/msg/DashboardObstacles` in the pixels of the depth preview. The picture is
cut into a grid of 8 by 6 cells, and a cell is **an obstacle with a distance** when at
least a tenth of its pixels hold a distance below `obstacle_distance_m`, 0.60 m.

| Field | Holds |
|---|---|
| `stamp` | the time stamp of the depth preview the cells were found in |
| `image_width`, `image_height` | the size of that preview in pixels |
| `x`, `y`, `width`, `height` | one entry a cell, in pixels from the top left corner |
| `distance_m` | one entry a cell, in metres |

Entry *i* of the five arrays is one cell. With nothing near they are empty and the message
is still published: that is what clears a viewer. How a cell is drawn is up to the viewer.

The distance given is that of the pixel which completes the tenth, the near pixels
taken nearest first: the shortest limit at which the cell would still be an obstacle. The
nearest pixel alone was not taken, because a stereo camera gives speckles of a few
millimetres in front of nothing.

| Parameter of the node | Default | Meaning |
|---|---|---|
| `obstacle_distance_m` | 0.60 | a pixel nearer than this is near; also an argument of `camera_preview.launch.py` |
| `obstacle_fraction` | 0.10 | the share of the pixels of a cell that must be near |
| `obstacle_columns`, `obstacle_rows` | 8, 6 | the grid |
| `obstacle_topic` | `dashboard/obstacles` | |

The node reads the camera while somebody reads the preview **or** the obstacles, and not
otherwise.

What it is not:

- **It lies over the depth picture only.** It is not registered to the colour picture,
  whose lens sits elsewhere on the camera and sees another field; that needs aligned
  depth, which is off by default.
- **A pixel with no depth counts as nothing there**, however near the thing stands.
- **It is not a map.** Nothing is remembered from one picture to the next, and nothing is
  placed in the room.
- **Nothing in the robot acts on it.** It is for a person to look at.

Checked on 27 December 2026 against the camera, with the limit raised to 3.0 m: 22 cells,
and a separate recount of the same picture with numpy agreed on all 22 distances. They
arrived at 4.5 Hz, and the node was still lazy. With the default of 0.60 m a real scene
gave three cells, at 0.53 m, 0.52 m and 0.52 m. **No ruler was held to them.** All of that
was before the message changed its type; the grid behind it is the same.

## What a viewer costs

On 27 December 2026 a viewer was opened, through a WebSocket bridge, on the raw aligned depth — 640×480,
sixteen bits, about 18 MB/s — through the VPN. The picture crawled, and the Tailscale
daemon of the LattePanda took a full core: it runs WireGuard in userspace, on a processor
a thermal limit was holding at 400 MHz. The previews exist because of that.

Two rules follow:

- **Connect by the LAN address when the viewer is on the same network**, not by the
  Tailscale name, so the pictures do not pass through the VPN.
- **Show the depth preview, not the full depth**, unless every pixel is needed. The full
  picture is 24 MB/s from the robot to the station and again from the station to the viewer.

### The previews, measured

On the LattePanda on 27 December 2026, everything on one machine, with a client over
localhost for 20 s, **through the WebSocket bridge that has since been removed**. What a
viewer that reads the topics itself costs is not measured. The processor was held at 400 MHz, so the
figures are pessimistic.

| Topic | Arrives | Size | A picture | Delay, median | Worst |
|---|---|---|---|---|---|
| `/dashboard/color/compressed` | 30.0 a second | 2.94 MB/s | 98 kB | 21 ms | 53 ms |
| `/dashboard/depth_preview` | 4.7 a second | 0.96 MB/s | 204 kB | 11 ms | 15 ms |
| both | | 3.9 MB/s | | | |
| `/d455/depth/image_rect_raw`, for comparison | 16.5 of 30 a second | 13.4 MB/s | | 37 ms | |

- **Even on localhost that bridge delivered barely half of the full depth**, which is the
  reason for the preview.
- **4.7 Hz, not 5.0**, is the rate gate at work: it lets through the first picture that
  comes a fifth of a second or more after the last one it let through. Of a 30 Hz stream
  that is the sixth picture when it is on time and the seventh when the sixth came a
  moment early, so the rate lies between 4.3 and 5.
- **Both previews are lazy, as designed**: with no viewer the raw topic had no subscriber
  and `republish` used 0.0 % of a core.

In percent of one core, while watched and with nobody watching:

| Process | Watched | Nobody watching |
|---|---|---|
| `republish`, the JPEG | 15.4 % | 0.0 % |
| `realsense2_camera_node` | 10.5 % | 4.4 % |
| the bridge, since removed | 4.1 % | 1.7 % |
| depth preview | 2.7 % | 0.1 % |

Later that day, on the rebuilt image, a client on the same bridge counted every topic of the
dashboard for 12 s. All four services ran on the LattePanda, the servos and the joypad
off, the robot standing. `dashboard/hud` and `dashboard/obstacles` had another type then:

| Topic | Arrives | Size |
|---|---|---|
| `/dashboard/status` | 10.1 a second | |
| `/dashboard/joint_degrees` | 19.9 a second | |
| `/dashboard/track` | 9.9 a second | |
| `/dashboard/footholds` | 9.9 a second | 3.0 kB a message |
| `/dashboard/obstacles` | 4.7 a second | |
| `/dashboard/depth_preview` | 4.7 a second | 0.95 MB/s |
| `/dashboard/hud` | 9.9 a second | |
| `/dashboard/color/compressed` | 29.7 a second | 3.89 MB/s |

### The viewer, measured

On the LattePanda on 28 December 2026: camera, previews, gateway **and the viewer itself on
that one machine**, load average 10 to 15, the servos off and the robot standing.

| Viewer | Drawn | Pictures a second |
|---|---|---|
| Linux program, 1280×720 window on its desktop, 40 s | 31 to 44 frames a second | 11 to 23 shown |
| Web viewer, Chromium 161 without a screen, on the GPU | 24 frames a second | 19, read once |
| No viewer, a client that only counts | | 28.4, half of them younger than 26 ms |

Without a GPU Chromium drew 2.5 frames a second: the web viewer needs one.

**With a viewer open, most of the missing pictures never reach the gateway.** An ordinary ROS
subscriber on the topic got 13.7 pictures a second with a window open, and 28.1 with it closed.
The likely reason is that drawing and making the JPEG share one busy processor, which was not
proven. A viewer on another machine, which is what it is for, is **not measured**, neither over
the LAN nor through Tailscale.

## The lines of text

`dashboard/hud` is a `std_msgs/msg/String`, ten times a second: lines of text for the
viewer to write over the colour picture, separated by a line break, from the top down.

| Line | Says |
|---|---|
| 1 | `ARMED`, `STOPPED` or `BRIDGE SILENT` |
| 2 | `SERVOS READY`, `SERVOS NOT READY` or `SERVOS ABSENT` |
| 3 | the size and rate of the camera, as in `640x480 · 30 Hz`, or `CAMERA SILENT`, or `CAMERA UNREADABLE` |
| 4 | the gait, and the one asked for when it differs, as in `RIPPLE > wave`; or `GAIT SILENT`, and then the next three are missing |
| 5 | the speed, as in `SPEED x0.50` |
| 6 | `WALKING` or `STANDING` |
| 7 | how far the robot walked, as in `AHEAD +1.25 m  LEFT -0.50 m` |
| last | `NO JOYPAD` or `JOYPAD UNREADABLE`; no line while the joypad is read |

**A topic that said nothing for a second is said to be silent**, never shown at its last
value. The number of lines changes with what is heard, so a viewer must not take a line
by its number. The lines go out with or without a camera; they used to wait for its first
`camera_info`, because they were drawn in the pixels of its picture. A `camera_info` that
gives a size of zero is logged as an error and otherwise ignored.

The message holds no colour, no position and no drawing. The reticle, the heading and the
two sticks that used to come with it are for the viewer to draw, from `gait/state` and
`joypad/state`.

## What it does not tell

- **`joint_states` is the pose that was asked for, not one that was measured.** The servos
  report nothing. With the robot stopped the model keeps the last pose it was sent, and at
  rest before any.
- **The direction of each joint in the model is not measured.** `joint_signs` in
  `config/dashboard.yaml` holds +1 for all eighteen; a joint that bends the wrong way on
  screen needs -1 there. A, B and C are taken as the front, middle and back legs, as
  `tools/maya/README.md` records.
- **The heading and the way walked are what the walk intends**, from `gait/state`. Nothing
  measures where the robot is.
- **The body does not move in the model, and `root_jnt` is not a frame.** `Hexapod.urdf`
  hangs the body and six foot links from its root by `floating` joints.
  `robot_state_publisher` publishes **no transform** for a floating joint — it logs
  `Floating joint is not supported; skipping segment from root_jnt to ...` — so `root_jnt`
  and the six foot frames are not in TF, and the root of the tree a viewer sees is
  `body_jnt`. This document used to say the floating joints were treated as fixed, which
  was wrong. The feet that are drawn are visuals of the tibia links, and do move with the
  legs.

## A viewer cannot move the robot

`hexapod_gateway` has no publisher, no service and no client, and discards what a viewer
sends: a test asks the ROS graph and fails when that changes. A viewer without ROS therefore
has no way to `joint_command`, `motion_enabled` or `~/arm`. **Keep it that way**: a panel that
wants to command something is a decision about safety, not a new message.

It says nothing about who may look, nor about a program that joins the ROS graph itself: see
[SECURITY.md](../SECURITY.md).

## Always the latest stable Godot

`docker/Dockerfile` pins the engine and its export templates by version and checksum, and is
the only place that names them. Nothing is installed on the machine.

```sh
scripts/check-godot-release.sh   # is there a newer stable release?
scripts/check-viewer.sh          # does the viewer work with the pinned one?
```

The first exits with 0 when the pin is the latest stable release, with 1 when a newer one is out and says what
to change, and with 3 when it could not ask. The second is what a new version has to pass: in
a container without a network it opens the project in the engine, runs the tests of the
scripts, and lets the real window, without a display, look for a gateway that is not there yet,
connect to the real one when it is, show a recorded picture and text, notice their silence, and stay
connected through it.

The dev container has no Godot: the project is opened, tested and exported by
`docker/Dockerfile` alone. To edit it, open `src/hexapod_viewer` in a Godot editor of the
same version.

## Versions

| Part | Version | Why |
|---|---|---|
| Godot, with its export templates | 4.8, the official release | MIT; the latest stable version, see above |
| uWebSockets | 20.79.0 | Apache-2.0; [why this one](gateway-protocol.md#why-uwebsockets) |
| IBM Plex Sans, IBM Plex Mono | 1.3.6, 2.5.0 | OFL 1.1; the two fonts of the viewer, licence beside them |
| `compressed_image_transport` | 4.0.7, from the ROS apt repository | BSD; JPEG instead of 27 MB/s of raw picture |
| `image_transport` | from the ROS apt repository; version not read | BSD; its `republish` makes the colour preview |

The last two are ROS packages, so both images take them from apt: `vcpkg.json` holds the C++
libraries, uWebSockets among them, and has no port for a ROS node.

The web viewer is exported **without threads**. With them a browser wants the page isolated
by the `Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy` headers, and gives that
only over HTTPS or on `localhost`; the documentation of Godot 4.8 asks for the headers "only
when exporting with Use Threads".

## Checked and not checked

Checked in the tests, without a robot: every line of text and its order, the obstacles and
their layout in the message, the status, the track and the feet in numbers.

Seen on 27 December 2026 with the viewer of the time, the robot standing: the model at rest,
the eighteen joints at 90°, the six feet, the ages and rates of the status, three obstacles
over the depth preview.

Not checked:

- **`dashboard/obstacles` in its new message, on the running robot**, whose image is older. The
  node was run in a container of its own with a made up depth picture. `dashboard/hud` as text
  came from the new node beside the running services, and the viewer showed it.
- **A robot that walks**: the line of the track and a foot in amber were never seen.
- The distances of the obstacles against a ruler.
- The Windows program, on Windows. The web viewer in anything but Chromium, and on a tablet.
- A viewer open for hours, or one on another machine, over the LAN or through Tailscale.

Nothing joins `camera_link` to `body_jnt` in TF: the URDF has no camera mount. A viewer that
shows the model has to leave out the frames of the camera, see
[TODO.md](../TODO.md#dashboard).

# The dashboard

The robot is watched in [Foxglove](https://foxglove.dev), which is adopted and not written
here: the research behind that choice is in `docs/research/07-dashboard-rust.md`.
`hexapod_dashboard` adds the three things Foxglove needs and the robot did not publish, and
starts a bridge a viewer can read and cannot write to.

```mermaid
flowchart LR
  C["joint_command"] --> D["hexapod_dashboard"]
  S["motion_enabled, servo_ready,<br/>gait/state, joypad/state"] --> D
  I["camera_info of the camera"] --> D
  D -->|"joint_states"| R["robot_state_publisher"]
  R -->|"/tf, /robot_description"| B["foxglove_bridge"]
  D -->|"dashboard/hud"| B
  K["/d455/color/image_raw<br/>/d455/depth/image_rect_raw"] --> P["the two previews"]
  P -->|"dashboard/color/compressed<br/>dashboard/depth_preview"| B
  B -->|"ws://<station>:8765, read-only"| F["Foxglove"]
```

## Starting it

The dashboard is the `dashboard` service of `compose.yaml`, in the `station` profile: it
runs on the machine the viewer connects to, not where the servos are.

```sh
scripts/configure-machine.sh && docker compose up -d         # the script chooses it off a Pi
docker compose --profile station up -d dashboard             # or by hand, on the station
docker compose --profile robot --profile station up -d       # one machine does everything
```

In Foxglove choose **Open connection**, **Foxglove WebSocket**, and give
`ws://<station>:8765`; then **Layouts**, **Import from file…**, and pick
`tools/foxglove/hexy.json`.

**On the same network, give the LAN address of the station, not its Tailscale name.** The
reason is under [what a viewer costs](#what-a-viewer-costs).

| Variable | Meaning | Default |
|---|---|---|
| `HEXAPOD_DASHBOARD_PORT` | port the Foxglove bridge listens on | `8765` |

The service uses the network of its host, so that is a port of the station itself; there
is no mapping to another number. `HEXAPOD_WITH_DASHBOARD` is gone: starting the service is
the switch. With the robot on another machine, the station also needs
`HEXAPOD_ROS_PEERS`, see [two machines](docker.md#two-machines), which was not tested.

Without the container:

```sh
ros2 launch hexapod_dashboard hexapod_dashboard.launch.py
ros2 launch hexapod_perception camera_preview.launch.py      # the two previews
```

## What the layout shows

`tools/foxglove/hexy.json` follows the mockup the owner approved, section `cruscotto` of
`docs/research/decisioni/index.html`. The camera is on the left, the model on the right
with the state under it, and the joints along the bottom. Each of the three is a set of
tabs.

**Camera**, on the left:

| Tab | Topic | Shows |
|---|---|---|
| RGB | `/dashboard/color/compressed`, with `/dashboard/hud` over it | the colour picture as JPEG, and the overlay below |
| Depth | `/dashboard/depth_preview` | distance in the turbo colours, 300 to 4000 mm; a quarter of the pixels, 5 Hz |
| Depth (full, heavy) | `/d455/depth/image_rect_raw` | every pixel at 30 Hz: about 24 MB/s **while the tab is open** |
| Infrared (off by default) | `/d455/infra1/image_rect_raw/compressed` | the left infrared picture; empty unless the camera runs with `HEXAPOD_WITH_INFRARED=true`, and then 3.40 MB/s |

The first two come from [the previews](#the-previews) on the station. The infrared one is
the only picture compressed by the camera node, on the robot.

**Model**, on the right: `/robot_description` and `/tf`, the URDF moved by `joint_states`.
The view follows `body_jnt`.

**State**, under the model:

| Tab | Topic | Shows |
|---|---|---|
| Now | `/motion_enabled`, `/servo_ready`, `/gait/state` | three indicators: `ARMED` in red or `STOPPED` in green, `SERVOS READY` or not, the gait; a bar for the speed of the walk, 0 to 2 |
| Now | `/write_interval` | the update interval a sender asked for, in milliseconds |
| History | the same three, and `/gait/state.walking` | each state along a time line |
| Walk | `/gait/state`, `/joypad/state` | speed, heading, left stick, height of each foot, as plots |
| Messages | `/joypad/state`, `/gait/state` | every field as it arrives |

**Joints**, along the bottom:

| Tab | Shows |
|---|---|
| Angles asked for (0-180 deg) | eighteen bars, one for each joint, from 0° to 180° |
| By index | the same eighteen angles in one plot, against their index |
| Over time (rad, 0 at rest) | coxa, femur and tibia asked for, in radians, as three plots |

The bars stand in six columns — `L_front`, `L_mid`, `L_back`, `R_front`, `R_mid`,
`R_back` — with coxa, femur and tibia from top to bottom. That is the order of
`joint_states`: index 0 to 8 are the left legs, 9 to 17 the right.

Things to know when reading it:

- **The bars are `/joint_states.position[i]` turned back into the angle of the wire**, in
  degrees, plus 90. They equal what was sent to the servo only while the entry of that
  joint in `joint_signs` is +1; with -1 the bar is mirrored about 90°.
- **An indicator keeps its last value when its topic goes silent.** It turns grey with
  `NO DATA` only before the first message. The overlay on the picture is the place that
  says `BRIDGE SILENT`.
- **`/write_interval` is published only when a sender asks for an interval.** Until then
  that panel is empty.
- The camera tabs are empty unless the `camera` service runs.

## The previews

The camera publishes what the sensor gives it: 27.6 MB/s of colour and 24.4 MB/s of
depth. A viewer on a WebSocket cannot take either. `camera_preview.launch.py` of
`hexapod_perception`, which the `dashboard` service starts with `with_preview:=true`,
turns them into two topics it can:

| From | To | How |
|---|---|---|
| `/d455/color/image_raw` | `/dashboard/color/compressed` | `republish` of `image_transport`: JPEG, every picture |
| `/d455/depth/image_rect_raw` | `/dashboard/depth_preview` | `hexapod_depth_preview_node`: one pixel in two each way, 5 Hz |

- **The depth preview is still depth.** It stays `16UC1` in millimetres, 424×240, so
  Foxglove colours it and reads a distance off it as it does the full picture. Pixels are
  copied, never averaged: the mean of a wall and of a pixel the camera could not resolve,
  which is 0, would be a distance nothing is at.
- **It is about 1 MB/s** against 24.4, worked out from its size and rate.
- **Both read the camera only while somebody reads them**, so a dashboard nobody looks at
  pulls no picture off the robot. The depth node checks for a viewer twice a second.
- `depth_rate_hz` and `depth_decimation` are arguments of the launch file, 5.0 and 2.
- **The compressed depth topic of the camera node is no substitute.** Its plugin writes
  JPEG, which cannot hold sixteen bits. That is read from the source, not observed.

The JPEG stream measured 2.94 MB/s, see [below](#measured).

## What a viewer costs

On 27 December 2026 a Foxglove viewer was opened on the raw aligned depth — 640×480,
sixteen bits, about 18 MB/s — through the VPN. The picture crawled, and the Tailscale
daemon of the LattePanda took a full core: it runs WireGuard in userspace, on a processor
a thermal limit was holding at 400 MHz. The previews exist because of that.

Two rules follow:

- **Connect by the LAN address when the viewer is on the same network**, not by the
  Tailscale name, so the pictures do not pass through the VPN.
- **Leave the "Depth (full, heavy)" tab closed** unless every pixel is needed. It
  subscribes to the camera itself, and 24 MB/s then cross from the robot to the station and
  from the station to the viewer.

### Measured

On the LattePanda on 27 December 2026, everything on one machine, with a client on the
Foxglove WebSocket over localhost for 20 s. The processor was held at 400 MHz, so the
figures are pessimistic.

| Topic | Arrives | Size | A picture | Delay, median | Worst |
|---|---|---|---|---|---|
| `/dashboard/color/compressed` | 30.0 a second | 2.94 MB/s | 98 kB | 21 ms | 53 ms |
| `/dashboard/depth_preview` | 4.7 a second | 0.96 MB/s | 204 kB | 11 ms | 15 ms |
| both | | 3.9 MB/s | | | |
| `/d455/depth/image_rect_raw`, for comparison | 16.5 of 30 a second | 13.4 MB/s | | 37 ms | |

- **Even on localhost the bridge delivers barely half of the full depth.** That is the
  heavy tab, and the reason for the preview.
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
| `foxglove_bridge` | 4.1 % | 1.7 % |
| depth preview | 2.7 % | 0.1 % |

Not measured: a viewer on another machine, over the LAN or through Tailscale, and the
layout in Foxglove itself.

## The overlay

`dashboard/hud` is a `foxglove_msgs/msg/ImageAnnotations`, drawn in pixels for the size the
`camera_info` of the picture gives, ten times a second.

| Where | Says |
|---|---|
| middle | a reticle |
| top, middle | the heading on a tape, as a compass counts it: 0 where the walk began, growing to the right |
| top left | `ARMED` in red or `STOPPED` in green, then whether the servo node is ready |
| top right | the gait, the one asked for when it differs, the speed, walking or standing |
| bottom | the two sticks, and how far the robot walked ahead and to the left |

**A topic that said nothing for a second is drawn as silent**, never as its last value:
`BRIDGE SILENT`, `SERVOS ABSENT`, `GAIT SILENT`, `NO JOYPAD`. With no `camera_info` nothing
is published, because there is no picture to draw over.

Leave **Sync annotations** off in the RGB panel: the overlay is stamped when it is
drawn, not with the time of a frame.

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
  `body_jnt`. The layout follows `body_jnt` for that reason. This document used to say the
  floating joints were treated as fixed, which was wrong. The feet that are drawn are
  visuals of the tibia links, and do move with the legs.

## Why the bridge is read-only

`foxglove_bridge` by default lets a viewer publish on any topic, call any service and set
any parameter. Here that would include `joint_command` and the arming of the motion gate,
so a browser tab would be a second way to move the robot. The launch file starts it with
the `connectionGraph` and `assets` capabilities only, and with white lists that match
nothing for client topics, services and parameters. A viewer that tries to publish is
answered `Server does not support clientPublish capability`.

The port is not protected by a password: whoever reaches port 8765 of the station sees the
camera. Keep it on the home network or the VPN.

## Browser and tablet

The Foxglove web application is served over HTTPS, and a browser does not let such a page
open a plain `ws://` connection to another machine. In Chrome the connection works after
**Site settings**, **Insecure content**, **Allow** for the Foxglove site; a tablet browser
has no such switch. The desktop application has no such limit. A bridge with a certificate
(`wss://`), or Lichtblick served by the station itself over HTTP, would remove it: neither is
set up, see `TODO.md`.

## Versions

| Part | Version | Why |
|---|---|---|
| `foxglove_bridge`, `foxglove_msgs` | 3.7.1: `dpkg -l` in the image shows `ros-jazzy-foxglove-bridge` and `ros-jazzy-foxglove-msgs` at that version. This table said 3.6.3 before | MIT; the bridge the application is made for |
| `compressed_image_transport` | 4.0.7, from the ROS apt repository | BSD; JPEG instead of 27 MB/s of raw picture |
| `image_transport` | from the ROS apt repository; version not read | BSD; its `republish` makes the colour preview |
| Foxglove application | not pinned, the user's own | proprietary, free plan, needs an account |

They are ROS packages, so both images take them from apt: `vcpkg.json` holds the C++
libraries, and has no port for a ROS node.

## Checked and not checked

Checked on 26 December 2026 in the dev container, with a script standing in for the robot
and a WebSocket client standing in for Foxglove: the bridge advertises `joint_states`,
`dashboard/hud`, `/tf`, `/tf_static`, `/robot_description` and `gait/state`, messages
arrive on each, and publishing from the client is refused.

The same client read the bridge of the robot itself that evening, in the image built from
this package: every topic above but `dashboard/hud`, which waits for a camera.

Not checked then: the overlay was never seen over a picture, and the compressed picture
was never received, because the camera was not attached that day.

The layout was rebuilt on 27 December 2026, with the previews and the tabs above.
**It has not been opened in Foxglove**, which needs an account. It was written from the Foxglove documentation,
the layout types of `foxglove-sdk` 0.84.0 and the source of Lichtblick. What may not hold:

- **`foxglovePanelTitle`** names every panel, and is not confirmed for the current
  application. If it is ignored the eighteen bars carry no name: read them by their place,
  as [above](#what-the-layout-shows).
- **`.degrees().add(90)`** in a message path needs a current Foxglove.
- The tabs, the indicators and the bars were never seen drawn.
- The two previews were read by a WebSocket client, which measured them, and never seen in
  a viewer. Their tests are in `hexapod_perception`.

The fixed frame was wrong until that day: `followTf` named `root_jnt`, which is not in TF.
It is `body_jnt` now, and a test in `hexapod_description` holds the RViz configuration to
a frame that is published; the Foxglove layout has no such test.

In the mockup and **not in the layout**, because nothing publishes the data: the battery
voltage, the latency of the network, the planned path, obstacles, the footholds drawn in
the picture, and the label with the size and rate of the picture. What each needs is in
[TODO.md](../TODO.md#dashboard).

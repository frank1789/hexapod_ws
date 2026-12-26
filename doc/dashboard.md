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
  B -->|"ws://<pi>:8765, read-only"| F["Foxglove"]
```

## Starting it

```sh
HEXAPOD_WITH_DASHBOARD=true docker compose up -d
```

It is off by default. In Foxglove choose **Open connection**, **Foxglove WebSocket**, and
give `ws://<pi>:8765`; then **Layouts**, **Import from file…**, and pick
`tools/foxglove/hexy.json`.

| Variable | Meaning | Default |
|---|---|---|
| `HEXAPOD_WITH_DASHBOARD` | start the model, the overlay and the bridge | `false` |
| `HEXAPOD_DASHBOARD_PORT` | port published on the Pi | `8765` |

Without the container: `ros2 launch hexapod_dashboard hexapod_dashboard.launch.py`.

## What the layout shows

| Panel | Topic | Shows |
|---|---|---|
| Camera | `/d455/color/image_raw/compressed`, with `/dashboard/hud` over it | the picture, and the overlay below |
| Depth | `/d455/aligned_depth_to_color/image_raw` | distance in colour, from 0.3 m to 4 m |
| Model | `/robot_description`, `/tf` | the URDF, moved by `joint_states` |
| Joints | `/joint_states` | the angle asked of each of the eighteen joints |
| Walk | `/gait/state`, `/joypad/state` | speed, heading, left stick, height of each foot |
| Messages | `/joypad/state`, `/gait/state` | every field as it arrives |

The camera panels are empty unless the container also runs with `HEXAPOD_WITH_CAMERA=true`.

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

Leave **Sync annotations** off in the Camera panel: the overlay is stamped when it is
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
- **The body does not move in the model.** `Hexapod.urdf` hangs the body and the six feet
  from its root by floating joints; `robot_state_publisher` treats those as fixed.

## Why the bridge is read-only

`foxglove_bridge` by default lets a viewer publish on any topic, call any service and set
any parameter. Here that would include `joint_command` and the arming of the motion gate,
so a browser tab would be a second way to move the robot. The launch file starts it with
the `connectionGraph` and `assets` capabilities only, and with white lists that match
nothing for client topics, services and parameters. A viewer that tries to publish is
answered `Server does not support clientPublish capability`.

The port is not protected by a password: whoever reaches port 8765 sees the camera. Keep
it on the home network or the VPN.

## Browser and tablet

The Foxglove web application is served over HTTPS, and a browser does not let such a page
open a plain `ws://` connection to another machine. In Chrome the connection works after
**Site settings**, **Insecure content**, **Allow** for the Foxglove site; a tablet browser
has no such switch. The desktop application has no such limit. A bridge with a certificate
(`wss://`), or Lichtblick served by the robot itself over HTTP, would remove it: neither is
set up, see `TODO.md`.

## Versions

| Part | Version | Why |
|---|---|---|
| `foxglove_bridge`, `foxglove_msgs` | apt package 3.6.3 for Jazzy; the node reports 3.7.1 | MIT; the bridge the application is made for |
| `compressed_image_transport` | 4.0.7, from the ROS apt repository | BSD; JPEG instead of 27 MB/s of raw picture |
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

Not checked: the layout was never opened in Foxglove, which needs an account, so its panel
settings are written from the documentation; the overlay was never seen over a picture;
the compressed picture was never received, because the camera was not attached that day.

# The dashboard

The robot is watched in [Foxglove](https://foxglove.dev), which is adopted and not written
here: the research behind that choice is in `docs/research/07-dashboard-rust.md`.
`hexapod_dashboard` adds what Foxglove needs and the robot did not publish, and starts a
bridge a viewer can read and cannot write to.

```mermaid
flowchart LR
  C["joint_command"] --> D["hexapod_dashboard"]
  S["motion_enabled, servo_ready,<br/>gait/state, joypad/state"] --> D
  I["camera_info of the camera"] --> D
  D -->|"joint_states"| R["robot_state_publisher"]
  R -->|"/tf, /robot_description"| B["foxglove_bridge"]
  D -->|"dashboard/hud, dashboard/status,<br/>dashboard/joint_degrees,<br/>dashboard/track, dashboard/footholds"| B
  K["/d455/color/image_raw<br/>/d455/depth/image_rect_raw"] --> P["the two previews"]
  P -->|"dashboard/color/compressed<br/>dashboard/depth_preview<br/>dashboard/obstacles"| B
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
`HEXAPOD_ROS_PEERS`, see [two machines](docker.md#two-machines). That was done on
27 December 2026 with `motion` on the Pi: the dashboard read `gait/state` of the robot at
50 Hz, and the Path tab is fed by it.

Without the container:

```sh
ros2 launch hexapod_dashboard hexapod_dashboard.launch.py
ros2 launch hexapod_perception camera_preview.launch.py      # the two previews
```

## What the node publishes

| Topic | Type | Holds |
|---|---|---|
| `joint_states` | `sensor_msgs/msg/JointState` | the pose asked of the servos, under the joint names of the URDF, in its radians and with `joint_signs` applied |
| `dashboard/joint_degrees` | `sensor_msgs/msg/JointState` | the same eighteen joints **as they were commanded**: degrees, 90 at rest, before `joint_signs`, not clamped |
| `dashboard/hud` | `foxglove_msgs/msg/ImageAnnotations` | [the overlay](#the-overlay) for the colour picture |
| `dashboard/status` | `hexapod_msgs/msg/DashboardStatus` | how long ago the node heard each topic, two rates, and the size of the picture |
| `/tf`, `gait_odom` to `gait_base` | | where the walk says the base is, from where it began |
| `dashboard/track` | `nav_msgs/msg/Path` | the way walked, in `gait_odom` |
| `dashboard/footholds` | `visualization_msgs/msg/MarkerArray` | a ball at each foot with the name of its leg, in `gait_base`: green on the ground, amber in the air |

`joint_states` and `dashboard/joint_degrees` go out 20 times a second, the others 10:
`joint_rate_hz` and `hud_rate_hz` in `config/dashboard.yaml`.

### The status

`dashboard/status` is what the tiles of the layout read.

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
their own, shown in a panel of their own.

| Parameter | Default | Meaning |
|---|---|---|
| `track_step_m` | 0.01 | a pose is kept once the base is further than this from the one kept last |
| `track_turn_rad` | 0.05 | or has turned more than this |
| `track_length` | 500 | poses kept, 2 to 10 000; the oldest goes first |
| `track_jump_m` | 0.1 | a pose further than this from the one before is the walk started again, or lost messages: the track starts again too |
| `foot_ground_tolerance_m` | 0.002 | height up to which a foot is drawn as standing |
| `silence_ms` | 1000 | past it the walk is not published at all, and its feet are deleted from the viewer |

## What the layout shows

`tools/foxglove/hexy.json` follows the mockup the owner approved, section `cruscotto` of
`docs/research/decisioni/index.html`. The camera is on the left, the model on the right
with the state under it, and the joints along the bottom. Each of the three is a set of
tabs.

**Camera**, on the left:

| Tab | Topic | Shows |
|---|---|---|
| RGB | `/dashboard/color/compressed`, with `/dashboard/hud` over it | the colour picture as JPEG, and the overlay below |
| Depth | `/dashboard/depth_preview`, with `/dashboard/obstacles` over it | distance in the turbo colours, 300 to 4000 mm; a quarter of the pixels, 5 Hz; [near things boxed](#obstacles) |
| Depth (full, heavy) | `/d455/depth/image_rect_raw` | every pixel at 30 Hz: about 24 MB/s **while the tab is open** |
| Infrared (off by default) | `/d455/infra1/image_rect_raw/compressed` | the left infrared picture; empty unless the camera runs with `HEXAPOD_WITH_INFRARED=true`, and then 3.40 MB/s |

The first two come from [the previews](#the-previews) on the station. The infrared one is
the only picture compressed by the camera node, on the robot.

**Model**, on the right: `/robot_description` and `/tf`, the URDF moved by `joint_states`.
The view follows `body_jnt`. The axes of the frames are drawn small and without labels,
and the frames of the camera and of the gait are hidden: see
[the viewer check](#checked-and-not-checked) for why.

**State**, under the model:

| Tab | Topic | Shows |
|---|---|---|
| Now | `/motion_enabled`, `/servo_ready`, `/gait/state` | three indicators: `ARMED` in red or `STOPPED` in green, `SERVOS READY` or not, the gait; a bar for the speed of the walk, 0 to 2 |
| Now | `/dashboard/status` | "Robot heard", from the age of `gait/state`: `LIVE` up to half a second, `STALE` past it, `NEVER HEARD`; "Poses sent to the servos (Hz)", a bar to 60; "Camera (Hz)", a bar to 40 |
| Now | `/write_interval` | the update interval a sender asked for, in milliseconds |
| History | the same three states, and `/gait/state.walking` | each state along a time line, on 62 % of the height of the tab |
| History | `/dashboard/status` | the six ages as a plot, in seconds; -1 is never |
| Path | `/dashboard/track`, `/dashboard/footholds` | a 3D panel fixed on `gait_odom`: the way walked and the six feet, on a grid of 1 m in squares of 10 cm; the frames of the body, the legs and the camera are hidden |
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
`dashboard/joint_degrees` and of `joint_states`: index 0 to 8 are the left legs, 9 to 17
the right.

Things to know when reading it:

- **The bars and the plot by index read `/dashboard/joint_degrees.position[i]`**: the angle
  that was commanded, in degrees, whatever `joint_signs` holds. The viewer does no
  arithmetic any more; the layout used to work the angle out of `joint_states` with
  `.degrees().add(90)`, which only Foxglove understands and which was right only for a
  sign of +1. The plots over time still read `joint_states`, in radians.
- **A pose outside 0 to 180° is shown as it was sent**: the node clamps nothing, the bar
  stops at its end.
- **An indicator of a state keeps its last value when its topic goes silent.** It turns
  grey with `NO DATA` only before the first message. "Robot heard" is the tile that turns
  `STALE`, and the overlay on the picture says `BRIDGE SILENT`.
- **"Robot heard" is staleness, not milliseconds of latency.** It stands where the mockup
  has the network.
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

## Obstacles

`hexapod_depth_preview_node` also publishes `dashboard/obstacles`, a
`foxglove_msgs/msg/ImageAnnotations` in the pixels of the depth preview. The picture is
cut into a grid of 8 by 6 cells, and a cell gets **a box and a distance** when at least a
tenth of its pixels hold a distance below `obstacle_distance_m`, 0.60 m.

The distance written is that of the pixel which completes the tenth, the near pixels
taken nearest first: the shortest limit at which the cell would still be boxed. The
nearest pixel alone was not taken, because a stereo camera gives speckles of a few
millimetres in front of nothing.

| Parameter of the node | Default | Meaning |
|---|---|---|
| `obstacle_distance_m` | 0.60 | a pixel nearer than this is near; also an argument of `camera_preview.launch.py` |
| `obstacle_fraction` | 0.10 | the share of the pixels of a cell that must be near |
| `obstacle_columns`, `obstacle_rows` | 8, 6 | the grid |
| `obstacle_topic` | `dashboard/obstacles` | |

The node reads the camera while somebody reads the preview **or** the overlay, and not
otherwise.

What it is not:

- **It lies over the depth picture only.** It is not registered to the colour picture,
  whose lens sits elsewhere on the camera and sees another field; that needs aligned
  depth, which is off by default.
- **A pixel with no depth counts as nothing there**, however near the thing stands.
- **It is not a map.** Nothing is remembered from one picture to the next, and nothing is
  placed in the room.
- **Nothing in the robot acts on it.** It is a drawing for a person.

Checked on 27 December 2026 against the camera, with the limit raised to 3.0 m: 22 boxes,
and a separate recount of the same picture with numpy agreed on all 22 labels. The overlay
arrived at 4.5 Hz, and the node was still lazy.

The default of 0.60 m was seen later that day on a real scene, in Lichtblick: three magenta
boxes over the depth preview, labelled 0.53 m, 0.52 m and 0.52 m. **No ruler was held to
them.**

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

Later that day, on the rebuilt image, a client on the bridge counted every topic of the
dashboard for 12 s. All four services ran on the LattePanda, the servos and the joypad
off, the robot standing:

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

Not measured: a viewer on another machine, over the LAN or through Tailscale, and the
layout in Foxglove itself.

## The overlay

`dashboard/hud` is a `foxglove_msgs/msg/ImageAnnotations`, drawn in pixels for the size the
`camera_info` of the picture gives, ten times a second.

| Where | Says |
|---|---|
| middle | a reticle |
| top, middle | the heading on a tape, as a compass counts it: 0 where the walk began, growing to the right |
| top left | `ARMED` in red or `STOPPED` in green, then whether the servo node is ready, then the size and rate of the camera, as in `640x480 · 30 Hz` |
| top right | the gait, the one asked for when it differs, the speed, walking or standing |
| bottom | the two sticks, and how far the robot walked ahead and to the left |

**A topic that said nothing for a second is drawn as silent**, never as its last value:
`BRIDGE SILENT`, `SERVOS ABSENT`, `GAIT SILENT`, `NO JOYPAD`, `CAMERA SILENT`. When the
camera goes silent the overlay stays, drawn for the size of the last picture, to say so.
Before any `camera_info` nothing is published, because no size is known to draw for. A
`camera_info` that gives a size of zero is logged as an error and otherwise ignored; it
used to end the node.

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

The layout was rebuilt on 27 December 2026, with the previews and the tabs above, from
the Foxglove documentation, the layout types of `foxglove-sdk` 0.84.0 and the source of
Lichtblick.

### Opened in Lichtblick, not in Foxglove

That day the layout was opened in a real viewer for the first time: **Lichtblick**, the
open-source fork that reads the same layout format, from the image
`ghcr.io/lichtblick-suite/lichtblick:latest`, driven without a screen by Playwright,
against the live bridge. **This was the layout before the status tiles, the Path tab, the
obstacles and `dashboard/joint_degrees` were added.**

| Seen in Lichtblick | Result |
|---|---|
| the colour picture with the overlay over it | drawn |
| the depth preview and the full depth, in turbo | drawn |
| indicators, the speed bar, the states over time, the raw messages | drawn |
| the model | there, but **buried under 31 axis triads the size of the robot** and a frame label |
| the eighteen bars | **failed**: `.degrees().add(90)` is syntax of Foxglove alone |

- The buried model is what the owner had seen as "only axes". The `scene.transforms` block
  of the model panel — small axes, no labels — corrects it, and that correction was seen in
  Lichtblick.
- The bars no longer need the arithmetic: they read `dashboard/joint_degrees`.
- Lichtblick shows a title only under `lichtblickPanelTitle`, and needs
  `timeWindowMode: sliding` for a plot that follows. **The layout stays written for
  Foxglove and carries neither key**, so in Lichtblick the panels have no titles.
- Nothing joins `camera_link` to `body_jnt` in TF: the URDF has no camera mount. The model
  panel hides the frames of the camera for that reason, see `TODO.md`.

**The second look**, the same day, was at the layout with all of that in it, on the
rebuilt image: the four services on the LattePanda, `motion` with the servos and the
joypad off, the robot standing. The copy given to Lichtblick differed from the file by
`lichtblickPanelTitle` beside each title and `timeWindowMode: sliding` on the time plots,
and by nothing else.

| Seen in Lichtblick | Result |
|---|---|
| the model | clear, no axes over it |
| the eighteen joints | each reads 90 of 180, from `/dashboard/joint_degrees`; **an arc with a needle, not a bar** |
| the plot by index | eighteen points at 90 |
| the obstacles over the depth preview | three magenta boxes, 0.53 m, 0.52 m and 0.52 m |
| "Robot heard" | `LIVE` |
| the rate of the poses | 0, nothing was sent |
| the rate of the camera | **pinned at the end of its scale**, which was 30 |
| the overlay on RGB | the line `640x480 · 29 Hz` |
| the Path tab | the grid, six green feet and their names, **small**; no track, a standing robot has one pose |

What was changed in the layout after it:

- **The camera gauge runs to 40**, so that 30 Hz is not its end.
- **The Path tab looks from 0.6 m** at a grid of 1 m in ten divisions, and hides the frames
  of the body, the legs and the camera, so that the feet fill the view.
- **`isSynced` is false on the states over time.** With it true, every time plot froze
  after a visit to the History tab. That is what Lichtblick did; Foxglove is not known.
- History gives the states 62 % of its height and the ages the rest.

The view of the Path tab and the plots that no longer freeze were seen in Lichtblick in a
variant of the layout. **The file as it stands now was not opened again.**

One alert stays open. With `/dashboard/footholds` Lichtblick said `Definition of schema
'visualization_msgs/Marker' has changed during the server's runtime`. The markers still
drew. The cause is not found, and whether Foxglove says the same is not known.

Still not verified:

- **Anything in the Foxglove application itself**, which needs an account.
  `foxglovePanelTitle` is not confirmed there; if it is ignored, read the eighteen bars by
  their place, as [above](#what-the-layout-shows). Whether it draws the bar that
  `"style": "bar"` asks for is not known either.
- **A robot that walks, in the Path tab**: the line of the track and a foot in amber were
  never seen in a viewer.
- The distances on the obstacle boxes against a ruler.

The fixed frame was wrong until that day: `followTf` named `root_jnt`, which is not in TF.
It is `body_jnt` now, and a test in `hexapod_description` holds the RViz configuration to
a frame that is published; the Foxglove layout has no such test.

### Against the mockup

| In the mockup | In the layout |
|---|---|
| state: armed, servos, gait | yes |
| the link, "rete" | yes, as staleness: the age of `gait/state`, not milliseconds of latency |
| the rate of the servos | yes: the poses sent, not what the servos do |
| the size and rate of the camera | yes, on the overlay and as a bar |
| the path | yes, the way walked; **not a planned path: nothing plans one** |
| the footholds | yes, in the Path tab, as the gait counts them; not drawn in the camera picture |
| obstacles | yes, over the depth preview only |
| the eighteen joints | yes |
| the battery | **no: the robot has no sensor for it** |

What the two missing ones need is in [TODO.md](../TODO.md#dashboard).

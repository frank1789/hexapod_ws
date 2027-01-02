# The dashboard

The dashboard is three programs exported from one Godot project, `src/hexapod_viewer`: **a web
page, a Linux program and a Windows program**. None has ROS in it. They read the robot
through `hexapod_gateway`, a server on TCP port 8090, described with its protocol in
[the gateway](gateway-protocol.md), and can [command it](#commanding-the-robot) the same way.

It shows the strip of commands, [the robot in 3D](#the-robot-in-3d) as it was asked to stand, the camera with its
layers, the walk from above, the gyroscope, a bar for each servo and the telemetry: [what the window
shows](#what-the-window-shows), in one of [four layouts](#layouts).

```mermaid
flowchart LR
  C["joint_command:<br/>poses of Maya or of the walk"] --> D["hexapod_dashboard"]
  S["motion_enabled, pose_source, servo_ready,<br/>gait/state, joypad/state"] --> D
  I["camera_info of the camera"] --> D
  D -->|"joint_states"| R["robot_state_publisher"]
  R -->|"/tf, /robot_description"| N["not shown yet"]
  D -->|"dashboard/footholds"| N
  D -->|"dashboard/hud, dashboard/status,<br/>dashboard/joint_degrees, dashboard/track"| G["hexapod_gateway"]
  S -->|"motion_enabled, gait/state"| G
  K["/d455/color/image_raw<br/>/d455/depth/image_rect_raw<br/>/d455/infra1/image_rect_raw"] --> P["the previews"]
  P -->|"dashboard/color/compressed<br/>dashboard/depth/compressed<br/>dashboard/infrared/compressed<br/>dashboard/obstacles"| G
  P -->|"dashboard/depth_preview"| N
  G <-->|"port 8090:<br/>HTTP and WebSocket"| V["the viewer: browser,<br/>Linux, Windows"]
  L["hexapod_logger, which listens<br/>to the whole graph"] -->|"dashboard/log"| G
  G -->|"arm, stop"| B["hexapod_bridge"]
  G -->|"gait/settings"| W["hexapod_gait"]
  W -->|"gait/defaults"| G
  G -->|"write_interval"| M["hexapod_servomotor"]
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
change where; `127.0.0.1` keeps it to the machine. `HEXAPOD_GATEWAY_COMMANDS=false` makes it
read-only.
With the robot on another machine, the station also needs `HEXAPOD_ROS_PEERS`, see
[two machines](docker.md#two-machines). Since 29 December 2026 `motion`
and `camera` run on the Pi: the dashboard reads `gait/state` of the robot at 50 Hz and shows 30
colour pictures a second of its camera; what arrives of the others is [measured](docker.md#raw-pictures-measured).

Without the container:

```sh
ros2 launch hexapod_dashboard hexapod_dashboard.launch.py
ros2 launch hexapod_perception camera_preview.launch.py      # the previews
ros2 launch hexapod_gateway hexapod_gateway.launch.py        # the port the viewer opens
```

## Opening it

**In a browser**, on any machine that reaches the station, `http://<station>:8090/`: the
address of the station on the network, or its Tailscale address. A name, `raspberrypi4` say, is
refused until `HEXAPOD_GATEWAY_HOSTS` in `.env` lists it, see
[which pages](gateway-protocol.md#which-pages-may-read-it). The page finds the
gateway by itself, because the gateway served it. It needs WebGL 2, and downloads about 12 MB
the first time. An image built on arm64 has no web viewer: the gateway then answers with a
line that says so, and the two programs still work with it. The robot in 3D was seen drawing in
Firefox 154 on Linux, with WebGL 2 in software; Chrome and Edge on Windows, and a touch
screen, were not tried. **A tab left open keeps the page it has**: reload it after a new image.

**As a program**, for a computer that has neither ROS nor Docker. On an x86-64 machine with
Docker and this repository:

```sh
scripts/export-viewer.sh         # writes dist/viewer
```

| File | For |
|---|---|
| `dist/viewer/hexapod-viewer.x86_64` | Linux, x86-64 |
| `dist/viewer/hexapod-viewer.exe` | Windows, x86-64; **exported and never started**: no Windows machine here. It is not signed, so expect SmartScreen to ask |
| `dist/viewer/hexapod-viewer-splat.sh`, `.bat` | the same programs [with a splat](#a-splat-around-the-robot), from a file they are given. Keep them beside the program |

Each program is one file; copy it where it is needed. At the first start it looks for a gateway on its
own machine. Type the address of the station at the top of the window, `192.168.1.63` or
`station:8090`, and press Enter: it is remembered. Or give it on the command line:

```sh
./hexapod-viewer.x86_64 -- --server=192.168.1.63
```

Leave the display driver alone: with `--display-driver wayland` Godot 4.8 did not end
when the window closed in 3 runs of 17 here. With X11 it ended in all of 11. The cause was not
found.

**The programs draw with OpenGL, as the web page does with WebGL 2** (Godot's Compatibility renderer). Only for [a splat](#a-splat-around-the-robot) is
a program started another way, with Vulkan.

`--capture=<file.png> --seconds=30` beside it prints the rates every five seconds, saves what
the window shows, and closes it.

## What the window shows

**Nothing in it is made up.** A reading without a source says `n/a`, and one whose topic fell
silent goes back to `n/a` or `NO DATA`: after five seconds, unless the table says otherwise.

| Part | Shows | From |
|---|---|---|
| Top bar | the time of the gateway in UTC, the connection, the camera, the infrared picture and the IMU. `IR off` while its layer is not on. `servo: no feedback` always says so | every frame |
| Commands | whether the robot is armed, gone after one second, and the gait, the speed and the step it says it walks with; beside them [the controls](#commanding-the-robot) and what became of the last command | `motion`, `gait`, the answers |
| Video | the colour picture, its size, the pictures shown a second, and **its age** | `colour` |
| `Telemetry` over it | [the lines of text](#the-lines-of-text) | `hud` |
| `Depth` over it | [the depth in false colour](#the-layers-of-the-camera), through which the picture shows; off at first | `depth` |
| `IR` instead of it | the infrared picture; off at first | `infrared` |
| `Gyroscope` over it | the horizon | `accel` |
| `Obstacles` over it | a box and a distance for each cell; gone after one second | `obstacles` |
| Robot 3D | [the model in the pose that was asked of the servos](#the-robot-in-3d), not in a measured one, going over the ground as the steps are counted | `joints`, `status`, `gait`, `track`, `motion`, `pose_source` |
| Walk from above, beside it | the way walked (`Path`) and the feet (`Footholds`), blue in the air and white on the ground, ahead is up | `track`, `gait` |
| Gyroscope | roll, pitch, the speed of turning around z, and ten seconds of all three axes | `accel`, `gyro` |
| Servo activation | [how far each servo is asked to go](#servo-activation) | `joints`, `status` |
| `?`, at the top left | [the guide of the joypad](#the-guide-of-the-joypad): what each control does, whether the robot hears its joypad, and what is pressed just now | `joypad`, `pose_source`, `status` |
| `Log`, beside it | [the last lines of the log](#the-log): what the nodes said, arms and stops with their reason, buttons, topics that fell silent | `log` |
| Telemetry | `armed` or `stopped`, gone after one second; the poses sent to the servos a second; the pictures of the camera a second | `motion`, `status` |

- **A picture older than one second is dimmed and says `NOT LIVE` with its age**, because an old
  picture looks like a robot that stands still. The age compares the time stamp of the camera with
  the clock of the gateway, so the clock of the viewer does not matter. How long the fastest frame
  took to arrive cannot be told from here and is missing in it.
- **That needs the clocks of the camera and of the gateway to agree**, which on one machine they
  do. With the camera's more than 0.2 s ahead the age is `n/a`, and only the silence counts. With
  the camera's behind, its pictures look older than they are, and more than a second behind
  **a live picture says `NOT LIVE`**: nothing here can tell the two apart, and this is the safe
  mistake. When the clock of the gateway is set forward, the viewer follows with
  the next message. Set back, it follows once a topic it already heard comes with an earlier time
  than before: a step shorter than the pause between two messages of every topic goes unnoticed, up
  to 2 s when only the sign of life arrives.
- **A layer whose data do not come is disabled**, and says `not available` under the pointer.
  `Depth` and `IR` are, too, with a gateway from before them.
- **The boxes of the obstacles lie where the things are in the colour picture**, because the station
  [lays the depth over it](#the-previews) before it looks for them. With `HEXAPOD_DEPTH_ALIGNMENT=false` they are
  only roughly in place, up to about 58 pixels of a 640×480 picture to the side and 26 up or down by the two fields
  of view. The line below the picture says which of the two holds.
- **The path and the feet are not drawn over the picture**: they are counted from the steps, and
  nothing joins them to the camera.
- **Roll and pitch come from the direction of gravity**, so they are right only while the
  camera is not pushed: a sample more than a fifth off 9.81 m/s² gives none. After some starts the
  accelerometer of the D455 [reads double](vision.md#the-imu), and then there is none until the camera is restarted. Roll is positive with
  the right side down, pitch with the front up. **They are those of the camera, not of the body**: how
  it is mounted is recorded nowhere. The rates are in its axes, x to the right, y down, z ahead, so
  `gyro z` is how fast it rolls, and no yaw. The window says so, and that **the signs are
  unconfirmed**: nobody has tilted the camera with its IMU on.
- **The horizon is approximate.** Its height follows from the pitch and the field of view of the
  colour lens, 64.3° from top to bottom: 2 atan(480 / 2 / 381.8), from the height and the `fy` of
  `/d455/color/camera_info`, read from this D455 at 640×480 on 28 December 2026. It is a constant in
  `picture_overlay.gd`: another size of picture may need another. The distortion of the lens is left out.
- Battery, network and the load of the computer on the robot are `n/a`: nothing measures them.

The window needs 1100×700 at least, and shows everything without scrolling from about 1440×900, except with
`Depth` on in the layout `Robot 3D`, whose small video then needs a little more; below 1100 wide, on a phone, the
panels stand under each other and the page scrolls.

### Layouts

The list `layout` at the top moves the panels. The commands with `STOP` stay above everything and the servos
at the bottom in each of them.

| Layout | Main area | Right column |
|---|---|---|
| `Robot 3D`, at first | the robot, large, with the walk from above | video small, gyroscope, telemetry |
| `Side by side` | the robot with the walk, and the video as large | gyroscope, telemetry |
| `Video` | the video | robot and walk small, gyroscope, telemetry |
| `Piloting` | the video over the whole width | none: what is measured of the telemetry stands beside the servos, and robot, walk and gyroscope are not shown |

- The small video has all its layers and the scale of the depth. Its note is one line long; the whole is under
  the pointer.
- In `Piloting`, `Path` and `Footholds` cannot be pressed, because the walk they are drawn in is not there. The
  horizon still is.
- In a narrow window the panels follow each other in the order of the table, the servos last.
- **Each viewer remembers its layout**: a program in `viewer.cfg` in its own data directory, where the
  address is too, a page in the storage of the browser, for that address of the station. What cannot be read there is
  `Robot 3D`.

### The robot in 3D

**The model shows the commanded angles, not measured ones**: the servos report nothing. Each joint
turns by its angle in `dashboard/joint_degrees`, forward kinematics and nothing else, and the panel says so.

**It gets what the servos get, `joint_command`, whether servos are there or not.** So it moves only while the robot is armed
and somebody sends poses: Maya, or with `HEXAPOD_WALK_FROM_GAIT=true` [the walk of the joypad](gait.md#without-maya).
With the servos off that is a simulation of the robot.

| It says | When | The model |
|---|---|---|
| nothing | `joint_command` was heard in the last five seconds | in the commanded pose |
| `NOT LIVE` | there was a pose, and it is older than that, or the connection fell silent. Also when `joints` is missing for 0.3 s, or `gait` of a robot that has a walk, and then for 1 s at least, see [below](#the-robot-in-3d) | in the last pose, in full light |
| `NO DATA` | no pose was ever commanded, or nobody said how old it is | at rest, in full light |
| `no model: ...` | the file of the model cannot be moved as the robot is, and why | none |

- **A pose that is not live is told by the words alone.** Until 29 December 2026 the model was also dimmed, to 30 %. A pose is live only while something
  commands the servos, so it was nearly always dim, and new lights changed little: the owner found it dark on an iPhone and on a workstation.
  [How that was found](#why-the-robot-was-dark). An old picture of the camera is still dimmed.
- **The robot goes over the ground, and that is counted from the steps, neither a plan nor a measurement**, as in the walk from
  above; the panel says so below the model. `base_x`, `base_y` and `base_yaw` of `gait` move it, and
  [the moves of the body](gait.md#the-body) lift, turn and tilt it over its feet, about the same point and in the same order as
  `hexapod_model` does. A foot that slips on the real floor does not slip here.
- **With poses of Maya the body is placed so that the standing feet stay: worked out by the viewer from the angles, not measured.** The line below
  the model says so. Nobody tells what Maya does with the body, but the eighteen angles say where the six feet are, seen from the body,
  and `gait` says where the feet stand. `body_fit.gd` lays the one on the other, turned and moved in every direction.
  - **The line says by how many feet**, as in `5 of its 6 feet stay`. Less than five is less sure.
  - A foot that is lifted is left out, and moves while the body and the others stay. **A body that did not move is the first answer**, as long as three feet that
    could carry the robot are where they were. A foot that stands is within 2 mm of its place, and one that comes back counts again within 1 mm.
  - When the body moves too, the same feet go on standing. Other feet, fewer than five, are taken only when the body goes less than 1 cm for it and no foot is
    under the ground. Five feet need neither: in the rig the sixth can be under the ground.
  - **When nobody can tell the body is level**, and the line says that the feet can slide: there a foot can hang in the air or go through the ground.
    That is so with fewer than three feet in their places, with all three of a side lifted, with four lifted, with feet that are already up when the
    window opens unless five stand, and without `gait`.
  - **What it can still get wrong**, by tests with made-up feet: all three feet of a side lifted slowly look like a body that rolls, by up to 2 cm, before it is given up.
    So do two of one side that lift while the body moves, by up to 3 cm; with other feet that is up to 8 mm. Four lifted by different heights tip it by up to 5 degrees in passing.
    A body that leaned goes level at once when it is given up.
  - **Steps made by hand in Maya do not move the robot over the ground.** The places are those of the walk. With the feet put 3 cm ahead one after the other, the body stays for
    three, is level at the fourth, and from the fifth on stands 3 cm further back over the same places.
  - While the walk steps, all six feet have to fit one moment of the last 0.6 s of it, as they do when the rig follows the steps. **Legs that do not move at all
    keep the robot where it is**, body and place, and the line says that the walk goes on without them; once the walk stands, the robot is put there.
    Legs that move otherwise give no body: it is level, and goes along with the count.
  - It is used for the walk too while the robot is armed and for 5 s none of its moments fitted the angles. The line then says the same.
  - It was held against 66 poses the robot heard on 31 December 2026 while the body was moved in the rig:
    no foot is drawn more than 0.4 mm from its place, where it was up to 93 mm before.
- **A robot that is stopped stays where it is** although the walk may go on without it. The line then says `where the robot stopped;
  the walk goes on without it`, and `Footholds` marks the feet of the walk. Once the walk stands still, or the robot is armed again, it is put there at once.
  Its body is looked for in the walk once for each pose, as soon as the bridge has said whose pose it is, and stays with that pose.
- **What is drawn is 0.15 s behind.** The angles and the walk come as two topics, up to a tenth of a second apart. A foot of one
  moment over the base of another slides by a centimetre, so `robot_motion.gd` finds the moment of the walk each pose
  belongs to, by its feet, and draws evenly from one to the next. In a recorded walk with moves of the body no standing foot slides more than
  3 mm; the test allows 4.
- **In a gap of the messages the robot stands still, and then it is further on at once**, legs, body and place together. The last moment that `joints` and
  `gait` agree on stays until there is another. Nothing is made up in between. It goes
  evenly only between moments at most 0.3 s apart, and only where the feet that stand stay on their places.
  When messages have been missing for 0.3 s, the line says `place: NO DATA` and the model `NOT LIVE`, in the same picture. **That is the owner's decision of
  31 December 2026: a link that loses messages has to be seen over the robot**, earlier than over a camera picture, which has 1 s. The 0.3 s count from when the next
  message was due, so from 0.37 s after the last one. Once there, `NOT LIVE` stays for 1 s at least, also when the messages are back: shorter, nobody could
  read it. The line and the robot do not wait for that. The camera eases after the robot, and goes along at once only when it is more than 25 cm further on. What stays a limit:
  - For up to 1 s `NOT LIVE` can stand over a robot that is live again. A robot that was stopped in a gap is shown with its last legs and the line about the stop at once, below the words.
  - A link that loses 0.3 s every few seconds shows the words every few seconds. A cut of 0.25 s that meets a link which was late already can show them too.
  - A walk that alone falls silent, with the angles still coming, is given up after 5 s, and then only the line says so.
  - The angles are on the place of another moment, and the feet can be centimetres off, for about 0.1 s after a window opens, and when angles of the walk
    fitted nowhere for 5 s. A walk that is silent for 5 s is given up, and the legs move without it.
  - A robot that was stopped in a gap is shown as soon as the messages are back, with its last legs on the last place known before the gap: it can have gone further.
    When `gait` alone stays silent, its last legs are shown after 5 s.
  - A foot in the air can be drawn up to 2 cm from the place that `gait` gives it, where angles were missing for 0.2 s or more: the legs turn evenly from one message to
    the next, so the foot goes in a curve, and that place in a straight line. The feet that stand are not affected.
- **The camera follows the robot** and keeps the turn and the distance you gave it. `follow` switches that off and on; `reset view` finds
  the robot again. When the count starts again, at a restart of `hexapod_gait`, the robot is at the new place at once; the camera too, unless the restart took
  longer than 0.3 s and the new place is nearer than 0.25 m: then it eases there.
- The ground has a line every 0.10 m and a brighter one every 0.50 m, which stay where they are while the robot passes. `Path` and
  `Footholds` are drawn on it too. Without `gait` the robot stays where it is, and the line says `place: NO DATA`.
- **The directions of the joints are those of the URDF, and are as unconfirmed as they are there**: `joint_signs`
  in `config/joints.yaml` of `hexapod_model` has not been measured. A walk is commanded with the same signs, but the model
  leaves them out, so it does show a `-1.0` that `axis_of()` does not have. The angles arrive from before those signs, so a joint
  that turns out to need `-1.0` there needs the same in `axis_of()` of `robot_model.gd`.
- Drag to turn it, the wheel or two fingers to zoom, `reset view` to go back. It opens from behind, so that ahead
  is up, as in the walk from above. Over the model neither the wheel nor a finger scrolls the page.
- It is drawn when the robot or the view moves, not with every picture of the camera, and not while it is scrolled out of sight.

#### The model and its pictures

`src/hexapod_viewer/model/Hexy.fbx` is the export from Maya of 29 December 2026, 11.4 MB, in metres, with y up and the
front at +x. Godot reads it when the viewer is built, and `model/reduce_on_import.gd` then takes out what
moves no surface by more than 1 mm by the measure of the engine: 299 774 triangles become 132 206. Only the result
is in the viewer.

At rest it stands as the URDF does with every joint at 0, which is 90° at the servos. `test_robot_model.gd` compares
the femur, the tibia and the foot of every leg with the real URDF in six poses, to 1 mm.

**The file has no known fault**: every bone has the name of the leg it moves, and every mesh hangs on one bone. The table
`FAULTS` in `robot_model.gd`, which put the export of 28 December right, is empty.

One material, `Hexy_mat`, is on all 25 meshes, with four pictures of 4096×4096 in `model/Textures/`. They are kept as they were delivered,
and their size in the viewer is a setting in the `.import` file beside each of them:

| Picture `Hexy_UV_principledshader_...` | In the viewer | Compressed |
|---|---|---|
| `BaseColor.png` | 2048×2048, lossy | 310 kB |
| `Metallic.png` | 2048×2048, lossless, which is smaller here | 229 kB |
| `Roughness.png` | 2048×2048, lossy | 245 kB |
| `Normal.png` | 2048×2048, lossy, green turned round | 255 kB |

**How the figures of this section were measured**, on 29 December 2026 with Godot 4.8. *Compressed* is after `gzip -9`: for a picture the file
that Godot makes of it on import, for the page `index.pck.gz` and `index.wasm.gz` together, as the image serves them. The pixels
were counted in the view of the model alone, 1440×900 with all joints at 90°, against the same view with the pictures at 4096×4096 and
lossless; these comparisons, the sawtooth among them, were measured under the painted sky, before the studio. The memory is what the engine reports for all textures, less what it was with the export of 28 December. Pixels and memory are from
the program on the LattePanda, with its Intel UHD graphics.

- **Godot connects all four by itself, but with a strength of 0 for the normal map**, as the file has it, so that map
  would do nothing. `reduce_on_import.gd` sets it to 1. It also checks each picture: **without one of them the import
  ends with an error, and so does the build of the image**.
- **The normal map is made for DirectX**, green down: inferred from the height map and confirmed by the owner on 29 December 2026. Compared with
  the height map, red leans the way it should and green the opposite way, equally in every quarter of the picture. Godot wants green up, so the
  import turns it (`process/normal_map_invert_y`).
- **They are shown at 2048, by the owner's decision of 29 December 2026.** In the window as it opens, 0.13 % of the pixels of the robot differ
  from the originals by more than 20 levels of 255. Nearer, only the grain of the plastic is lost. The pictures take 43 MB of the memory of the graphics card.
- **1024 would make the page 0.64 MB smaller** and take 11 MB of that memory, and would show close up: on the lower brackets of the coxae the
  hard edges of the shading become a jagged sawtooth, with a lossless normal map of that size as well. In the window as it opens it would be 0.25 % of the pixels.
- The pictures are not in a format of the graphics card (S3TC, ETC2), because no single one is read by desktops and phones alike.
- The page downloads as 14.7 MB, compressed; with the export of 28 December, without pictures, it was 12.4. Of the 2.3 MB more, 1.0 is what each
  corner needs to carry a picture, 1.0 the pictures, and 0.3 [the studio](#the-light-of-a-studio).
- **There is a height map, `Hexy_UV_principledshader_Height.png`, and it is left out on purpose.** The FBX does not use it, it holds only two
  neighbouring greys, and parallax would cost the browser time in every frame for nothing one could see.

#### The light of a studio

Metal shows what it reflects, and there is nothing around the robot. So `robot_view.gd` lights it with a photograph of a studio, an HDRI: a
panorama in which the lamps keep their true brightness, far above white. **It is a trial the owner asked for, to be judged by eye.** The studio
lights and is reflected; it is not shown, and the background stays dark. One weak lamp (`LIGHT_ENERGY`) stays, for the edges.

The picture is [Studio Kontrast 04](https://polyhaven.com/a/studio_kontrast_04) from Poly Haven, CC0; its origin is written down in
`src/hexapod_viewer/studio/README.md`. Of the four tried on the robot it is the greyest and has the largest soft boxes. In `studio_small_09` whole
legs were black, `studio_small_08` was blue, and `monochrome_studio_02` brown. Two numbers set the look: `STUDIO_ENERGY`, how
bright it is, and `STUDIO_DEGREES`, how far it is turned; at 120° the upper plate reflects a soft box in the view the panel opens with.

- **It is stored as 512×256**, which is 0.28 MB of the page; the file in the repository is 1024×512, and would be 0.97. Close up, with
  reflections of 256 pixels a side, the two differ by 0.7 levels of 255 on average, and fewer than one pixel in 10 000 by more than 20.
- **The reflections are 128 pixels a side**, as before. With 256, 3.6 % of the pixels change by more than 20 levels, and it looks no better.
- **Less is blown to white than under the painted sky it replaces**: seen from above 0.3 % of the robot instead of 1.4 %, and in the view the
  panel opens with 0.02 % instead of 0.05 %.
- It takes 0.7 MB of the memory of the graphics card.
- **It may cost about a millisecond a frame on the LattePanda.** Two rounds took 23.1 and 22.2 ms a frame with the studio, and 20.4 and 21.9 with the
  painted sky. The two sides do not overlap, and two rounds are too few to tell the cost from the noise: earlier timings, with the
  pictures at 1024, spread from 21 to 29 ms. As before, a frame is drawn only when a joint or the view moves.
- **The web page shows the same reflections as the programs.** Both use the Compatibility renderer: in the panel no pixel of the robot differed by
  more than 12 levels. Neither has reflections of one part of the robot in another, nor shadows. A program started for a splat uses
  another renderer, see [the light with a splat](#the-light-with-a-splat).

A round is the time by the clock for 200 frames, divided by 200: the view of the model alone, 1440×900, all joints at 90°, seen from 80° above and
turning by 1° a frame, without waiting for the screen. The rounds took turns, painted sky first. The program ran at the lowest
priority (`nice -n 19`) beside the other work of the machine, whose load was not written down.

The rest was measured as the figures above, on 29 December 2026; *blown* is a pixel with all three colours above 250. The web page was Firefox on the
LattePanda, **drawing on the processor**: a phone, or a browser with a graphics card, was not tried.

#### The light with a splat

A program [started for a splat](#a-splat-around-the-robot) draws with the Forward+ renderer. The studio was tuned in the Compatibility renderer, which cuts its lamps off at white. Forward+ keeps them
as bright as they are, and **a quarter of the robot was pure white there**. So there, and only there, the same picture goes through a shader, `studio/studio_forward.gdshader`, with a limit:
`FORWARD_STUDIO_ENERGY` 1.2 and `FORWARD_STUDIO_BRIGHTEST` 0.6.

Measured on 1 January 2027, the view of the model alone, 900×700, at rest: Forward+ on the Intel UHD graphics of the LattePanda against Compatibility on its processor. *Differs* is the mean over
the three colours and the pixels of the robot, in levels of 255; *lightest* is the brightness that 5 % of them pass.

| | Differs | Middle | Lightest | Pure white |
|---|---|---|---|---|
| Compatibility | | 110 | 154 | 0 % |
| Forward+ with the numbers of Compatibility | 66.5 | 180 | 255 | 25 % |
| Forward+ with the limit | 6.4 | 123 | 146 | 0 % |

What the renderer changes besides: Forward+ computes light in linear colour and Compatibility in sRGB, the lamp of the edges included, so the two cannot agree
everywhere. The grid and the background have no light and look the same by eye. The numbers of the lamp, the surroundings and the materials are the same for both. **The owner has not seen it, and this table cannot be repeated from the repository**: the scripts that took and compared the
pictures were not kept.

#### Without the studio

A device that cannot make the reflections would show black metal. None was seen: the studio needs only what WebGL 2 always has (the formats
[`RGB9_E5` and `RGB10_A2`](https://github.com/godotengine/godot/blob/4.8-stable/drivers/gles3/rasterizer_scene_gles3.cpp), no extension), and no
report of such a fault on iOS was found. The panel looks all the same. **After its first picture it reads the largest square in the middle of it back once**, which the
robot fills in a window of any shape: where the lightest twentieth of that is darker than `STUDIO_LEAST_LIGHT`, 0.25, the studio did not arrive. Then `robot_view.gd` lets the metal reflect one plain
light colour, which needs no picture and no cubemap, and makes the lamp as strong as it was. Dark walls keep the background dark.

**`?gl` at the end of the address** adds a line below the model: what draws the page, the light that was read, and `reflected` or
`missing, plain light instead`. With a phone in the hand, that line is what to report.

| Chrome on the Intel UHD graphics, 1440×900, with a pose | Brightness | Light read |
|---|---|---|
| the studio | 91.9 | 0.57 |
| without float extensions, with 16 textures as on Apple's devices, named an iPhone | the same | not read again |
| nothing drawn into any cubemap, before this was built | 23.7 | |
| the same, now | 91.4 | 0.16 |

The missing features were hidden from the page by a script that ran before the engine. In the shape of a phone, 390×844 with three pixels in one,
the light read was 0.53, and 0.14 without the cubemaps. It imitates an iPhone and is none. In a window of 1090×800, where the view is more than three times as
wide as high, it was 0.56 and 0.17. There the first version, which read the whole picture with all its background, read 0.23 and took the studio for missing.

#### The points of a room

`points`, above the model, shows a room around the robot as the camera saw it once: coloured points, from a file that
[a tool makes of a recording](points-from-camera.md) and the gateway serves. In the browser and in both programs.

**It is never live, and the line below the model begins with its date**: `points: 174172, recorded 2027-01-02 07:43 UTC, 3 h ago, not live. One viewpoint. They begin where the walk began: drag the view to find them. ...`
The age is counted with the clock of the gateway.

- **Where they are beside the robot is not measured.** Nothing aligns the two: the lens of the camera is put where the walk began, so the room begins there, to the right of where the robot looked then, and its
  floor is below the grid. It stays there while the robot walks and turns. The view opens looking ahead, past the points: drag it.
- Nothing is fetched before the switch is pressed; then it is 1 to 9 MB, over HTTP, beside the connection that carries `STOP`. Switched off, the points stay in the memory of the page. Switched on again, only the
  sheet is asked for, and the points again when they are others. So a new recording is shown after `points` was switched off and on.
- While they are fetched the robot and `STOP` go on. What holds the window, `STOP` included, is short: the programs unpack the file in pieces, and their longest frame took 18 to 40 ms with 500,000 points and 39 to 43 ms with 1,000,000, without a window, on the LattePanda. Reading 500,000 took the iPhone 0.1 s in the trial, where the browser unpacks.
- With them the camera sees 100 m far instead of 10.

| The line says `points: ...` | When |
|---|---|
| `off`, or `174172, switched off` | the switch is off; the second, when they are still here |
| `asking the gateway`, `fetching them` | on their way |
| `..., recorded n/a, ...` | no sheet came that belongs to these points |
| `..., most of them made up between the measured ones, ...` | the file says so. The tool of this repository never adds any |
| `n/a, this gateway has none` | no file is served, by default, or it was refused: the log of the gateway says why. An older gateway says this too |
| `n/a, the gateway does not know itself by this name: ...` | a program that was given a name instead of an IP address: [which names](gateway-protocol.md#which-pages-may-read-it) |
| `n/a, the gateway did not answer, or not to the end`, `n/a, the gateway answered 503` | the network; after 10 s for the sheet, 180 s for the points |
| `n/a, what came is no file of points this viewer reads`, and others | the file, which a gateway of this version would have refused |

After every `n/a` the switch is off again, and pressing it asks again. **Nobody has seen the points drawn in the viewer yet**, only in the trial page before it.

#### A splat around the robot

The Linux and the Windows program can show a Gaussian splat in this view, from a file on the computer they run on. The web page cannot.

**It has to be asked for at the start.** Two small scripts beside the programs do that with the file they are given; in Windows the file can also be dropped onto the script:

```sh
./hexapod-viewer-splat.sh room.ply
hexapod-viewer-splat.bat C:\splats\room.ply
```

They start the program like this, which is the way to add another option, such as the address:

```sh
./hexapod-viewer.x86_64 --rendering-method forward_plus -- --server=192.168.1.63 "--splat=/home/me/room.ply"
```

Without `--splat` the program is what it was before there were splats: OpenGL, the same light, no switch and no line.

- **It needs Vulkan and a graphics card of its own.** Without Vulkan Godot goes on by itself with Direct3D 12 on Windows, and with OpenGL elsewhere or without either. The robot is drawn all the same,
  and the line says why there is no splat. On Direct3D 12 it is refused too: Godot calls every card there with memory of its own a discrete one, and nobody tried it.
- **A laptop has two graphics cards, and the system may choose the one inside the processor.** Then the line says `a splat needs a graphics card of its own`. Choose the other with
  `--gpu-index <number>` before the `--`; with `--verbose` there the program lists the cards with their numbers.
- **On a software Vulkan the program ends at its start**: with Mesa's, 25.2.8 and 24.0.5, Godot 4.8 crashed inside the driver before its first picture, without any splat.

**One splat was seen drawn in the viewer**, by the owner in the Windows program on 1 January 2027: the room as `tools/splat` recorded it, dark because the room was. Its shape, its colours in the light and the robot beside it nobody has judged. The plugin drew one on the owner's workstation on 1 January 2027, [by itself](../docs/research/09h-gdgs-trial-results.txt),
at 372 frames a second with 1,000,000 Gaussians. Here only what is around it was checked, see below.

- **Where the splat is beside the robot is not measured, and the line below the model says so.** It stands in the frame of the view, with the origin of the file where the walk
  began, and at the scale of the file. The robot walks through it by its counted steps. Nothing aligns the two.
- **A splat to try it with comes from the camera of the robot itself**: [`tools/splat`](splat-from-camera.md) turns its depth and its colour into one, from one viewpoint and not trained.
  It has y down by gravity, so its floor lies flat, as far below the robot as it was below the camera.
- **The file is taken to have y down**, as the usual training programs write it, and is turned by half a turn around z, as the plugin does. One with z up, such as the courtyard of the trial, lies on its side.
- `splat`, beside `follow`, switches it off and on. Off, or without a file, the view is drawn as if there were no plugin.
- **Reading is slow**: on the LattePanda the exported program took 12 s for 100,000 Gaussians and 2 minutes for 1,000,000. The window can be used meanwhile. It is closed at once when you
  close it, by ending the process. **When a large splat is there the window stands still for a moment, `STOP` included**: for about half a second at 1,000,000 in the trial. The joypad does not wait for it.
- With a splat the camera sees 100 m far instead of 10, and the edges are smoothed by SMAA instead of MSAA: Godot puts the picture of MSAA over that of the plugin.

| The line says `splat: ...` | When |
|---|---|
| `room.ply, 250000 Gaussians; where it is beside the robot is not measured: nothing aligns the two` | the plugin was given it to draw. Whether it appears on the screen the viewer cannot know |
| `room.ply, 250000 Gaussians, switched off` | the switch is off |
| `reading room.ply, 250000 Gaussians. A large file takes minutes` | the number is what the file claims, until it is read |
| `none, no file was given: ...` | `--splat` without `=<file>`. Without any `--splat` there is no line |
| `none, room.ply: there is no such file. Give the whole path` | a path that does not begin with `/` or a drive counts from the directory of the program, not from that of the shell |
| `none, room.ply: not a splat this viewer reads, ...` | it wants a binary little-endian `.ply` with the properties of 3D Gaussian Splatting. No compressed `.ply`, `.splat` or `.sog` |
| `none, room.ply: the file ends before its last Gaussian`, `there is no Gaussian in it`, `some of its values are not numbers, or too large to draw` | the file is damaged. Every number that would reach the graphics card is looked at, the colours too, which takes 1.2 s of the 2 minutes for 1,000,000 |
| `none, room.ply: 3892259 Gaussians, and more than 1000000 were never tried` | `MOST_GAUSSIANS` in `splat_state.gd` |
| `none, room.ply: this window is drawn with gl_compatibility. For a splat start it with ...` | the program was started without `--rendering-method forward_plus`, or found no Vulkan. The whole command follows, with the file. The file is not read |
| `none, room.ply: this window is drawn through d3d12, and a splat was only ever tried through vulkan` | Direct3D 12. The file is not read |
| `none, room.ply: a splat needs a graphics card of its own, ...` | the graphics inside a processor, or a processor alone. The file is not read |
| `none, room.ply: the plugin that draws splats does not start here` | it does not take its backend `Compute`, which `project.godot` asks for (`gdgs/rendering/backend`) |

**A graphics card of its own is asked for because the plugin hung another.** On 1 January 2027 the Intel UHD graphics of the LattePanda stopped responding with 100,000 Gaussians
(`GPU HANG`, `Vulkan device was lost`), and that ends the program. Why was not looked into, and it was not repeated: the desktop of the station is on the same graphics. Of the cards with their own memory only the NVIDIA one of the trial is known to work; on AMD and Intel
ones it is not tried, and a hang there would end the program too.

**What was checked without a splat on the screen**: the program draws the robot with Forward+ on that Intel graphics, with the script of the splat refusing; a red square, written at the moment and into the picture where
the plugin writes its own, appears with the settings of a splat, vanishes with MSAA, and follows the switch. Reading, placing and every line of the table are tested.

**The plugin** is GDGS, kept as it was released in `src/hexapod_viewer/addons/gdgs/`, and not changed:

| | |
|---|---|
| Version | **v3.3.0**, 30 July 2026 |
| Source | <https://github.com/ReconWorldLab/godot-gaussian-splatting/releases/tag/v3.3.0>, `gdgs-3.3.0.zip`, sha256 `5180b041e750f0c244e30b11ddf58548a9f1f815f69576d1005a0917f2cf8afa` |
| Licence | MIT, in its `LICENSE`, which the programs carry inside |
| States | Godot 4.3 or newer; its own tests run on 4.3 and 4.7.1. On 4.8 it was tried here |
| Why this one | its `Compute` backend sorts on the graphics card. Its `Raster` backend would run in a browser, but sorts on the processor: 237 ms at 1,000,000, over the limit of 100 |

- It is not switched on as a plugin of the editor: that would only import splats into the project. The viewer loads what it needs by path.
- **The web page has none of it.** `export_presets.cfg` leaves `addons/`, the scripts `splat_*.gd` and the shader of the studio out, a test holds the list, and the build of the image fails when the names are in the page. The page has the same 141
  files as before, and grew from 5,260,310 to 5,264,212 bytes, compressed, by words and by the switch it never shows. It does carry the line of `project.godot` that names the backend, which nothing there reads.
- To update it, put the files of the new release in its place, and the version, the date and the checksum here.

#### Why the robot was dark

The first suspect was the renderer: a studio that does not arrive on a real graphics card. It was tested on 29 December 2026 with the web page, 1440×900,
against a gateway of its own that played recorded messages. The brightness is the mean of the pixels of the robot, 0 to 255, over the same pixels each time:

| Web page of 367da19 | A pose every 0.1 s | No pose |
|---|---|---|
| Chrome 159 without a window, on the Intel UHD graphics of the LattePanda | 91.9 | 47.2 |
| Firefox, drawing on the processor | 92.0 | 47.1 |

So the graphics card draws what the processor draws, and the missing pose makes the robot dark. All pictures of the studio had been taken with a pose.
Without one the robot is now lit like with one: 77 over those pixels, where it stands a little differently.

The owner saw it in Safari on iOS and in Opera on Windows with an RTX 2080 Super. The cause is the same for both, because the viewer dimmed the finished
picture itself, whatever the browser had drawn it with. Chrome above is Chromium with ANGLE, as Opera is, but on OpenGL, where Windows normally has
Direct3D. **WebKit and Direct3D were not tried here.** On 30 December 2026 the owner saw the robot bright in all his
browsers, with `NO DATA` over it; what the line of `?gl` says there has not been read.

**Not confirmed by the owner yet**: that his page said `NO DATA` or `NOT LIVE` is concluded from his station, not seen.

#### A new export of the model

1. Put it in the place of `src/hexapod_viewer/model/Hexy.fbx`, under the same name. Leave `Hexy.fbx.import` alone: it
   holds the settings of the import.
2. Run `scripts/scrub_fbx_paths.py src/hexapod_viewer/model/Hexy.fbx`. Maya writes into every export where the scene and the pictures
   were, with the user folder of the exporter. The script writes over each such path with one of the same length that begins at the file, as
   `././Textures/...`; nothing else changes, and Godot finds the pictures as before. With `--check` it only looks, and a git hook does that
   for every `.fbx` in `model/`.
3. Put its pictures in the place of those in `src/hexapod_viewer/model/Textures/`, under the same names, where the FBX looks for
   them. Leave the `.import` files alone. A picture with another name has to end in `BaseColor`, `Metallic`,
   `Roughness` or `Normal`, needs a `.import` file with the settings of the old one, and its name in `test_robot_look.gd`.
4. If the normal map is exported for OpenGL one day, set `process/normal_map_invert_y=false` in its `.import` file, and turn the
   test of it round. **Nothing notices this by itself.**
5. Run `scripts/check-viewer.sh`, and look at the panel.

The bones may be called as in the URDF, `L_front_coxa_jnt`, or as in the rig, `L_Front_Leg_coxa_FS_jnt`; capitals do
not matter. **The viewer compares where each bone is with the URDF.** A joint without a bone in its place, or a mesh
without one, is refused: the panel names it and shows no model. The table `FAULTS` can put such a file right until it is
exported again.

### The layers of the camera

`Depth` and `IR` are off when the window opens, because each is a stream of its own: the
station makes the picture, the gateway sends it and the viewer decodes it **only while its button is
on**, and all of that ends with it.

- **`Depth`** lies over the picture, scaled to its size, at 60 % until the slider `opacity` below
  is moved. The row below shows the colours from near, dark blue, over cyan and yellow to far, dark
  red, with the two distances: 0.3 m and 4.0 m unless
  [the station was told otherwise](#the-previews). Nearer and farther keep the colour of the end.
- **Black is no data**, a pixel the camera could not resolve, or one the colour lens sees and the depth lens does
  not: beside the edge of a near thing, mostly. It is neither near nor far, and something can stand there.
- **`IR`** takes the place of the colour picture; the two are not blended. It needs
  `HEXAPOD_WITH_INFRARED=true` where the camera is; without that it says `NO DATA`.
- **All three lie over the colour picture**, `Depth`, the obstacles and `IR`, by the calibration of the camera, and so on
  each other too. The horizon stays approximate.
- **Violet in `IR` is no place.** An infrared pixel has no distance of its own; it gets that of the depth. Where there is no
  depth nobody knows where on the colour picture it belongs, and it is left out: the strips at the top and the bottom,
  a rim beside near things, and **the whole of a thing the depth has nothing of**, such as a table top close by. It is neither dark nor far.
  The violet is neither a grey nor a colour of the depth.
- With `HEXAPOD_DEPTH_ALIGNMENT=false` each picture is as its own lens saw it: `Depth` and the obstacles are exact over
  `IR`, whose lens the depth is computed in, without holes, and approximate over the colour picture. The line below the
  picture says which holds; the gateway [tells the viewer](gateway-protocol.md). From a gateway that lays only the depth over
  the colour picture, it says that their place over `IR` is approximate.
- `Depth` goes when it is older than a second, and when the picture below it is, and the row says
  `NO DATA` or `NOT LIVE` with its age. An old infrared picture is dimmed like a colour one.

The camera node can align the depth itself. That is work for the machine that holds the
camera, at every picture, and stays off.

### The guide of the joypad

`?` opens it over the panels, and again, or `×`, closes it. The strip with `STOP` stays free, and the space bar stops the robot with the
guide open too. It shows the joypad from above, a plain pad drawn by the viewer: no picture is copied from anywhere.

- **What a control does stands beside the drawing, joined to it by a line**, where the guide has about 930 pixels or more. In a narrower window, a
  phone among them, the drawing has numbers, clockwise from the top left, and the list below it has the words in the same order.
- The guide is 1100 wide in a wide window. The log fits beside it from 1700 on. Below that the one opened last takes the place of the other, also
  when the window gets smaller, and the other comes back when that one is closed or there is room again.
- **It is about the joypad the robot reads, and no other.** One that is connected to the device with the window commands nothing, and
  is not looked for. `joypad of the robot: heard` comes from `joypad_state_age_s` of `status`; after a second without it, `NO DATA`. The
  name of the device is not shown, because nothing on the robot publishes it.
- **A symbol is lit while its button is held**, on the drawing with its line and in the list, a stick leans and a trigger fills as far as it is moved, from the topic `joypad`. After a second
  of silence all are plain. The gateway passes on 15 states a second at most, so **a very short press can be missed here, though not by the robot**.
- **`poses:` says whether walking and moving the body move anything now**, from `pose_source`: `from the walk`, `from Maya`, or `from nobody`, as
  on a robot without Maya and without `HEXAPOD_WALK_FROM_GAIT=true`. `NO DATA` when the bridge says nothing.
- **`tilt of the joypad:` has its roll and its pitch in degrees, live**, `not measured` without a sensor or when its values stand still, or `NO DATA`, and beside it whether
  the body of the robot [follows it](gait.md#the-tilt-of-the-joypad), from `tilt_from_joypad` of `gait` and `pose_source`: `yes` only while the poses come from the walk. Its symbol, between the handles of the drawing and in the list, has a horizon that leans the same
  way, for a joypad seen from behind, and none while no tilt is measured. **It is lit only while the body follows**, not when the joypad leans.
- What the guide says is what `hexapod_gait` and `hexapod_bridge` do. Cross and R3 pressed in do nothing on the robot, and it says so.
- A control added to `JoypadState` needs its field in `joypad_controls.gd`, its words in `labels.gd` and one entry in `PLACES` of `joypad_layout.gd`:
  where it is on the pad, how wide, and on which side its words go. The tests fail until it has all three, and when anything then overlaps, two lines
  meet, or a line passes closer than 24 of the 1000 units of the pad by a control that is not its own. The tilt is no button but the whole pad, so its symbol stands between the handles.

### The log

`Log` at the top left opens [the last lines of the log](logging.md) at the right side, the newest on top, and `×` closes it. `STOP` and the
space bar work as with the guide.

- **Each line has its time in UTC, who said it and how serious it is.** Two lists leave out what is less serious, or all but one source: a
  node, or a part of the robot such as `motion`, `walk`, `joypad` or `topics`.
- `Pause` holds the lines still, and says how many wait.
- The line under the title names the file. **`NOT WRITTEN TO ANY FILE` with the reason** means that the robot is losing its
  memory: a full disk, a folder that is not its own. `NO DATA` means that no log arrives, and that what stands below is old.
- An empty log says so, and so does a filter that leaves nothing. Lines this viewer never got are counted: `... 12 lines went by unseen`.
- It reads the log and does nothing else. The viewer keeps the last 500 lines; what happened before it was opened is in the files.

### Commanding the robot

The strip at the top of the window, which stays there when the rest scrolls. **Whoever opens the window from the local network or Tailscale can use
it: there is no password**, see [SECURITY.md](../SECURITY.md).

| Control | Does |
|---|---|
| the button, saying `STOP`, red | the same as `playstation`: the joints hold their last angles, powered. It never asks for a confirmation, goes out as the finger comes down, and works as long as the window is connected. **The space bar always does the same**, whatever the button says |
| the button, saying `START`, blue | the same as `start`, as the finger lifts. It is refused while no poses arrive, so **with nobody sending them it always says `no valid pose is arriving`**. Maya sends them, and with `HEXAPOD_WALK_FROM_GAIT=true` the walk does |
| `gait`, `speed` | choose tripod, ripple or wave, and the speed of the cycle, within the bounds the robot gives. They change `gait/state`: the Maya rig follows that, and the armed robot follows the rig, or [the walk itself](gait.md#without-maya) |
| `step`, `lift` | how long and how high a step is, in millimetres, within [the range the robot gives](gait.md#which-steps-it-takes). A new length counts from the next foot that lifts, and the robot walks on. `n/a` before the robot has said its step, `NO DATA` when it fell silent. Off, with the reason, when the gateway or the robot is from before them |
| `servos` | the time between two motor writes: the robot's own, or slower ones. The robot does not say which it uses, so none is shown as chosen |
| `reset step and speed` | puts `step`, `lift` and `speed` back to what the robot began with, in one command. The numbers are the robot's, from `gait/defaults`. The gait stays as it is. Off, with the reason, on a robot that does not say them |

- **One button arms or stops.** It says `START` only when the robot has said for a second that it is stopped, and could be armed; else
  `STOP`: while the robot is armed, before it said anything, when it fell silent or its word is more than a second old, while a stop
  is not confirmed, and while the bridge hands out no [ticket](gateway-protocol.md#commands) to arm with. It is `STOP` too from the moment an arm goes out, until its answer
  came, or 1.5 s without one, and a second more: the next tap stops what the arm set going. Why there is no `START` stands beside it. To `STOP` it turns at once. The
  second is there for the finger that comes down to stop just as somebody else did, or taps twice: it must not find `START`.
- **A press means what the button said when it began.** One that began on `STOP` has stopped already. One that began on `START` arms when it lifts, with
  the ticket of its beginning, but not if the robot was armed or stopped in between, which the strip says, nor if the finger slid off, nor if the system
  took the press away: a touch that was cancelled, or a window that lost the keyboard. Then it says `arm: NOT SENT, the press was interrupted`. Held for more than about half a
  second, its ticket can be out of date, and the bridge refuses it.
- **Known limits of the button.** When somebody else arms the robot and that word comes late, **it can say `START` for up to about 1 s while the robot is armed**.
  A phone has no space bar, so for that time it has no stop here: use the joypad. In a browser the engine does not tell a cancelled touch from a lifted finger, so the page
  listens for `touchcancel` itself; tried in Chromium only. A touch that a system ends without saying that it was cancelled is a lift, and arms.
  **A slow page says `START` later or never**, because it hears everything late; `STOP` works there. As found in one probe, not as bounds: after 1.2 s at 200 ms a picture,
  1.5 s at 500 ms, 2.4 s at 800 ms, 2.9 s at 950 ms, and never from about 1200 ms. At one or two pictures a second the bridge may refuse the arm all the same, because a
  ticket lasts 1000 ms; that is read from the code, not measured.
- **Every finger that lands on `STOP` stops**, also with another one resting on the page, turning the robot or dragging a slider. An arm ends only with the finger, mouse button or
  key that began it, and of two on `START` the later one counts. `hold_button.gd` reads touches itself, because the engine makes clicks of one finger at a time only.
  **An open list keeps no press on `STOP` back**, whichever list it is, nor does the menu of the address: the strip closes it before the engine hands out the press. Only where
  a list covers the button does a finger pick the entry. With a second finger beside a list and `START` on the button, the list closes and nothing is sent.
- **The strip never shows what was asked as if it were so.** A gait that was chosen appears only when `gait/state` has it. A slider goes with
  the hand, and beside it stand two numbers: that of the robot, and after an arrow, in amber, the one asked for, `60 mm → 80 mm`.
  The arrow goes when the robot says the same. When it does not within 3 s, or refuses, the slider goes back to the robot.
- **The sliders send while they are dragged**: the first change at once, then at most eight a second, always the newest and never a
  queue, and the last one when the finger lifts. On a slow link the next one waits for the answer to the one before.
  The gateway takes ten a second from each viewer, so an arm in between still fits, and a stop is not counted at all. Measured on the
  LattePanda, all on one machine: see [STATUS.md](../STATUS.md). **A walking robot follows the slider of `step` while it is dragged**, as it does those of
  `lift` and `speed`: [each foot takes the newest length when it lifts](gait.md#another-step-while-it-runs), and the speed follows. That needs
  a robot whose `hexapod_gait` is from 31 December 2026 or later; an older one nearly stands until the finger lifts.
  While the length changes [the feet stand less evenly](gait.md#another-step-while-it-runs), which nobody has tried on the real robot.
- Beside the controls stands what became of the last command: `accepted`, or `REFUSED` with the
  reason. A stop has a line of its own, and so has an arm: no other command pushes them away. A stop only clears what was said of an arm before it.
- **`STOP NOT CONFIRMED: use the joypad or the power switch`** appears when the robot has not said
  that it is stopped 1.5 s after `STOP`, by the clock of the window, or at once when the connection
  breaks. Only the robot saying so makes it go away, not an answer and not a new connection, and only
  in a report from after the press: one that was under way already counts for nothing. That takes half a second longer.
- **An arm that was held up never undoes a stop**, whoever stopped: it carries the ticket of the
  moment it was pressed, and a stop ends all tickets. `NO ANSWER` to an arm therefore means that it
  counted within a second or not at all; `robot armed` or `robot stopped` tells which.
- **The space bar works while the window, or the page in the browser, has the keyboard**: not while
  the address bar, another tab or another program has it. There it does nothing but stop, also in an
  open list; Enter presses a button and picks an entry. When the button turns to `START` it lets go of the keyboard, so the Enter after a stop does not arm.
- Everything is off, and says why, while there is no connection, when the gateway takes no
  commands, and when the address of this computer may not command.
- **Closing the window does not stop the robot.** The joypad commands beside it, and
  the last one wins; either can stop what the other armed.
- `STOP` is no emergency stop: it needs the network and three programs. Keep the power switch
  within reach.

### Servo activation

The servos report nothing, so a bar shows **the commanded angle, not the effort**: how far from
rest the servo is asked to go, in percent of the way there is.

```text
activation = |angle - 90°| / 90° × 100, from 0 to 100     rest 0 %, either end 100 %
```

Orange is above 85 %, a colour and no alarm. A leg is told by the name of its joint in the URDF,
`L_front_coxa_jnt`; a name of another form goes into a group `other`, and no leg is guessed.
**The bars are `n/a`, and [the model](#the-robot-in-3d) is not live, unless `joint_command` was heard in the last five seconds**, which
`dashboard/status` tells: `dashboard/joint_degrees` itself repeats the last pose for ever, and
says 90° before there was one.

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
turns them into topics it can:

| From | To | How |
|---|---|---|
| `/d455/color/image_raw` | `/dashboard/color/compressed` | `republish` of `image_transport`: JPEG, every picture |
| `/d455/depth/image_rect_raw` | `/dashboard/depth/compressed` | `hexapod_depth_preview_node`: one pixel in two each way, laid over the colour picture, 5 Hz, in false colour, `bgr8` on `/dashboard/depth`; then `republish`: JPEG |
| `/d455/infra1/image_rect_raw` | `/dashboard/infrared/compressed` | the same node: one pixel in two each way, laid over the colour picture by the depth of the same moment, 5 Hz, `bgr8` on `/dashboard/infrared`; then `republish`: JPEG. Without the alignment 10 Hz and `mono8` |
| `/d455/depth/image_rect_raw` | `/dashboard/depth_preview` | the same node: the pixels as they are, for a program |

- **The depth is laid over the colour picture** out of the calibration the camera publishes, see
  [how](vision.md#laying-the-depth-over-the-colour-picture). It then has the size of the colour picture divided by
  `depth_decimation`, 320×240, and the frame of the colour lens. **Until the whole calibration has come nothing is
  published**, neither depth nor obstacles, and the log of the service names the topic that is missing.
- **The infrared goes where the depth of the same pixel goes**, 320×240 as well, see
  [how](vision.md#the-infrared-picture-with-it). It is made only from a depth and an infrared picture **with the same time
  stamp**, which the camera gives both. Whichever comes first waits, up to five pictures long. When the other never comes that
  one is left out; the next depth tries again and the log says so every five seconds.
- **So the infrared comes as often as the depth, `depth_rate_hz`, 5, not at 10**: working out the places is what costs, and
  one pass gives both pictures. `infrared_rate_hz` can still make it fewer. For more, raise `depth_rate_hz`, at
  [its price](#the-alignment-measured).
- **`depth_alignment`**, `HEXAPOD_DEPTH_ALIGNMENT` in the `dashboard` service, is on by default. Off, the depth goes out
  as its own lens saw it, 424×240, and needs no calibration.
- **`depth_topic`**, `HEXAPOD_DEPTH_TOPIC`, must be a raw depth while that is on. The depth the camera node
  aligned, `/d455/aligned_depth_to_color/image_raw`, is refused, with a line in the log, so that nothing is aligned twice. To
  use it, switch the alignment here off; the viewer then says "approximate", since the gateway cannot know better.
- **The depth preview is still depth.** It stays `16UC1` in millimetres, so
  a viewer can colour it and read a distance off it as from the full picture. Pixels are
  copied, never averaged: the mean of a wall and of a pixel the camera could not resolve,
  which is 0, would be a distance nothing is at.
- **It is less than 1 MB/s** against 24.4, worked out from its size and rate.
- **The coloured depth is a picture and no measurement.** From `depth_near_m`, 0.3, dark blue, over
  cyan and yellow to `depth_far_m`, 4.0, dark red; a pixel without a distance is **black**, which no
  distance is.
- **All of them read the camera only while somebody reads them**, so a dashboard nobody looks at
  pulls no picture off the robot. The depth node checks for a viewer twice a second, and colours
  no picture while only the obstacles are read.
- Arguments of the launch file: `depth_rate_hz` 5.0, `infrared_rate_hz` 10.0,
  `depth_decimation` 2 for both, `depth_near_m`, `depth_far_m`, `depth_jpeg_quality` and
  `infrared_jpeg_quality` 80. `hexapod.launch.py` has the two distances and the alignment as well, and hands them
  to the gateway for the legend and the note: set them there.
- **The compressed depth topic of the camera node is no substitute.** Its plugin writes
  JPEG, which cannot hold sixteen bits. That is read from the source, not observed.

**Why JPEG for the depth, and at this size.** One real picture each, OpenCV on one core of the
LattePanda, 28 December 2026:

| Picture | Coded as | Size | Time |
|---|---|---|---|
| depth in colour, 424×240 | **JPEG, quality 80** | 14.8 kB | 1.1 ms |
| | PNG, level 1 | 31.9 kB | 6.8 ms |
| | PNG, level 3 | 28.2 kB | 8.0 ms |
| infrared, 424×240 | **JPEG, quality 80** | 17.4 kB | 0.5 ms |
| | PNG, level 1 | 53 kB | 4.4 ms |
| depth in colour, 848×480 | JPEG, quality 80 | 36 kB | 3.2 ms |
| | PNG, level 1 | 86 kB | 25.6 ms |

JPEG blurs the edge between a colour and the black of no data by a few pixels. That is the price,
and the reason not to read a distance off it.

The size of the colour JPEG depends on the scene and on `color_jpeg_quality`, an argument of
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

- **Its pixels are those of the depth preview**, so they fit the colour picture only while that is
  [laid over it](#the-previews), which is the default. The viewer scales them to the size of the picture, and says so when
  the place is approximate.
- **A pixel with no depth counts as nothing there**, however near the thing stands. Laid over the colour picture, that
  is every pixel of a strip at the top, about 35 of 480 rows, and at the bottom, about 20, which the depth lens does not see.
- **A thing beside the colour picture is not reported**, though the depth lens, which sees about 5° more to each side,
  has it. With the alignment off it is.
- **It is not a map.** Nothing is remembered from one picture to the next, and nothing is
  placed in the room.
- **Nothing in the robot acts on it.** It is for a person to look at.

Checked on 27 December 2026 against the camera, with the limit raised to 3.0 m: 22 cells,
and a separate recount of the same picture with numpy agreed on all 22 distances. They
arrived at 4.5 Hz, and the node was still lazy. With the default of 0.60 m a real scene
gave three cells, at 0.53 m, 0.52 m and 0.52 m. **No ruler was held to them.** All of that
was before the message changed its type; the grid behind it is the same.

## What a viewer costs

A viewer that is connected has the colour picture and the obstacles made, whatever its buttons say,
and the node behind the obstacles then reads the raw depth, 24 MB/s. `Depth` and `IR` cost nothing
until their button is on: [measured](#the-layers-measured).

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
  moment early, so the rate lies between 4.3 and 5. Of a camera set to
  [another rate](vision.md#the-profiles) it is less: 3.75 to 5 of 15 Hz.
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

### The layers, measured

On the LattePanda on 28 December 2026, in the evening, with infrared and IMU on and High Density. The nodes
of this change ran beside the services on a ROS domain of their own, fed by a small program that read the
running camera and passed its messages on; that hop is not in the figures below. One client that only
counts, 20 s for each row, in percent of one core:

| Asked for | Depth preview node | JPEG of the layer | JPEG of the colour | Gateway |
|---|---|---|---|---|
| nobody connected | 0.0 | 0.1 | 0.1 | 0.1 |
| no layer | 2.7 | 0.1 | 14.1 | 8.0 |
| `Depth` | 2.9 | 0.8 | 13.5 | 8.6 |
| `IR` | 4.2 | 0.9 | 13.0 | 8.6 |
| both | 4.8 | 0.8 and 1.0 | 17.1 | 9.1 |

| Picture | Arrives | Size | A picture | Age at the client, median |
|---|---|---|---|---|
| `depth` | 4.3 to 4.5 a second | 0.06 MB/s | 14 kB | 15 to 18 ms |
| `infrared` | 8.0 to 8.3 a second | 0.15 MB/s | 18 kB | 13 to 14 ms |
| `colour` beside them | 25 to 28 a second | 1.3 to 1.4 MB/s | 50 kB | 22 to 25 ms |

- **`Depth` takes the station about 1.5 % of a core and `IR` about 3 %.** The camera node went from 17 % to
  19 % and 22 %, because it hands the raw infrared to one more reader.
- The two new `republish` processes take 65 MB each at rest, 74 MB at work, much of it shared libraries.

The Linux program at 1440×900 on the same machine, 25 to 30 s each, load average 3 to 7:

| Layers | Drawn | Pictures a second shown |
|---|---|---|
| none | 21 to 27 frames a second | 15 to 22 |
| `Depth` | 22 to 34 frames a second | 12 to 25 |
| `Depth` and `IR` | 18 to 22 frames a second | the infrared, 8 |

The spread from run to run is larger than what `Depth` costs. The program took 43 % of a core with and
without it.

**With infrared and IMU both on, 27.5 to 29.9 pictures a second were still reached**, and 3.7 to 4.5 messages
of obstacles, by a client of the running gateway, also while one core compiled. An hour later it got 22.7,
and the camera itself gave 27 pictures a second with gaps of 134 ms. The load average was 17 then, two viewers were connected from
other machines, one core analysed code, and the processor ran at 1.3 to 1.5 of its 2.9 GHz, at its limit
of 10 W. The watchdog restarted the camera three times in twenty minutes.

**Why the pictures had once fallen to 16 a second, and the obstacles to 2.3, is open.** That was not seen again at
the running gateway. Infrared and IMU were not switched off for comparison, which takes a restart of the
camera, so what they cost the colour picture is not known either.

### The alignment, measured

On the LattePanda on 29 December 2026, in a container without a network and of the lowest priority: four recorded depth
pictures replayed at 30 a second with the real calibration, a gateway, and one client with `Depth` on, connected for 40 s. The
preview node, in percent of one core, over 30 s of these; the arrivals over all 40 s, a second. Three rounds, load average 2 to 5:

| Node | CPU | `depth` arrives | `obstacles` arrive |
|---|---|---|---|
| of the image, before | 3.7, 3.9, 3.2 | 4.4, 4.4, 4.4 | 4.4, 4.4, 4.4 |
| new, alignment off | 3.7, 3.7, 3.2 | 4.4, 4.1, 4.5 | 4.4, 4.1, 4.5 |
| new, alignment on | 7.9, 7.3, 6.3 | 4.3, 4.3, 4.5 | 4.4, 4.3, 4.5 |

The alignment of one picture, 424×240 to 320×240, took 8.5 ms in the median and 11.9 ms with a distance in every pixel, timed
before the last tidying of the code. **Figures of this code in the running service, with the live camera, are still to be taken.**

The same way on 30 December 2026, with `IR` beside it: three recorded pictures of each, depth and infrared with one stamp, three
rounds, load average 5 to 10. "Before" lays only the depth over the colour picture:

| Node, layers on | Preview node | JPEG of the infrared | `depth` arrives | `infrared` arrives | of its bytes |
|---|---|---|---|---|---|
| before, `Depth` | 7.7, 7.5, 7.6 | 0 | 4.4, 4.5, 4.4 | | |
| new, `Depth` | 7.7, 7.8, 7.5 | 0.1 | 4.5, 4.4, 4.4 | | |
| before, `Depth` and `IR` | 9.9, 10.2, 10.1 | 1.2, 1.3, 1.2 | 4.3, 4.3, 4.3 | 8.2, 8.0, 8.1 | 0.20 MB/s |
| new, `Depth` and `IR` | 10.7, 11.6, 11.2 | 0.7, 0.7, 0.7 | 4.3, 4.4, 4.4 | 4.2, 4.3, 4.3 | 0.07 MB/s |
| new, alignment off, `Depth` and `IR` | 6.3, 6.2, 6.0 | 1.2, 1.1, 1.2 | 4.3, 4.3, 4.3 | 8.2, 8.0, 8.1 | 0.20 MB/s |

- **`IR` laid over the colour picture costs about as much as before, half a percent of a core more with the JPEG, at half the rate.** `IR`
  without `Depth` was not measured; the depth is worked out for the obstacles in any case.
- 4 or 5 of about 175 depth pictures found no infrared of their moment, and none was sent for them.
- The colour picture goes through another process, and the walk through another node: neither was part of this.

### The viewer, measured

On the LattePanda on 28 December 2026: camera, previews, the service with its own gateway, a second
gateway from the image built that day, **and the viewer itself on that one machine**, load average 5
to 12, the robot standing and stopped, the servos off. The viewer read the second gateway, and this
is what fed it:

| Panels | Fed by | Arrives |
|---|---|---|
| picture, lines of text, obstacles, feet and path, telemetry | the running robot | 29.6, 9.9, 4.8, 14.9 and 2.0, 9.9 a second |
| gyroscope and horizon | **one recorded sample played over and over**, at 200 and 60 Hz: the IMU is off | 14.9 a second each |
| servo bars | nothing: they stood at `n/a`, because no pose was sent. **Moving bars are not measured** | the joints 14.9 a second, not drawn |

| Viewer, 1440×900 | Drawn | Pictures a second |
|---|---|---|
| Linux program on its desktop, 45 s | 29 to 37 frames a second | 26 to 30 shown of 26 to 30 |
| Web viewer, Chromium 161 without a screen, on the GPU, three runs | 48 to 58 frames a second, by the browser | 28 to 31, read once a run |

The Linux program took 43 % of one core and 199 MB, the gateway 9 % of one. The pictures were
86 kB, by daylight, at the old quality of 95. These are the rates of a good hour:
in the dark earlier that day, with pictures of 144 kB, the web viewer showed 14 to 18, and a second
gateway got 17 to 27. The cause was not looked into.

The first slice of the viewer, earlier that day, load average 10 to 15:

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
| 2 | whose poses the bridge follows: `POSES FROM MAYA`, `POSES FROM THE WALK` or `NO POSES`; `POSE SOURCE SILENT` with a bridge from before the line. None while the bridge is silent |
| 3 | `SERVOS READY`, `SERVOS NOT READY` or `SERVOS ABSENT` |
| 4 | the size and rate of the camera, as in `640x480 · 30 Hz`, or `CAMERA SILENT`, or `CAMERA UNREADABLE` |
| 5 | the gait, and the one asked for when it differs, as in `RIPPLE > wave`; or `GAIT SILENT`, and then the next three are missing |
| 6 | the speed, as in `SPEED x0.50` |
| 7 | `WALKING` or `STANDING` |
| 8 | how far the robot walked, as in `AHEAD +1.25 m  LEFT -0.50 m` |
| after it | `FROZEN: R_FRONT OUT OF REACH` while [the walk is frozen](gait.md#when-the-walk-freezes), with the first leg that does not reach. No line otherwise |
| after it | `BODY TILTS WITH THE JOYPAD` while [Select has the body follow it](gait.md#the-tilt-of-the-joypad), the robot is armed and its poses come from the walk. No line otherwise |
| last | `NO JOYPAD` or `JOYPAD UNREADABLE`; no line while the joypad is read |

**A topic that said nothing for a second is said to be silent**, never shown at its last
value. The number of lines changes with what is heard, so a viewer must not take a line
by its number. The lines go out with or without a camera; they used to wait for its first
`camera_info`, because they were drawn in the pixels of its picture. A `camera_info` that
gives a size of zero is logged as an error and otherwise ignored.

The message holds no colour, no position and no drawing. The reticle, the heading and the
two sticks that used to come with it are for the viewer to draw, from `gait/state` and
`joypad/state`; the sticks are in [the guide of the joypad](#the-guide-of-the-joypad).

## What it does not tell

- **`joint_states` is the pose that was asked for, not one that was measured.** The servos
  report nothing. With the robot stopped the model keeps the last pose it was sent, and at
  rest before any.
- **The direction of each joint in the model is not measured.** `joint_signs` in
  `config/joints.yaml` of `hexapod_model` holds +1 for all eighteen. In `joint_states` a wrong one shows with a pose of Maya and
  not with the walk, which is commanded by the same signs. A, B and C are taken as the front, middle and back legs, as
  `tools/maya/README.md` records.
- **The heading and the way walked are what the walk intends**, from `gait/state`. Nothing
  measures where the robot is.
- **In TF the body does not move over its feet, and `root_jnt` is not a frame.** The viewer moves it [by itself](#the-robot-in-3d). `Hexapod.urdf`
  hangs the body and six foot links from its root by `floating` joints.
  `robot_state_publisher` publishes **no transform** for a floating joint — it logs
  `Floating joint is not supported; skipping segment from root_jnt to ...` — so `root_jnt`
  and the six foot frames are not in TF, and the root of the tree a viewer sees is
  `body_jnt`. This document used to say the floating joints were treated as fixed, which
  was wrong. The feet that are drawn are visuals of the tibia links, and do move with the
  legs.

## A viewer cannot move the robot by itself

It can send no pose: `hexapod_gateway` offers the ROS graph [its four
commands](gateway-protocol.md#commands) and nothing else, and a test that asks the graph fails when
that changes. A viewer without ROS therefore has no way to `joint_command` or `motion_enabled`.
**It can arm**, though, and the robot then follows the poses of the rig, or the walk of the joypad where that is switched on. **Keep it at that**: another
command is a decision about safety, not a new message.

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
connect to the real one when it is, show in every panel the recorded message of its topic, take it
back when the topics fall silent, and stay connected through it.

The dev container has no Godot: the project is opened, tested and exported by
`docker/Dockerfile` alone. To edit it, open `src/hexapod_viewer` in a Godot editor of the
same version.

## Versions

| Part | Version | Why |
|---|---|---|
| Godot, with its export templates | 4.8, the official release | MIT; the latest stable version, see above |
| uWebSockets | 20.79.0 | Apache-2.0; [why this one](gateway-protocol.md#why-uwebsockets) |
| IBM Plex Sans, IBM Plex Mono | 1.3.6, 2.5.0 | OFL 1.1; the two fonts of the viewer, licence beside them |
| Studio Kontrast 04, the light of the 3D view | 1k, fetched on 29 December 2026 | CC0 1.0; [from Poly Haven](#the-light-of-a-studio) |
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

Seen on 28 December 2026 in the Linux program and in Chromium, live: the picture and its age, the
lines of text, three obstacles, the six feet standing, `stopped`, and `n/a` or `NO DATA` in every
part without a source.

Seen on 27 December 2026 with the viewer of the time, the robot standing: the model at rest,
the eighteen joints at 90°, the six feet, the ages and rates of the status, three obstacles
over the depth preview.

Seen that evening, live, in the Linux program: the gyroscope at rest, roll +2.3°, pitch +0.9° and the
horizon with the real IMU; and `Depth` over the colour and over the infrared picture, from a gateway beside the
service. In a start of the camera whose accelerometer read double, roll, pitch and the horizon were `n/a`.

Not checked:

- **Which way roll, pitch and the horizon turn.** It rests on the axes given above and was never
  compared with a camera that is tilted.
- **The servo bars with a robot that is sent poses**, and `armed`: seen with recorded messages.
- **A robot that walks**: the line of the track and a foot in the air were seen with recorded
  messages, never with a walk.
- The distances of the obstacles against a ruler.
- **The depth laid over the colour picture, in the window, with the live camera.** It was checked on recorded
  pictures, see [the vision notes](vision.md#laying-the-depth-over-the-colour-picture).
- The Windows program, on Windows. The web viewer in anything but Chromium, and on a real tablet
  or phone: a window of the size of a phone was tried, with a finger that scrolls, in Chromium.
- A viewer open for hours, or one on another machine, over the LAN or through Tailscale.

Nothing joins `camera_link` to `body_jnt` in TF: the URDF has no camera mount. A viewer that
shows the model has to leave out the frames of the camera, see
[TODO.md](../TODO.md#dashboard).

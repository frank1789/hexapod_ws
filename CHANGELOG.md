# Changelog

Notable changes, newest first. Nothing has been tagged yet, so everything since the
move to ROS 2 is under `Unreleased`.

Add an entry in the same change as the code. Before running `cz bump`, save the
`Unreleased` section: the command replaces it with a list generated from the commit
subjects.

## Unreleased

### Removed

- **Foxglove, the viewer of the robot until now.** The Godot viewer below replaces it. Gone are
  `foxglove_bridge` and port 8765, `foxglove_msgs`, the layout `tools/foxglove/hexy.json`,
  `HEXAPOD_DASHBOARD_PORT`, `HEXAPOD_DASHBOARD_ADDRESS` and the `port` and `address`
  arguments of `hexapod_dashboard.launch.py`

### Added

- **The room as coloured points around the robot, in the browser too.** `tools/splat/points_from_recording.py` makes them of a recording of the camera, one for each depth pixel, the gateway
  serves that file, and `points` in the robot panel fetches and shows it, with its date, its age and the words that it is not live. **Off by default**: set `HEXAPOD_POINTS_FILE` in `.env`, and
  read in [SECURITY.md](SECURITY.md) who can then fetch the room. One viewpoint, and **where it is beside the robot is not measured**. Only the station needs a new image; the programs have to be exported again.
  **Nobody has seen it drawn in the viewer yet.** See [doc/points-from-camera.md](doc/points-from-camera.md)

- **A splat out of the robot's own camera, to test with.** `tools/splat/capture.sh` records the depth, the colour and the calibration of the D455, which has to stand still, and
  `tools/splat/splat_from_recording.py` makes one Gaussian for each depth pixel that has a colour. It is in metres, with y down by the accelerometer, so the viewer and
  `hexapod_voxelise --up -y` take it as it is, and a `.json` beside it says what was left out and why. **Not trained, one viewpoint, not aligned to the robot, and nobody has seen it drawn.**
  Nothing on the robot or the station has to be updated. See [doc/splat-from-camera.md](doc/splat-from-camera.md)
- **The Linux and the Windows program can show a Gaussian splat around the robot**, when started for it: `hexapod-viewer-splat.sh <file.ply>` or `.bat`, two scripts that `scripts/export-viewer.sh` writes beside
  the programs. There is a switch beside `follow`, and a line that says which file, how many Gaussians, or why there is none. It is drawn by the plugin GDGS v3.3.0 (MIT), which is now in `src/hexapod_viewer/addons/gdgs`.
  **Where it is beside the robot is not measured: nothing aligns the two.** It needs Vulkan and a graphics card of its own, and takes at most 1,000,000 Gaussians. **Nobody has seen a splat drawn in the viewer
  yet.** Started as before, the programs are as before, and the web page has none of this. See [doc/dashboard.md](doc/dashboard.md#a-splat-around-the-robot)

- **A body moved in Maya moves on the 3D robot, and its feet stand.** Before, the body stood still and level, and the six feet slid under it, up to 9 cm. The viewer
  now works the body out from the angles, so that the feet that stand stay where the walk has them, and says below the model by how many of the six: it is not measured. Feet that are
  lifted move alone. When nobody can tell which feet stand, as with a whole side lifted, the body is level as before, and the line says that feet can slide. While a walk steps
  under legs that stand still, the robot stays where it is. The station needs a new image, the
  robot nothing. **Tried with the recorded poses only, not with Maya, nor in a browser**

- **The arrows of the joypad push the body of the walking robot**, ahead, back and to the sides, at 12 cm/s and up to 3 cm, as they do on the rig in the
  Maya panel. The feet stay where they are, a leg out of reach holds the body or freezes the walk as with the other moves, and Triangle recentres it. `GaitState` has two
  new fields, `body_x` and `body_y`, so **update the robot and the station together**; the log has them in `body_shift`. **With the servos on and
  `HEXAPOD_WALK_FROM_GAIT=true` they move the real body, and the weight comes closer to the edge of the standing feet**, see
  [how close](doc/gait.md#how-close-the-body-comes-to-the-edge-of-the-feet). Not tried with a joypad, nor on the robot
- **The Maya rig follows the tilt of the joypad too.** The bridge sends `tilt` on port 5557, `known`, `roll` and `pitch` in radians, and in the panel Select now switches it on and off, by the rules
  of the robot: the speed and the limits of R3, back to where it was at a second press, and the end at Triangle, Playstation, or a sensor or joypad that falls silent. With a silent joypad a way back that a leg holds for a second is given up. **Select no longer recentres the body of the rig, Triangle
  alone does.** In `link_config.json` `tilt_button` replaces `reset_button`, which is refused, and the two axes of R3 have a `tilt`: **copy that file to the workstation with the panel**. The
  panel works with a bridge from before this and says that the tilt is not there, and the panel from before takes no notice of the new field. **While the rig is sent to the robot, whoever tilts the joypad moves the robot.** Which
  way the sensor points is still not checked. **Not tried in Maya nor with a real joypad**
- **Select makes the body lean as the joypad is held**, from the accelerometer of the PS3 controller, and a second press lets it go back to where R3 had it.
  The limits, the speed and the reach are those of R3. It works only while the armed robot follows the walk, and ends at Triangle, at a stop, when Maya takes over, and when the values of the sensor
  stand still for 3 s, as out of range. **A joypad put down on a table may leave it on, not tried: press Select, or stop the robot, first.**
  With two joypads connected there is no tilt. **On the robot Select
  no longer recentres the body, Triangle alone does**. **With the servos on and `HEXAPOD_WALK_FROM_GAIT=true` it moves the real body whenever
  somebody tilts the joypad.** `JoypadState` has three new fields and `GaitState` one, so **update the robot and the station together**. The container needs no new
  device. New variables `HEXAPOD_JOYPAD_TILT_ROLL_SIGN` and `HEXAPOD_JOYPAD_TILT_PITCH_SIGN`: **which way the axes point is worked out and not checked**,
  see [the two lines to check it](doc/gait.md#the-tilt-of-the-joypad). **Not tried with a joypad**
- **The guide of the joypad shows the joypad.** Behind `?` is a drawing of the pad with every control in its place, lit while it is held, and what
  it does beside it, joined by a line. In a narrow window and on a phone the drawing has numbers, and the list below has the words. The guide is wider
  than it was, so below 1700 pixels it and the log take each other's place, and closing one brings the other back. **Not tried in a browser or on a phone**
- **The sliders of the walk act while they are dragged**, up to eight times a second, and the last value goes when the finger lifts. Beside the
  number of the robot stands the one asked for until the robot has it. Before, a change was sent only at the end of a drag. The station needs a new image
- **`reset step and speed` in the viewer** puts length, height and speed back to what the robot began with, and leaves the gait. `hexapod_gait` says those
  numbers on the new topic `gait/defaults`, an existing message, and the gateway passes them on as `gait_defaults`. **The robot needs a new image for the
  button**, not at the same moment as the station: until then it is off and says why. **Not tried in a browser or with a finger**
- **The robot has a memory.** `hexapod_logger`, in the `dashboard` service, writes down what every node says, every arm and stop with its reason, every
  button, the walk and its freezes, each topic that falls silent or comes back, how often each arrives, and poses and steps ten times a second, as JSON
  lines in `./robot_logs`. All together never more than 1 GB. `tools/robot_log/robot_log.py --from 14:02 --to 14:05` says what happened then, and
  for each walk its direction, its way, the range of the joints and their largest jump. `Log` in the viewer shows the last lines. It only listens. New
  variables `HEXAPOD_WITH_LOGGER`, `HEXAPOD_LOG_DIR`, `HEXAPOD_LOG_TOTAL_MB` and `HEXAPOD_LOG_DATA_RATE_HZ`, see [doc/logging.md](doc/logging.md).
  **Whoever reaches port 8090 can read those lines**, see [SECURITY.md](SECURITY.md). Update the station; the Pi needs nothing. **Not tried on the live robot**
  **It takes about a fifth of the CPU it took at first**, 1.7 to 2.0 % of a core of the station instead of 9.7 to 12.5 % on a made-up graph with the topics of the live one:
  it fetches the messages ten times a second and is not woken for each. It no longer reads the IMU unless `imu_rate_hz` says so, nor the `camera_info` of the infrared picture:
  the camera sends those only for whoever reads them. `camera_info_topic` in `logger.yaml` is `camera_info_topics` now, a list and the old name is warned of.
  What came just before it is stopped is written, and it says when a publisher cannot be heard, was never heard, or lost messages on the way.
  `robot_log.py` shows for each topic how many were missed
- **A guide of the joypad in the viewer**, behind `?` at the top left: what every control does on the robot, with symbols the viewer draws
  itself, lit while a button is held. It says whether the robot hears its joypad; a gamepad at the viewer's machine is not looked for.
  The gateway carries two more topics to look at, `joypad` and `pose_source`: **update the station**. Nothing a client sends gets onto either
- **The 3D robot walks over the ground**, as its steps are counted, and its body lifts, turns and tilts over its feet when the joypad
  moves it. The camera follows, unless `follow` is switched off. The way walked and the footholds are drawn on the ground too. For poses
  of Maya see the entry on the body in Maya. The robot is drawn 0.15 s behind, so that no standing foot slides. **Not seen in a browser**
- **The Maya rig moves the 3D robot of the dashboard before anything is measured.** While `rig_mapping.json` is not
  complete, the panel uses `rig_mapping.worked_out.json`, worked out from the model by `make_worked_out_mapping.py`, **only
  as long as the robot says that it has no servo node**, and stops when it says that one appeared. The bridge says so in the new field
  `servos` of the walk on port 5558, and refuses by itself poses marked `"mapping": "worked_out"` while one may exist. New
  parameter `without_servos`, set by `hexapod.launch.py`. A measured mapping always wins, and goes to the robot as before. **The
  robot needs a new image, and the panel its new files.** The worked-out signs prove nothing about the real robot. **Not tried in Maya**
- **The Maya panel fits the rig that names its legs by where they stand**, exported on 29 December 2026. The walk and all mappings find each leg by the
  place of its coxa, so the scene before works too; a turned, mirrored or misnamed one is refused, and so is a mapping file without places.
  `rig_mapping.json`, still not measured, now gives the motors A the legs at +X, where the walk goes. That is half a turn from before: front with
  back and left with right. **Which motors the real robot has there is still open. The panel needs its new files. Not tried in Maya**
- **`calibrate_mapping.py --from-worked-out`** proposes the angle and the direction of each joint, to be confirmed one by one
  on the robot. Nothing is saved without that. **With or without it, the tool now records only from a robot that says it has a
  servo node**, so it needs the new image and `hexapod_gait` running. `tools/maya/README.md` has a checklist for the first time with the servos on
- **The joypad moves the body without Maya too**, where the robot follows the walk: R2 and L2 its height, L1 and R1 its yaw, R3 its
  two tilts, Select and Triangle back to its rest, with the speeds and limits of the Maya panel. **With the servos on it moves the real
  body.** It stops where a leg does not reach. **A walk that comes to a place out of reach freezes in the middle of the step, as the rig does
  in Maya, perhaps with a foot in the air**, by the owner's decision: the robot stays armed and the walk goes on by itself once
  the leg reaches again. The dashboard says so: `FROZEN: R_FRONT OUT OF REACH`. New parameters `body_*` in `gait.yaml`, without which `hexapod_gait` does not start. `GaitState` and the feed `gait` say
  `body_z`, `body_roll`, `body_pitch`, `body_yaw` and `frozen_by`: **update the robot and the station together**. **Not
  tried on the robot, and nobody has checked the directions by eye**
- **Triangle brings the walk back to its rest pose**: the feet in the air finish their step, all six step home,
  and a stick still pushed commands again only once it was released with the feet at rest. The way walked is kept;
  it neither arms nor stops. In the Maya panel it also recentres the body, as Select does, and can no longer be
  bound in `link_config.json`. **Not tried on the robot or in Maya**
- **The robot can walk from the joypad without Maya**, with `HEXAPOD_WALK_FROM_GAIT=true` or `walk_from_gait:=true`. **Off by
  default**: with the servos on it moves the real legs. `hexapod_model` works out the eighteen angles of every step, on
  `gait/joint_angles`, and the bridge, still the only publisher of `joint_command`, passes them on while the robot is armed and Maya is silent. With
  the servos off that is a simulation, shown by the robot in 3D. **A change between Maya and the walk does not stop an armed robot**, by
  the owner's decision; a stop still needs a new arm. The bridge says whom it follows on `pose_source`, and `dashboard/hud` has a line for it.
  Feet without a solution give no pose, and stop the robot after `stream_timeout_ms`
- **The depth and the obstacles lie over the colour picture**, exactly and not only scaled to its size.
  `hexapod_depth_preview_node` lays the depth over it on the station, after the decimation, with the
  calibration the camera publishes. **Until that has come there is no depth and there are no obstacles**, and
  the log says what is missing. The preview is 320×240 now, the size of the colour picture halved, not
  424×240, and in the frame of the colour lens. What only the depth lens sees, about 5° to each side,
  is in neither the picture nor the obstacles any more.
  `HEXAPOD_DEPTH_ALIGNMENT=false` brings back what was; `HEXAPOD_DEPTH_TOPIC` names another depth.
  The `hello` of the gateway says `aligned_to` for the depth, and the viewer words its note by it. The images need
  `realsense2_camera_msgs` to build
- **The infrared picture lies over the colour picture as well**, and so under the depth and the obstacles, by the
  places of the depth of the same moment. **Where there is no depth it has a hole, in violet**, since nobody knows where
  the pixel belongs. It is 320×240 and in colour now, and comes 5 times a second, as the depth does, not 10. The `hello`
  has `aligned_to` for it too. `HEXAPOD_DEPTH_ALIGNMENT=false` brings back the whole picture as its own lens saw it
- **The IMU of the D455 on the Raspberry Pi.** `scripts/build-hid-sensor-modules.sh` builds the
  HID sensor drivers the kernel of Raspberry Pi OS lacks, as modules for the running kernel.
  Run it again after an update of the kernel. The udev rule of the IMU now keeps its group
  where Intel's own rules are installed too.
- **`hexapod_voxelise`, from a Gaussian splat to a mesh for collisions and paths**, in the new package
  `hexapod_voxel`, without ROS, Godot or a GPU. It adds up the density in voxels, cleans it up,
  finds the space a capsule of the size of the robot gets to from a seed, and writes the shell of that space as
  `.glb`. Faces that close a gap the robot does not fit into are a mesh of their own, `invented`. A seed in
  something solid is an error. Tried on made-up splats only, see `doc/voxel.md`
- **The step can be set while the robot walks**, its length and its height, from the viewer, from ZeroMQ port
  5559 and from the Maya panel, where it was not tried. A foot in the air finishes the step it began: both count from
  the next foot that lifts, and the walk goes on. Outside the range it is refused, not cut to fit. The range,
  2 to 10 cm long and 2 to 5 cm high, is worked out from the leg and **not measured on the robot**: new parameters
  `step_length_min`, `step_length_max`, `step_height_min` and `step_height_max` in `gait.yaml`, without which `hexapod_gait` does not
  start. `gait/state`, port 5558 and the feed `gait` say the step in use and the range. `GaitState` and `GaitSettings` grew,
  so **the robot and the station have to be updated together**
- **The robot in 3D in the viewer**, moved by the angles commanded to the servos and labelled so. Without a pose it
  rests, with `NO DATA`; an old one says `NOT LIVE`. Drag, wheel and two fingers turn and zoom it. The
  model is the owner's export from Maya, `src/hexapod_viewer/model/Hexy.fbx`, reduced from 299 774 triangles to 132 206
  when it is imported. A file whose bones do not fit the URDF is refused
- **The robot in 3D has its colours and its metal.** The owner's export of 29 December 2026 replaces that of the day before, whose bones
  had the names of other legs, and brings four pictures: base colour, metallic, roughness and normal. They are shown at 2048×2048, and
  the page grew from 12.4 to 14.4 MB (`index.pck` and `index.wasm` after `gzip -9`). A picture that is missing stops the build
- **A studio lights the robot in 3D**, as a trial: an HDRI from Poly Haven, CC0, which the metal reflects and which is not shown itself. The page
  grew by 0.3 MB, to 14.7 MB, compressed.
- **The robot in 3D is no longer dimmed when its pose is not live**, which it seldom is: `NO DATA` and `NOT LIVE` say so in words. It looked
  dark on every screen, whatever lit it
- **A device that cannot reflect the studio lights the robot plainly** instead of showing black metal, and `?gl` at the end of the address of the
  page says below the model which of the two it got
- **`scripts/scrub_fbx_paths.py`** takes the directories of the exporting computer out of an FBX file, and with `--check`, which a git hook runs,
  refuses one that has them. `Hexy.fbx` is without them now, and imports as before
- **Four layouts of the viewer**, in a list at the top: `Robot 3D`, which it now opens with, `Side by side`, `Video`, as it
  was until now, and `Piloting`. Each viewer remembers its own. The commands stay on top in all of them
- **The viewer commands the robot.** A strip in the window arms, stops, also with the space bar,
  chooses the gait and its speed, and slows the servos down. It shows what the robot reports and
  what became of each command, not what was asked. **Anybody on the local network or Tailscale
  can do it, without a password**; `HEXAPOD_GATEWAY_COMMANDS=false`, or `allow_commands`, makes
  the gateway read-only as it was. Arming goes through the same gate as `start`, so it is refused
  while no poses arrive, and no client can send a pose. In the protocol, still version 1:
  a `commands` field in the hello, four commands, one answer to each with a reason from a closed
  list, `goal` reserved. New parameters `command_rate_hz`, `command_rate_total_hz` and
  `answer_timeout_ms`, and `commands_passed` in `/healthz`
- **An arm that was held up on the network can no longer undo a stop.** The bridge hands out tickets on
  `~/arm_ticket` and takes a request over the network on `~/arm_with_ticket` only with one that is still
  good; every stop ends them, and `arm_ticket_ms`, 1000, bounds the rest. The gateway passes them on to
  the viewer as the topic `arm_ticket`, and an `arm` carries the one of the moment it was pressed, so the way
  from the viewer is covered too. New in `hexapod_msgs`: `ArmTicket.msg` and `ArmWithTicket.srv`, so
  **the bridge and the gateway have to be updated together**: a newer gateway refuses to arm with an older
  bridge and still stops, but an older gateway arms a newer bridge without a ticket. `start`, `~/arm`, the
  speed and the angles of the servos are unchanged
- The viewer raises an alarm of its own when the robot has not confirmed a stop after 1.5 s, takes no
  report from before the stop for that, and in
  it the space bar does nothing but stop
- **The layers `Depth` and `IR` of the viewer work.** `Depth` lays the depth in false colour over the
  picture, with a slider for its opacity and the colours with their distances below it; black is no data.
  `IR` shows the infrared picture instead of the colour one, and there `Depth` lies pixel on
  pixel. Over the colour picture it is not aligned, and the window says so. Each is made, sent and
  decoded only while its button is on. New topics `dashboard/depth/compressed` and
  `dashboard/infrared/compressed`; new arguments `depth_near_m` and `depth_far_m` of
  `hexapod.launch.py`, and `infrared_topic`, `infrared_rate_hz`, `depth_jpeg_quality` and
  `infrared_jpeg_quality` of `camera_preview.launch.py`
- In the protocol of the gateway, still version 1: topics marked `optional`, and `watch` and
  `unwatch` to ask for them. They are no commands: a read-only gateway takes them too. The gateway reads such
  a topic only while a client asks for it
- **`HEXAPOD_DEPTH_PRESET`**, `depth_preset` in the launch files: the depth preset of the camera by name,
  `high_density` for one, handed to the camera node at every start. The default leaves the camera as it is, and an
  unknown name ends the launch
- **The camera and the legs have a share of the processor of their own**, `hexapod.slice`, which gets as much as all other containers
  together or as the desktop when all three want more than there is. Inside it the legs come first, weighted by `HEXAPOD_CAMERA_CPU_SHARES` and `HEXAPOD_MOTION_CPU_SHARES`;
  `HEXAPOD_CGROUP_PARENT` names another. On the LattePanda, beside one compilation, the watchdog restarted the camera seven times in
  ten minutes without this and not in fifteen with it, and once more later that night with it, during an image build. With the shares of the legs below those of the camera `motion` refuses to start.
  **The next `docker compose up -d` recreates `motion` and `camera`**: do it with the robot supported and disarmed
- **`HEXAPOD_DEPTH_PROFILE` and `HEXAPOD_COLOR_PROFILE`**, `depth_profile` and `color_profile` in the launch files: size and rate of
  the pictures. The infrared has the profile of the depth, because the camera takes no other. The defaults are what it ran at, and a
  profile the camera does not list ends the launch. The RTSP streams take their rate from the same two, so on two machines
  the station needs them too, and the stream node warns when it takes pictures at another rate than declared
- `scripts/configure-machine.sh` writes `HEXAPOD_IIO_MAJOR` and `COMPOSE_FILE` when it finds the IMU of the camera
  ready to read. Run it again after an update of the kernel
- `hexapod_gait` exports its library, so that the gateway checks gaits and speeds against the
  numbers of the engine
- Research on splats, voxels and paths, in Italian, in
  `docs/research/09-splat-voxel-pathfinding.md` and its annexes: a Gaussian splat from the D455,
  voxels and a mesh for collisions and paths, and commands from the viewer. It records the
  decision to let the gateway write as well as read. Nothing was built or run on the project's
  hardware. Annex `09g` looks for a program that makes the splat grow while the robot walks, and
  proposes one route and one fallback, with a trial for each
- **A viewer of our own**, `src/hexapod_viewer`: a Godot 4.8 project without ROS, as a web page
  that the station serves on port 8090, and as a program for Linux and one for Windows, which
  has not been started yet. It shows the colour picture with its age, dimmed when it is older than
  a second, and over it the lines of text, the obstacles and the horizon; the way walked and the
  feet from above; the gyroscope; a bar for each servo; and the telemetry. What has no source says
  `n/a`, what fell silent `NO DATA`
- `hexapod_gateway`, which hands the topics to that viewer over a WebSocket and serves the
  page, on one port. A slow viewer misses pictures and delays nobody. The protocol is in
  `doc/gateway-protocol.md`. New: `with_gateway` in `hexapod.launch.py`, on in the `dashboard`
  service, `HEXAPOD_GATEWAY_PORT`, `HEXAPOD_GATEWAY_ADDRESS` and `HEXAPOD_GATEWAY_HOSTS`, the
  names a browser may open the page by; under any other name it gets `403`. The parameters
  `feed_rate_hz` and `track_rate_hz` limit the topics that come faster than anybody can look
- `scripts/check-godot-release.sh`, `scripts/check-viewer.sh` and `scripts/export-viewer.sh`:
  whether there is a newer stable Godot, whether the viewer works with the pinned one, and the
  two programs
- `hexapod_msgs/msg/DashboardObstacles`: the cells of the depth preview with something near
  in them, as parallel arrays in pixels and metres. Empty arrays are what clears a viewer
- `dashboard/status`, in the new message `hexapod_msgs/msg/DashboardStatus`: how long ago
  the dashboard node heard each topic, the rate of `joint_command` and of the camera, and
  the size of the picture. The ages are staleness, not the latency of the network
- `dashboard/joint_degrees`: the eighteen joints as they were commanded, in degrees, 90 at
  rest, before `joint_signs` and not clamped
- The way walked in the dashboard: the frames `gait_odom` and `gait_base`,
  `dashboard/track` and `dashboard/footholds`, from `gait/state`. Counted from the steps,
  not planned and not measured, and joined to no frame of the URDF
- `dashboard/obstacles` from `hexapod_depth_preview_node`: a box and a distance on each
  cell of an 8 by 6 grid of the depth preview where a tenth of the pixels are nearer than
  `obstacle_distance_m`, 0.60 m. Over the depth picture only; not a map, and nothing in
  the robot acts on it
- The overlay shows the size and rate of the camera, and stays over the last picture to say
  `CAMERA SILENT`
- The Foxglove layout gained "Robot heard", the rates of the poses and of the camera, a
  plot of the ages, a "Path" tab with the track and the feet, and the obstacles over the
  depth. Opened in Lichtblick on 27 December 2026 with the robot standing; never in
  Foxglove, and the track was not seen, because nothing walked
- The IMU of the camera in ROS, on a host whose kernel has the HID sensor drivers:
  `HEXAPOD_WITH_IMU=true` with `compose.imu.yaml`, which widens the `camera` service alone,
  and `docker/99-hexapod-realsense-imu.rules` on the host. Off by default, and not for the
  Pi, whose kernel does not show the IMU. Checked as root in a test container; not yet as the
  user of the image through the udev rule. See `doc/vision.md`
- `scripts/configure-machine.sh`, which looks at the machine and writes `.env`: `motion` on a
  Raspberry Pi, `streaming` and `dashboard` on anything else, `camera` wherever a RealSense
  is on USB, and the numbers of the `i2c`, `input` and `video` groups. After it, plain
  `docker compose up -d` starts the right services. On the Pi of the robot it chose
  `motion`, which started with the servos switched off
- Each service of `compose.yaml` is also a profile of its own name, so that
  `COMPOSE_PROFILES` can name services one by one
- `scripts/realsense-viewer.sh`, which runs Intel's RealSense Viewer or any `rs-*` tool out
  of the robot image, with nothing installed on the host
- The udev rules for the camera also hand its raw HID node and its USB device node to the
  group `video`
- A watchdog for the camera, `hexapod_camera_watchdog_node`: when a camera that was
  streaming delivers nothing for `HEXAPOD_CAMERA_WATCHDOG_S` seconds, 15 by default, the
  `camera` service ends and is restarted, which resets the camera. Off, 0, in every launch
  file by default, because it ends everything its launch started. With the camera node
  frozen, the service was back 34 s later
- Light pictures for the dashboard, `camera_preview.launch.py` and `with_preview`:
  `/dashboard/color/compressed` in JPEG, and `/dashboard/depth_preview` from the new
  `hexapod_depth_preview_node`, a quarter of the pixels at 5 Hz and still millimetres: about
  1 MB/s instead of 24. Both read the camera only while somebody reads them
- `HEXAPOD_WITH_INFRARED`, `with_infrared` and `enable_infrared`: the left infrared picture
  of the camera, off by default
- `HEXAPOD_ROS_PEERS` and `HEXAPOD_ROS_DISCOVERY_RANGE`, for a robot and a station on one
  ROS graph. The Pi and the station were joined over wired Ethernet on 27 December 2026
  and exchanged the control topics; no raw picture crossed, and the servos were off
- Tests of `hexapod_perception` that need no camera, in `test_stream`
- Four tests of the URDF: one tree, an axis and limits on every revolute joint, every
  material defined once, and a Fixed Frame of RViz that is in TF
- Vision notes: the D455 measured on a LattePanda 3 Delta, and the IMU on a PC
- `hexapod_dashboard`: the robot in Foxglove. `joint_states` under the names of the URDF, so
  the model moves with the pose asked of the servos; an overlay for the picture of the camera
  with the heading, the gait, the sticks and whether the robot may move; and a bridge on port
  8765 that a viewer can read and cannot write to. It is the `dashboard` service, in the
  `station` profile. The layout is `tools/foxglove/hexy.json`. See `doc/dashboard.md`
- `hexapod_convert`, a command-line tool that will convert the description of the robot
  between URDF, USD and FBX. `inertia` derives the mass, centre of mass and inertia of every
  link from its meshes, and `usd` writes the URDF as one USD text file with the UsdPhysics
  schema, for a walking robot or one on a stand. See `doc/convert.md`
- `assimp` and `pugixml` in `vcpkg.json`, with `kubazip` held at 0.3.16: the archive of the
  0.3.14 in the baseline no longer matches its hash
- `hexapod_gait`, the walking cycle in ROS, with three gaits: tripod, ripple and wave. L3
  pressed in goes to the next one, and so does **Gait** in the Maya panel. See `doc/gait.md`
- The walk goes out on ZeroMQ port 5558, and a change of gait or speed arrives on 5559
- The joypad sends L3 and R3 pressed in, in `joypad/state` and on port 5557. They were the
  only two buttons missing
- The Maya rig walks: L3 walks and turns, Square and Circle walk sideways. The walk moves
  `Base_main_secondary_ctrl`, and the panel shows how far the robot is from its start. The
  arrows now move the body, as L3 did
- L1 and R1 now turn the Maya rig, and R3 left and right tilts it sideways: they were the
  other way round
- **Rig speed** in the Maya panel: how fast the joypad moves the rig, from 5% to 200%. 100% is
  3 times as fast as before
- How far a stick leans now multiplies the speed of the Maya rig along a curve: almost 0
  just past the dead zone, 1 at full lean. `stick_curve` in `link_config.json` sets it
- Vision notes: what the D455 delivers on the robot, which detectors a Pi 4 can run, and
  the plan for object detection, visual SLAM and Gaussian splatting
- Vision notes: how to update the firmware of the D455, now at 5.17.3.10, and why its IMU is
  not published yet
- Maya panel in `tools/maya`, which moves the rig with the joypad and sends the pose of
  the rig to the bridge, with simulators to try it without the robot
- The Maya panel shows the joint angles of the rig before anything is sent
- Optional `link_local.json`, which gives the Maya panel the addresses of a workstation
- Joypad state published as JSON on ZeroMQ port 5557, for the Maya rig to follow,
  with the `JoypadState` message and the `joypad_endpoint` parameter
- Arming: the robot moves only after `start` on the joypad or the `~/arm` service, and
  `playstation`, `~/stop`, silent poses or a restarted node stop it until it is armed again
- Speed limit for every joint, `max_joint_speed_deg_s`: the robot approaches a pose
  instead of jumping to it
- Update speed that can be tuned: `stream_write_interval_ms` on the robot,
  `write_interval_ms` in the ZeroMQ message, and **Robot update interval** in the Maya
  panel. The robot keeps a floor of its own, `min_write_interval_ms`
- `calibrate_mapping.py`, which measures on the robot the mapping the Maya panel needs
- `tools/servo_bench`, which runs the real nodes against two simulated servo boards
- What is known about the HXT12K servos, and a bench procedure, in `doc/servos.md`
- `hexapod_bridge`, which drives the joints from Maya or Blender over ZeroMQ
- Intel RealSense D455 support in `hexapod_perception`, with a permission check
- Camera streaming over RTSP, HLS and WebRTC, with depth shown as a heatmap
- `hexapod_model`, the forward and inverse kinematics of the six legs, configured in
  `legs.lua`. Nothing connects it to the servos yet
- RViz configuration, and a browser desktop in the dev container to run it without a
  GPU
- Container image and `compose.yaml` for the robot, and a `dry` profile that needs
  no hardware
- Switches to start without the servos, joypad, bridge or walking cycle
- Setup script for the Raspberry Pi 4B and 5
- Tests that run without the robot, git hooks, and clang-tidy during the build
- Constitution in `CLAUDE.md`, and the `TODO.md`, `SECURITY.md`, `CHANGELOG.md` and
  `STATUS.md` project files

### Changed

- **The Maya panel no longer switches Rig → robot off when a joint of the rig goes further than its servo can.** It
  [sends the last pose in range again](tools/maya/README.md#when-the-rig-goes-further-than-a-servo-can), so the robot
  holds still, names the joint in the box and marks it red in the table, and resumes by itself. No angle is clamped.
  Before, the robot fell back to the walk half a second later and the 3D robot snapped to it. Every other failure
  still switches off. **The panel needs its new files. Not tried in Maya**

- **One button in the viewer arms or stops**, in the place of `STOP` and `Arm`. It says `START`, in blue (the owner's word, as the button of the joypad that does the same; it was `ARM` for a few hours), only when the robot has said for a second that it is
  stopped, and `STOP`, in red, otherwise, also when nobody knows. A press does what the button said when it began. The space bar stops as before.
  Once an arm went out it says `STOP`, so that the next tap stops. A cancelled touch, or a window that loses the keyboard, does not arm. A second finger stops while the first rests on the page, also with a list open. The station needs a new image.
  **Tried in Chromium with made-up touches, not with a finger or in Safari**
- **The robot walks on while the length of its step changes**, and follows the `step` slider while it is dragged. Before, the base stopped for each new
  length until every foot was down, so a drag kept the robot nearly standing. Now each foot takes the newest length when it lifts, a foot in the air
  lands where it was going, and the speed follows gradually. **This changes what the real robot does when it walks**: it no longer
  stops for a new length, and until each leg has lifted again its feet stand less evenly. **Not tried on the robot, with servos or in Maya.** No message
  changed its fields; `step_length` in `gait/state` is now that of the next foot that lifts, so a change shows at once. The robot needs a new image
- The udev rule of the camera, `docker/99-hexapod-realsense-imu.rules`, also keeps it out of USB autosuspend
  (`power/control` `on`). **A trial**: the IMU stopped twice on the Pi and autosuspend is a suspect, not a proven
  cause. Install the file again on a host that has the old one
- `joint_signs` moved from `config/dashboard.yaml` of `hexapod_dashboard` to `config/joints.yaml` of `hexapod_model`, with the table of motors and
  joints: a walk is commanded and shown by the same. `hexapod_dashboard` needs `hexapod_model` to build
- The image compiles one package and two files at a time, so that a build no longer starves the
  robot software beside it. `COLCON_WORKERS` and `MAKE_JOBS` ask for more
- The colour preview is JPEG of quality 80 and no longer 95, the default of the plugin: 60 kB
  instead of 144 kB for a picture of a dark scene. `color_jpeg_quality` of
  `camera_preview.launch.py` sets it
- `dashboard/hud` is a `std_msgs/msg/String`: the lines of text, from the top down, with a
  line break between two. The reticle, the heading and the sticks are no longer drawn by the
  node: a viewer has `gait/state` and `joypad/state` for them. It goes out without a camera
  too, and says `CAMERA SILENT`; it used to wait for the first `camera_info`
- `dashboard/obstacles` is a `hexapod_msgs/msg/DashboardObstacles` and no longer a drawing
- The health check of the `dashboard` service looks for its four programs, each running for
  ten seconds or more, instead of the port of the bridge
- **With the IMU on, the camera watchdog watches the gyroscope too.** On 30 December 2026 the IMU stopped on the Pi, the pictures
  went on, and nothing restarted the camera. A gyroscope that was sending and is silent for `HEXAPOD_CAMERA_WATCHDOG_S`
  seconds now ends the `camera` service, pictures included, so that it is restarted; the log names the topic. New parameter `imu_topics` of the
  node. An IMU that is off or never came up ends nothing. Not tried with a camera
- **The camera watchdog watches the colour stream as well as the depth.** Its parameter
  `topic` became `topics`, a list, and each stream is watched by itself. On 27 December
  2026 the colour stopped a quarter of an hour before the depth, and the watchdog on the
  depth alone said nothing until then. On the new image it logged that it watches both
  and that each is delivering; a colour stream stopping alone has not been provoked
- The eighteen bars of the Foxglove layout, and its plot by index, read
  `dashboard/joint_degrees` instead of working the angle out of `joint_states` in the
  viewer, which only Foxglove could do and which was right only for a sign of +1
- The model panel of the layout draws its axes small and without labels, and hides the
  frames of the camera and of the gait: in Lichtblick the model was buried under 31 axis
  triads the size of the robot
- **The right stick is reversed on both axes.** `joypad/thumbstick` and `joypad/state`
  carried R3 with the opposite sign on x and on y; the joypad node now turns both. Whatever
  follows R3 moves the other way from before: in the Maya panel it tilts the body. The
  left stick is unchanged. Why only R3 read reversed was not found: both sticks go through
  the same code.
- **Breaking:** `compose.yaml` is split by area and by machine. The one service `hexapod`
  became four, in two profiles: `motion` and `camera` in `robot`, `streaming` and
  `dashboard` in `station`. Without a profile nothing starts; `COMPOSE_PROFILES=robot` in
  `.env` restores plain `docker compose up -d`. The containers are `hexapod-motion`,
  `hexapod-camera`, `hexapod-streaming` and `hexapod-dashboard`. See `doc/docker.md`
- **Breaking:** `HEXAPOD_WITH_CAMERA`, `HEXAPOD_WITH_STREAMING` and `HEXAPOD_WITH_DASHBOARD`
  are gone: starting the service is the switch
- **Breaking:** the four services use the network and the IPC namespace of their host, and
  no port is mapped. `HEXAPOD_RTSP_PORT`, `HEXAPOD_HLS_PORT` and `HEXAPOD_WEBRTC_PORT` are
  gone, and those ports are fixed by `mediamtx.yml`. The four ZeroMQ port variables now
  set the port the bridge binds, so an address in front of the number no longer works.
  See `SECURITY.md`
- **The camera no longer aligns depth to colour unless asked**: `align_depth` and
  `HEXAPOD_WITH_ALIGNED_DEPTH`, off by default. `/d455/aligned_depth_to_color` was always
  published before
- The streaming node is C++: `hexapod_stream_node` replaces `stream_topic.py`, with the same
  command line, environment variables and ffmpeg command. The image no longer names
  `python3-numpy` and `python3-opencv`. Each instance is named after its path,
  `stream_color` and `stream_depth`, where the script called them all `stream_topic`. On
  the LattePanda it takes 3.8 % of a core for colour and 6.2 % for depth, where the script
  took 10.2 % and 58.3 %
- The Foxglove layout is rebuilt after the approved mockup: tabs for the camera, the state
  and the joints, the light pictures, and eighteen bars for the angles. Not yet opened in
  Foxglove
- The health check of `motion` opens the joypad socket of the bridge instead of running
  `ros2 topic list`: 0.02 s of CPU a probe instead of 7.6 s, and every 30 s instead of 60.
  `streaming` and `dashboard` look for a listening socket on their port in `/proc/net/tcp`
  instead of connecting: the Foxglove bridge logged an error, and MediaMTX two lines, for
  every probe. `camera` has the watchdog instead
- The walk is half as fast and its steps are longer: 10 cm in 0.33 s instead of 8 cm in
  0.13 s. At full speed ripple does 15 cm/s, tripod 20 and wave 6. A node started without a
  `gait` setting now walks in ripple, as `gait.yaml` already asked
- In the Maya panel R2 and L2 raise the body by up to 5 cm and lower it by up to 6, instead of
  2 cm each way. Lowered fully, 3 cm stay between the body and the ground
- The Maya rig follows the walk of the Raspberry Pi instead of making its own, so it needs
  the new image of the robot to walk. The walk starts with ripple. At
  full speed ripple does 30 cm/s, tripod 40 and wave 12, instead of 6; **Rig speed** can double it.
  The arrows move the body at 12 cm/s instead of 4
- The walk starts, stops and turns back gradually
- **Breaking:** the workspace runs on ROS 2 (Jazzy) instead of ROS 1 Noetic
- **Breaking:** the generic `joy` node replaces the ROS 1 `ps3joy` driver
- **Breaking:** the servo node no longer goes to rest when it starts. Its outputs stay
  off until the robot is armed, so it needs the bridge
- **Breaking:** using the joypad no longer freezes the stream. `override_timeout_ms`,
  `thumbstick_deadzone`, `write_rate_hz` and their variables are gone; `stream_timeout_ms`
  is new
- `settle_time_ms` is the pace of the move to rest only
- The servo node validates its configuration and stops with an error instead of
  continuing on a guess
- vcpkg is the first source of the C++ dependencies, with their versions pinned
- LuaJIT runs the Lua scripts when it is installed, so they must stay Lua 5.1
- `compose.yaml` moved to the root of the workspace

### Fixed

- **The feet of the 3D robot no longer slide after a gap in the messages**, as on a phone or over Tailscale: up to 14 cm before, under 4 mm now, with gaps of
  up to 1 s. The robot stands still in the gap, and then is further on at once. When messages are missing for 0.3 s the panel says `place: NO DATA` and, over
  the robot, `NOT LIVE`, which stays for 1 s at least: the owner's decision of 31 December 2026. The camera eases
  after it over up to 25 cm. The station
  needs a new image, the robot nothing. **Tried with gaps cut into recordings, not on a phone**

- **Reloading the Maya panel left the old sender of the poses loaded.** `reload_panel.py` forgot
  the modules of the panel but not `hexapod_pose_sender`, so after an update the new panel called
  the sender Maya had loaded first: `send() got an unexpected keyword argument 'worked_out'`, and
  no pose left Maya until it was restarted. It forgets that one too now, and `test_reload_panel.py`
  holds the list against what the panel imports.

- The viewer says what became of an arm also when a slider is dragged meanwhile: the change of the walk took its place
- Another gateway chosen in the viewer no longer gets the reset or a waiting change of the robot before, when it answers at once
- The viewer no longer says for a second after each connection that the robot does not say what it started with
- **Making the steps slower in the middle of a walk no longer throws a foot that is in the air.** From speed 1 to 0.5 it went 7 cm from its
  rest, at 0.05 metres. The Maya rig followed that, and the robot that follows the walk had no pose and could stop
- **Raw pictures cross from the Pi to the station.** With `HEXAPOD_ROS_PEERS` alone Fast DDS sent every topic
  through Tailscale as well as over the cable, and the parts lost there filled the memory in which the
  kernel puts datagrams together, so that no picture arrived by either. `scripts/configure-machine.sh`
  now adds `compose.peers.yaml`, which keeps ROS on the wired interface with the profile
  `docker/fastdds-peers.xml`, and `scripts/check-ros-link.sh` checks it. **Run the first on both machines, then
  `docker compose up -d`.** No image has to be built, and a machine alone is unchanged
- A `camera_info` that gave a picture of size zero ended the dashboard node. It is logged
  and ignored
- Six files of `hexapod_perception` had been committed without passing clang-format, and
  four words without cspell: `pre-commit run --all-files` sees tracked files only, and
  they were untracked when it ran
- A stream whose RTSP address carried a query with a slash in it, `...?user=a/b`, named
  its node after the query, `stream_b`. Found by the tests before any release
- The findings of clang-tidy in `hexapod_perception`: named constants in place of magic
  numbers, a `nodiscard` that was ignored, a method that could be `const`
- RViz and Foxglove took `root_jnt` as their fixed frame, which is not in TF:
  `robot_state_publisher` sends no transform for a floating joint. Both use `body_jnt` now.
  `doc/simulation.md` and `doc/dashboard.md` said such joints were treated as fixed
- The camera started no stream at all on a PC: where the kernel shows the IMU, the camera
  node opened it unasked, was refused, and gave up colour and depth with it. The launch file
  now names the gyroscope and the accelerometer as off unless `enable_imu:=true`
- A foot no longer drags as it lands or lifts: it was about 16 mm in every step of the Maya rig
- Left and Right of the arrows were swapped in every joypad message, so the arrows moved the
  Maya rig the wrong way sideways. `joypad/button` also swapped L3 with R3 and L2 with R2
- The README said that the robot must run Ubuntu. Raspberry Pi OS Bookworm works too, in
  the container, and the README now says how
- Build without vcpkg: the fetched cppzmq header is on the include path
- Container access to the I²C, input and video devices of the host
- Container health check, including on a loaded Raspberry Pi
- Delay before the servo node restarts after an I²C failure
- L3 moved the Maya rig the wrong way round, on both axes
- The Maya panel offered the invented test mapping for the real robot, and then refused it.
  It now picks the mapping from the robot address
- `hexapod_joypad.launch.py` waits before restarting the servo node, as the other launch
  files do
- Camera profile names that did not exist

### Known issues

- On 27 December 2026 the D455 reported `Incomplete video frame detected` twice and then
  delivered no picture for about 49 minutes, with its node still running. It stalled again
  that afternoon, the colour stream first, with the processor no longer throttled. The
  cause is not established. The watchdog restarts the camera; it does not explain the
  stall. See `doc/vision.md`
- The layout was opened in Lichtblick and never in Foxglove. What was corrected after the
  last look was seen in a variant, not in the file as it stands. A walking robot was never
  seen in the Path tab. The layout has since been removed
- Lichtblick raised one alert with `/dashboard/footholds`: `Definition of schema
  'visualization_msgs/Marker' has changed during the server's runtime`. The markers still
  drew. The cause is not found, and whether Foxglove says the same is not known
- **Raw pictures do not pass between the two machines as they are wired:** the Ethernet
  of the Pi comes up at 100 Mbit/s and the raw colour is 221 Mbit/s; 6.2 Hz of 30
  arrived. See `doc/docker.md`.
- Two machines on one ROS graph have exchanged the control topics only: Wi-Fi and servos
  on are not tested. DDS has no authentication, so with
  the peers set a machine that can reach the robot can publish `joint_command` and
  `motion_enabled`

## Before the changelog

The ROS 1 version, from 2021 to 2023, is only in the git history.

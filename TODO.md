# To do

Outstanding work, most important first within each section. Tick an item in the
change that completes it, and remove it once that change is in the
[changelog](CHANGELOG.md). The state at a glance is in [STATUS.md](STATUS.md).

## Converting the description: URDF, USD, FBX

`hexapod_convert` derives the masses of the URDF from its meshes. See
[doc/convert.md](doc/convert.md).

- [ ] **Weigh the robot**, and one coxa bracket. Aluminium structure and eighteen servos
      already come to 2.03 kg, above the 1.9 kg estimated for everything. Then set
      `total.mass_kg` and `total.measured` in `src/hexapod_convert/config/hexy_mass.json` and
      run `hexapod_convert inertia` again
- [ ] Close the two holes in `L_coxa_shape.dae` and `R_coxa_shape.dae`, then set
      `open_edges_allowed` back to 0
- [ ] Build the dev image with `assimp` and `pugixml` from `vcpkg.json`: the robot image was
      built with them on 26 December 2026, the running dev container still uses the system
      libraries
- [ ] Drop the `kubazip` override from `vcpkg.json` at the next change of the baseline in
      `vcpkg-configuration.json`, see `doc/convert.md`
- [x] URDF to USD text, with the UsdPhysics schema
- [ ] Load the USD file in a simulator: it was read back with OpenUSD, and by no physics engine
- [ ] Carry the normals of the meshes into USD: without them a renderer shades them flat
- [ ] USD text back to URDF
- [ ] FBX in through `ufbx`, with the rules file that turns the Maya rig into links
- [ ] FBX out, then open the result in Maya and read the user properties back
- [ ] The URDF still has seven `floating` joints, an artefact of the Phobos export, and six
      foot links hanging from `root_jnt`: decide what they should be — fixed, or the feet as
      children of the tibiae — before any simulator loads it. `robot_state_publisher` sends no
      transform for them, and `hexapod_convert usd` finds the marker links by their floating
      joints, so the two change together

Found by the audit of the URDF on 27 December 2026, reported and not changed:

- [ ] `root_jnt` and the six foot links carry placeholder inertials: 1 g and 1e-3 kg·m²
- [ ] The velocity limit of every joint is 3e-05 rad/s. It needs the measured speed of the
      servo; the effort, 1.274 N·m, is not measured either
- [ ] The tibia collides as its visual mesh of 12 236 triangles: give it a simple shape. The
      six `*_tibia_shape.00N.dae` are identical copies of the visuals, about 5 MB, and the
      foot has no collision shape
- [ ] Links and joints share their names. That is legal in URDF; whether Gazebo and SDF
      accept it is not verified
- [ ] Take `doc/images/sim-rviz.png` again: it shows the model as RViz drew it with the wrong
      Fixed Frame, and RViz was not opened after the correction

## Autonomy research: what the owner supplied, and what is still open

The research is in `docs/research/`. The owner answered on 26 December 2026, on the decision
page `docs/research/decisioni/index.html`; the sections of the research still state their
conclusion for each plausible case and are not rewritten for these answers yet.

| Asked | Answer |
|---|---|
| Mass | 1.8 kg |
| Body, length × width × height | 20 × 15 × 5.4 cm |
| Stairs | rise 16 cm, going 16 cm |
| Camera | 20 cm above the ground |
| Battery | LiPo, 2 cells, 7.4 V, 8000 mAh, 30C |
| Remote graphics card | RTX 2080 Super, on Linux |
| Network | Wi-Fi 5; robot and host talk through Tailscale |
| LattePanda | a 3 Delta is owned |
| Budget for servos | none given |
| Commercial use | none, a personal project |
| Where the true geometry lives | Maya |
| Browser and tablet for the dashboard | a requirement |

| Decision | Chosen | The owner's note |
|---|---|---|
| How far to go | the stairs of the house, 16 to 19 cm | the robot may lean, raise its body and push on the back legs to reach the step |
| Servos | the HXT12K stay | |
| On-board computer | the Pi 4 stays | nodes may be split, with part of the work on the LattePanda or on the machine with the RTX 2080 Super |
| Microcontroller, contacts, external IMU | none, the camera alone | the IMU is the one in the D455 |
| ROS 2 | Jazzy at both ends | |
| Learned locomotion | Isaac Lab 3.1 on Newton | check that it is feasible, keep `hexapod_gait` if not, and try mjlab too |
| Decision layer | not decided | skipped for now, or find open-source alternatives |
| Dashboard | a Godot application, decided on 27 December 2026 | it replaces the viewer used until then |
| Single source of the description | URDF from xacro, USD derived | not sure yet |
| Tilt of the camera | decided with two recordings | |
| Documents in the repository | committed, with `docs/research` left out of the spell check | |

- [x] Mass and size, stairs, servos, battery, on-board computer, graphics card, network,
      ROS 2, commercial use, browser and tablet, where the geometry lives
- [ ] **Whether the 1.8 kg was weighed.** The mass derived from the meshes is 2.03 kg and the
      URDF was scaled to 1.9 kg as an estimate. If 1.8 kg is a weighing, set `total.mass_kg`
      and `total.measured` in `src/hexapod_convert/config/hexy_mass.json` and run
      `hexapod_convert inertia` again
- [ ] **Still not given**: the RAM of the LattePanda, whether the machine with the graphics
      card is always on, the running time expected from the battery, and whether paid cloud
      services are accepted
- [ ] **Tilt of the camera**: make the two recordings and choose
- [ ] **Decision layer**: choose one, or the open-source alternative
- [ ] Bring the research up to date with these answers: a rise of 16 cm against a leg of about
      226 mm, with the Pi 4, the HXT12K and no contact sensor

Already found in the repository, so not asked: the servos and how they are driven, the
lengths of the leg segments, the Pi 4 with 8 GB that the robot runs on today, and the
state of the IMU.

## Dashboard

The viewer is a Godot project, `src/hexapod_viewer`, that reads the robot through
`hexapod_gateway`. It looks like the mockup, and every panel with a source has its data: see
[the dashboard](doc/dashboard.md#what-the-window-shows).

- [x] The gateway, and the viewer as a web page, a Linux and a Windows program
- [x] A bar for each servo, the gyroscope, the telemetry, the walk from above, and the obstacles
      and the horizon over the picture
- [x] The robot in 3D, moved by the commanded angles, and four layouts to choose from
- [x] The feet of the 3D robot do not slide after a gap in the messages, up to 1000 ms of either feed or both: see [the place of the robot](doc/dashboard.md#the-robot-in-3d)
- [ ] Look at the 3D robot on a real phone over Tailscale while the robot walks: it should stand still in a gap, say `place: NO DATA` and `NOT LIVE` about 0.4 s after the last message, the second for 1 s at least, and then be further on at
      once. Tried only with gaps cut into recordings. At a speed of the walk near 2 a tripod step repeats within the messages that are searched, so a place one cycle old is possible: not tried
- [x] Take the new export of the model, of 29 December 2026, with its four pictures: see
      [the model](doc/dashboard.md#the-model-and-its-pictures)
- [ ] Remove the code for a faulty export, `FAULTS` in `robot_model.gd` with `_hang()` in `robot_view.gd`, or decide to
      keep it for the next one: the table is empty since 29 December 2026
- [x] Look at the robot in 3D in a browser: seen on 29 December 2026 in Firefox 154 on Linux with
      software WebGL 2, from 1920×1080 down to 480 wide, with the four layouts, `Depth` and `IR`
- [x] See the robot in 3D on the owner's iPhone (Safari) and Windows workstation (Opera) after the dimming went: he found it
      dark there on 29 December 2026, and on 30 December 2026 saw it bright "in all browsers", with `NO DATA` over it
- [ ] Have the owner read the line that `?gl` adds on his iPhone and in Opera: whether the studio is reflected there or
      the plain light took its place is not known
- [ ] Look at it in Chrome and Edge on Windows, and by touch on a phone: neither was tried
- [ ] Tell an open tab that the page changed: a tab left open keeps the old page after a new
      image, as an iPhone did. A build identifier in the hello of the gateway, and a line
      "new version, reload" in the viewer
- [ ] Make `Depth` and `IR` when off look different from a button that cannot be pressed
- [ ] Below 1100 pixels of width the video goes under the robot and `Depth` needs scrolling:
      decide what a narrow window shows first
- [ ] With `Depth` on and a slow renderer the web page logged "Buffer payload full! Dropping
      data" 208 times: find whether pictures are lost there, and size the inbound buffer of
      the WebSocket or ask for fewer
- [ ] Look at the model while the robot is sent poses, and compare the way each joint turns: `joint_signs`
      are unmeasured, and the model has the same unknown
- [ ] An idea: a second, transparent robot for a pose worked out by inverse kinematics, marked as a preview, to
      see where a step would go before anybody arms
- [x] The `Depth` layer, coloured, over the colour or the infrared picture, and the `IR` layer: each
      made and sent only while a viewer asks for it
- [x] Lay the depth and the obstacles exactly over the colour picture, on the station, out of the calibration
      the camera publishes
- [x] Lay the infrared picture over the colour picture too, by the places of the depth
- [ ] The holes in it: 40 % of the pixels in one room, a table top close by among them. A depth preset that resolves
      more would close some. Colour from the left imager itself, which needs no alignment
      (`enable_infra` with `infra_format` RGB8 of the camera node), was never tried
- [ ] `enable_sync` of the camera node: whether it is needed for one stamp on depth and infrared if the profiles or the
      camera change. Without it all 587 in 20 s had one
- [ ] Look at that with the live camera, near the edges most of all: on recorded pictures the distortion of
      the colour lens fitted best at a little over half its strength, see
      `doc/vision.md`. Measure the preview node in the running service
- [x] See `HEXAPOD_DEPTH_PRESET` take effect: `depth_module.visual_preset` read 4 after a start with
      `high_density`
- [ ] Compare the share of pixels with a depth with and without the preset, the camera unmoved
- [ ] Tilt the camera by hand, look at roll, pitch and the horizon, and take "unconfirmed" out of
      the window. With the real IMU on and the camera at rest they were seen on 28 December
      2026: roll +2.3°, pitch +0.9°
- [ ] The accelerometer of the D455 reads 19 m/s² instead of 9.4 after some starts, on the
      LattePanda too, not only on the Pi: find out why, or restart the camera when it does
- [ ] Say in the window why the `Gyroscope` layer is off when the accelerometer is out of scale, instead of
      only disabling the button
- [ ] Find where pictures are lost between the camera and a viewer: the camera gave 29 to 30 a second and
      the gateway delivered 18 to 21, on a quiet machine, on 29 December 2026
- [ ] Look at the servo bars while the robot is sent poses
- [ ] Record how the camera sits on the body, so that roll and pitch are those of the robot
- [x] The sticks and buttons of the joypad in the window: in the guide behind `?`
- [x] Show the joypad itself in the guide, each control in its place
- [ ] Let the page of the viewer fit a window 375 or 720 wide: the servo bars make it about 15 pixels wider, which cuts the edge of every
      panel and of the guide
- [ ] Give the guide more height on a phone held sideways: the strip with `STOP` leaves it 160 of 375 pixels
- [ ] Open the guide of the joypad on an iPhone and in Opera, press every button of the real joypad and look at its symbol
- [ ] Publish the name of the joypad on the robot, so that the guide can say which one is read: nothing does today
- [ ] Start the Windows program on the workstation of the owner: it was only ever exported
- [ ] Leave the viewer open for hours: stability and memory were watched for minutes
- [ ] Open the web viewer on a real tablet and phone, and in Firefox and Safari
- [x] An image built on the station starved the camera: colcon now takes one package and two files
      at a time, `COLCON_WORKERS` and `MAKE_JOBS`
- [ ] Limit the libraries of vcpkg in the image build as well, the next time `vcpkg.json` changes
      and that layer is built again anyway
- [x] `joint_states` under the names of the URDF, the status, the rates, the way walked, the
      feet, the obstacles and the lines of text
- [x] Light pictures for a viewer: JPEG colour and a small depth preview
- [x] Remove the old viewer, its bridge and its layout
- [ ] Rebuild the image on both machines and recreate the services: the running ones still
      hold the old bridge and the old types of `dashboard/hud` and `dashboard/obstacles`
- [ ] Look at `dashboard/hud` and `dashboard/obstacles` in their new types on the robot, and
      at the health check of `dashboard` in the service itself
- [ ] **Look at the way walked while the robot walks**: the track and an amber foot were never
      seen, a standing robot has one pose and six feet on the ground
- [x] Try the obstacles with their default of 0.60 m on a real scene: three boxes, at
      0.53 m, 0.52 m and 0.52 m
- [ ] Hold a ruler to an obstacle: the distances were never compared with one
- [ ] **A camera mount in the URDF**, so that TF joins `camera_link` to `body_jnt`. Until
      then a viewer has to leave out the frames of the camera
- [ ] Settle how the axes of the gait sit on the model, then join `gait_base` to the URDF
- [ ] Measure which way each servo turns its joint and set `joint_signs`: all eighteen are
      +1. The model depends on it; `dashboard/joint_degrees` does not
- [x] Measure what the dashboard and its previews cost on one machine: 3.9 MB/s, see
      `doc/dashboard.md`
- [ ] Record a bag in MCAP and play it back

Splats and maps in the viewer:

- [x] **One day: splats.** Done on 1 January 2027 on the workstation, which has an RTX 3080 Laptop
      and an i9-11980HK, not the RTX 2080 Super the limits were written for. GDGS v3.3.0, Raster
      backend, in `gl_compatibility`, on a project of its own with a public courtyard cut to 100k,
      300k and 1M splats: it starts on Godot 4.8; 331, 402 and 441 fps; the sort takes 28, 79 and
      237 ms (editor build; an exported one about 0.72 of that, an estimate). **At 1M the sort
      fails the limit of 100 ms; at 300k it passes.** The Compute backend on Forward+ draws 1M at
      372 fps and sorts on the card. Numbers in `docs/research/09h-gdgs-trial-results.txt`
- [x] **Decision** (owner, 1 January 2027): a program on Forward+ with the Compute backend. For the
      web page it is to be evaluated
- [x] The programs take a splat from a file when started for it, and say what they show. Without one they stay on OpenGL
- [ ] **Look at a splat in the Windows program on the workstation**, by dropping one onto
      `hexapod-viewer-splat.bat`: the owner saw the dark room drawn on 1 January 2027, and no more was judged. Go on with the 100k scene of the trial, which lies on its side, and look at the switch, at
      the robot inside it and at how long `STOP` stands still when 1M are there
- [ ] Look at the robot there with the splat switched off: its light on Forward+ was matched to the
      web page by measurement only
- [ ] Align the splat with the robot: today its origin is where the walk began, and nothing measures
      that. Needs a pose of the robot in the map of the splat
- [x] Make a splat to test with from the D455 itself (owner, 1 January 2027): `tools/splat`, one viewpoint,
      not trained, y down by gravity. See [the page](doc/splat-from-camera.md)
- [ ] **Look at that splat in the Windows program on the workstation**: is it the right way up, not mirrored, are the
      colours right, and are there gaps between the Gaussians? Seen drawn once, dark; the recording with the lights on
      (2 January 2027) is on the workstation and not yet looked at.
      **Expect it turned by a quarter**: what the camera saw ahead lies to the right of the robot until it turns. That is the alignment nobody has measured, not a fault of the file
- [ ] Say where the splats of a whole room come from, see "Places as Gaussian splats" below
- [ ] Find out why GDGS hangs the Intel UHD graphics, and try a card of AMD. Until then the viewer
      asks for a graphics card of its own
- [ ] Read a splat faster: 2 minutes for 1M on the LattePanda, in GDScript
- [x] Splats in the browser, tried on 1 January 2027 in the owner's Opera and iPhone: a web
      export has WebGL 2 alone, so no Compute; GDGS Raster needs a patch of a few lines and sorts
      on the main thread. At 300k: 9 fps turning and 108 ms a sort in Opera, 0.7 fps and 1.5 s on
      the iPhone, against limits of 20 fps and 33 ms. **No GDGS splats in the web dashboard**;
      see section 11 of `docs/research/09b-streaming-godot.md`
- [x] **Decision** (owner, 1 January 2027): the web dashboard shows a point cloud or a mesh, no
      splats; splats stay in the desktop programs
- [x] Points in a web export, tried on 2 January 2027 in the owner's Opera and iPhone: 9 bytes a
      point, 500k points at 59 fps in Opera (3750x1870) and 60 fps on the iPhone, against a limit of
      30. The page started three times on the iPhone: the owner had reloaded it. So the one way of
      drawing meant for the viewer was not measured there at 500k; see section 12 of
      `docs/research/09b-streaming-godot.md`
- [x] Find out why the trial page started again on the iPhone: the owner reloaded it (said on
      2 January 2027), and nothing was wrong
- [ ] Measure `points_once`, the way the viewer draws, with 500k points on the iPhone before that
      many are promised there
- [x] A point cloud in the viewer, the web page too, from the colour and depth of the camera, as a
      file the gateway serves: see [the page](doc/points-from-camera.md)
- [ ] **Look at the points in the viewer**, in Opera, on the iPhone and in the Windows program: are
      they there, the right way up and not mirrored, are the colours right, does the robot hide
      them and they the robot, does the view stay smooth, and can the line be read on a phone
- [ ] Align the points with the robot, as the splat above: both begin where the walk began, with the floor
      below the grid
- [ ] Correct "RTX 2080 Super" where the workstation is meant, once the owner says which machine
      that was
- [ ] Define tiles (splat, mesh) and their manifest in `doc/gateway-protocol.md`, with recorded
      fixtures
- [ ] Serve them from the gateway, with no way out of their folder, with tests
- [ ] Write in `SECURITY.md`, before serving it, that whoever reaches the port gets a map of
      the home

In the mockup, and nothing publishes the data:

- [ ] **Battery voltage: a sensor on the robot**, published as
      `sensor_msgs/msg/BatteryState`. There is none
- [ ] Planned path: computed by the viewer or by the LattePanda and drawn in the window, see
      "Commands and paths from the client". There is the way walked instead
- [ ] Latency of the link in milliseconds: `dashboard/status` says how stale `gait/state` is,
      which is not the same thing. It needs clocks that agree on the two machines
- [ ] Footholds drawn in the camera picture: it needs the camera mount above

## The log of the robot

- [ ] Deploy it on the station and read one real walk with `tools/robot_log/robot_log.py`: tried with the real nodes on a graph of its own,
      never on the graph of the two machines
- [ ] Look at `topics_found` there: whether a topic is counted that ought not to be, and what the counting costs with the camera of the Pi
- [ ] Decide whether the bridge should say `servos` and the reason of a stop on a topic. Now the reason is read out of its words in `/rosout`
- [ ] Clients that command through port 8090 are only in the log of the container: the gateway must not write to `/rosout`

## Containers and the two machines

The four services and their profiles are in [running in a container](doc/docker.md).

- [x] Split `compose.yaml` by area and by machine: `motion` and `camera` on the robot,
      `streaming` and `dashboard` on the station
- [x] Run the four services on one machine: 4 of 4 on the LattePanda, 27 December 2026
- [x] `scripts/configure-machine.sh`, which looks at the machine and writes `.env`
- [x] Run `scripts/configure-machine.sh` on the Pi: it chose `motion`, 27 December 2026
- [x] Build the image on the Pi and start `motion` there, servos switched off: about
      1 h 15 min from an empty cache, about 25 minutes for the second build with the cache
      warm
- [ ] Run `motion` on the Pi with the servos on, the body supported
- [ ] **Evaluate a compiler cache for the image build** (ccache through a BuildKit cache
      mount). `docker/Dockerfile` copies `src` once and runs one `colcon build`, so any
      change recompiles all thirteen packages: about 22 minutes of C++ on the LattePanda on
      28 December 2026, one package at a time and two jobs so that the camera keeps running.
      Not started, and nothing measured with a cache: measure a cold build, one changed
      `.cc`, one changed `.msg` and no change before deciding
- [ ] **Evaluate leaving the tests out of the service image.** Whether it compiles them
      today has not been checked; the check image of `scripts/check-viewer.sh` must keep
      building and running them
- [ ] Remove the old container `hexapod` from the Pi, which compose reports as an orphan,
      once nobody wants it back
- [x] **Make the two machines exchange topics**: `HEXAPOD_ROS_PEERS` on both, wired
      Ethernet, 27 December 2026. The control topics crossed: `gait/state` of the Pi at
      50 Hz on the station
- [x] Put the camera on the Pi and send raw pictures to the station: 29 December 2026. Of the
      30 a second of the camera the dashboard showed 30 of colour. Read raw beside the dashboard, all three
      at once, 22.6 of colour, 27.0 of depth and 29.9 of infrared arrived, the cable full, see `doc/docker.md`
- [ ] Measure the raw depth with room on the cable: the most seen was 28.3 a second of 30, on a full one
- [x] Make the Ethernet of the Pi come up at 1000 Mbit/s: it does, 29 December 2026
- [ ] Let one copy of a raw picture serve all its readers on the station. Each process takes its own over
      the cable, and the dashboard beside both streams fills it
- [ ] Find why the camera node hung once while starting on the Pi, at 202 % of a core and without a
      picture, 29 December 2026. The watchdog leaves a camera that never streamed alone
- [ ] Pull the cable of the Pi out and put it back with the services up: whether ROS finds
      its interface again was not tried
- [ ] Arm and move the servos with the station on the graph: they were off on the Pi, so
      nothing was armed or moved across the link
- [ ] Try Wi-Fi and Tailscale as the link: only the cable was used. Measure the throughput
      both ways with `iperf3`, with and without the tunnel
- [ ] Let a third machine try to join a graph of static peers, and write down what it can
      do
- [ ] Compressed pictures and `rmw_zenoh` between the two machines, as
      `docs/research/00-sintesi.md` and `01-architettura-calcolo.md` recommend, so that Wi-Fi
      can carry them. The image has only `rmw_fastrtps`
- [ ] Authentication on the ROS graph, with SROS2 or with Zenoh and its access control.
      Today any host that reaches the graph can publish `joint_command`, see
      [SECURITY.md](SECURITY.md)
- [ ] A way to bind the ZeroMQ ports to one address: `HEXAPOD_BRIDGE_PORT=127.0.0.1:5556`
      stopped working with host networking
- [ ] Check that WebRTC plays from another machine now that 8189/UDP is a port of the host
- [ ] Pass `HEXAPOD_STREAM_BITRATE` and `HEXAPOD_STREAM_FPS` into the `streaming` service, or
      take them out of the node: it reads them and compose does not forward them
- [ ] Bring the comment that still says `<pi>` up to date in `config/mediamtx.yml`, and the
      logger still called `stream_topic` in `stream_main.cc`
- [ ] Measure the dashboard and a stream from another machine, over the LAN and through
      Tailscale: every figure so far is from localhost
- [ ] The LattePanda 3 Delta holds its processor at 400 MHz, at 85 to 89 °C and 3.8 W: its
      owner has to inspect the cooling. Every figure measured on it until then is pessimistic

## Maya link

The order of work comes from
[the design](doc/design/2026-12-21-maya-link-pi-side.md). The motion limiter and
the motion gate must be deployed together.

- [x] Publish the joypad state on port 5557
- [ ] Press every button of the real controller once and compare with the table in
      `doc/architecture.md`. The order comes from its driver; nobody has pressed them all.
      Check too that `/joy` goes silent when it disconnects
- [x] `MotionLimiter`, and one motor per timer tick in the servo node
- [x] `MotionGate` in the bridge, with its launch, compose and documentation
      changes
- [x] Rebuild the image of the robot. It runs since 24 December 2026, with the servos
      switched off
- [ ] Loopback test with Maya, servos disabled
- [ ] Choose the controller by name. With a second one plugged in, the joypad node reads
      whichever is number 0 and the other does nothing, without a warning
- [x] Try **Joypad → rig** of the Maya panel in the Maya window
- [ ] Confirm on the real robot which motors are at the end it walks to, **before measuring the mapping**. Every table
      and the walk take +X as ahead and the motors A to be there; nobody has checked it. If they are at the other end, turn
      [the pairing](tools/maya/README.md#which-leg-is-which) by half a turn, never A and C alone
- [ ] Try the panel in Maya with the rig of 29 December 2026: its legs are now found by their place on the body, tests only so
      far. Look that the front left leg of the rig steps with the front left leg of the 3D robot, that ticking either box is not refused, and
      run `integration_test.py`, changed for it and not run. The old scene should work too, and a turned one be refused
- [x] A worked-out mapping, for the 3D robot alone: only while the robot says it has no servo node
- [ ] Try the worked-out mapping in Maya, against the robot with the new image and its servos off
- [ ] In Maya, [bend a tibia past its servo](tools/maya/README.md#when-the-rig-goes-further-than-a-servo-can) while sending:
      the box stays ticked, the joint is named and its cell is red, the 3D robot stands still, and bringing the leg
      back resumes. Tests only so far
- [ ] A rig hovering at the limit of a servo logs a pair of lines at each crossing, and can push the older ones out of
      the panel's 300 lines and its 500 kB log file: group them, if it happens
- [ ] **When there is a battery or a power supply**: measure the sign and the references of the 18 joints for
      `tools/maya/rig_mapping.json`, with `tools/maya/calibrate_mapping.py --from-worked-out` and
      [the checklist](tools/maya/README.md#the-first-time-with-the-servos-on). Until then
      the panel refuses to send to a robot with servos
- [ ] Make `make_mappings.py` refuse to overwrite measured values
- [ ] Find out why Maya once paused sending for 453 ms: the design disarms the robot
      after 500 ms
- [ ] Find out why the bridge stands still for about 300 ms, once, some seconds after a servo node was killed. Seen in
      2 of 17 runs of `bench.py` with the bridge from before the worked-out mapping and in 2 of 17 with the one after. An armed robot stops, which is safe,
      and `bench.py` then fails "the robot is moving before freezing the bridge"
- [ ] Bench test, with the body supported and the power within reach

## Moving one leg at a time

Today the joypad walks the rig and moves its body, but not a single leg. The rig already has what a single
leg needs: `<leg>_ik_tip_ctrl` moves the foot, the `<leg>_fk_*_ctrl` controls turn each
joint, and `<leg>_ik_fk_switch_ctrl` chooses between the two.

Ways to do it, in the suggested order:

- [ ] **Choose the leg in the panel.** A click on its row in the table of angles selects
      its foot control, and the leg is moved with Maya's own tools. The least work
- [ ] **Choose the leg with the joypad.** Two free buttons go through the legs, one
      goes back to the body, and the sticks move the foot of the chosen leg. It needs a
      second layout in `link_config.json`. `Start` and `Playstation` stay reserved
- [ ] **Turn one joint at a time**, with the leg in FK. This is the way to measure the
      signs and references in `rig_mapping.json`

Tests, none of which needs the robot:

- [ ] Choosing a leg moves nothing, and the panel always names the chosen leg
- [ ] Moving a leg changes its three angles and leaves the other fifteen alone, for each
      of the six legs in turn
- [ ] A foot out of reach, or an angle outside 0-180°, stops that move and names the leg
- [ ] Changing leg with a stick held does not make the new leg jump
- [ ] A silent joypad, or a newly opened scene, stops the leg and goes back to the body
- [ ] Moving between IK and FK does not make the leg jump

## Motor response and performance

A pass over the 18 motors takes 18 update intervals, 900 ms at the default of 50 ms. The
interval can be tuned on the robot and from Maya: see
[the update speed](doc/servos.md#the-update-speed). The servos report nothing back: what
they really do can only be measured from outside.

Benchmark first, so that every later change has a number to beat:

- [ ] Agree the targets. Proposal: 20 poses a second, no gap over 250 ms, and an agreed
      longest delay from Maya to the servo
- [x] Time to write one pose, against a simulated board: `tools/servo_bench/bench.py`
- [ ] Delay and jitter from the ZeroMQ message to `joint_command`, and the poses that
      are overtaken before they are written
- [ ] Rate and longest gap from Maya. So far: about 18 poses a second instead of 20,
      with gaps of up to 453 ms
- [ ] Load of the Raspberry Pi, with the camera on and off
- [ ] On the bench: time per I²C write, the speed of one unloaded servo from a video, and
      the current drawn
- [ ] Record the results, with the date and the machine, next to
      [what the kinematic model costs](doc/kinematics-performance.md)

Ways to tune the response, from the safest:

- [x] `MotionLimiter` (above): a speed limit in degrees a second, and one motor per tick
- [ ] Find the end stops of one HXT12K. A database gives 1100-1900 µs, and the robot
      commands 650-2350 µs: see [the servos](doc/servos.md#what-it-means-for-this-robot)
- [ ] Note the maximum current of the power supply in [the servos](doc/servos.md)
- [ ] A lower `stream_write_interval_ms`, one step at a time, with the current measured
      at each step
- [ ] A speed limit for each kind of joint, if coxa, femur and tibia need different ones
- [ ] One I²C transaction for a whole board, using the auto-increment of the PCA9685.
      All its servos then start together, so the power supply must be checked first

The last three change what the servos physically do: bench only, with the body supported.

## Camera and vision

The measurements, the options and the reasons are in [the vision notes](doc/vision.md).

Make the camera dependable first:

- [x] Check the D455 on the robot: 30 Hz for colour and depth on USB 3
- [ ] Find out why the IMU pauses for 2 seconds and sometimes reads double: try the camera
      on another computer, then another cable or a powered hub. See `doc/vision.md`
- [x] Publish the IMU in ROS on the Pi: the HID sensor drivers built as modules by
      `scripts/build-hid-sensor-modules.sh`, 29 December 2026
- [ ] Measure the rates and the readings of the IMU on the Pi through the kernel, and look for
      the double reading and the pauses there
- [ ] Build the HID sensor modules again by itself after an update of the kernel of the Pi
      (DKMS, or a check at the start of the camera): today it is a script run by hand
- [x] The IMU in ROS on a PC, through the kernel: `compose.imu.yaml`, checked as root in a
      test container
- [ ] Install `docker/99-hexapod-realsense-imu.rules` on the LattePanda and check the IMU as
      the unprivileged user of the image: the file passes `udevadm verify` and was never
      installed, which needs `sudo`
- [ ] Open the RealSense Viewer with `scripts/realsense-viewer.sh` and look at the window:
      the process started without an error, and nobody saw its pictures
- [ ] Look for the double reading and the two-second pauses of the IMU on the PC, over as
      many starts as on the Pi
- [ ] **Find why the camera stopped for 49 minutes** on 27 December 2026 after two
      `Incomplete video frame detected`. Starvation of the USB reader on a processor held at
      400 MHz is a hypothesis: repeat it with the cooling repaired, and under load. The
      kernel log shows no disconnect or reset of the camera, so it was not a replug
- [ ] Try the stall and the watchdog on the Pi
- [x] Watch the gyroscope too, while the IMU is on
- [x] Measure the watchdog on the Pi with the IMU on: every sample wakes it, 200 a second, 5.1 % of a core on the LattePanda.
      On the Pi, 30 December 2026, one sample of 15 seconds: 11.3 % of a core
- [ ] **Find why the IMU stopped** on the Pi on 30 December 2026, 4 h 43 min after the start, with the pictures going on, no USB
      event and the HID modules loaded, and again 16 minutes after a restart. The watchdog restarts the camera for it now
      and does not explain it: count how often it does
- [ ] **Judge the trial of USB power management**: since 30 December 2026 the udev rule keeps the camera out of autosuspend
      (`power/control` `on`), a suspect, not a proven cause. Count the restarts of the watchdog over some days; if the IMU
      still stops, the rule did not help and the cause is elsewhere
- [ ] **Test the watchdog on both streams live**: stop the colour stream alone and check
      that the `camera` service is restarted. On the new image it logs that it watches both
      and that each is delivering; no stall has met it yet
- [ ] The stall came back with the processor at 1.5 to 2.2 GHz, the colour stream first,
      after 61 `Incomplete video frame detected` in 46 minutes: look at the cable, the port
      and the power of USB before the processor
- [x] Give the camera and the legs a share of the processor of their own and make its rates a setting: no stall in fifteen
      minutes beside a compilation, against seven in ten without, but one later during an image build
- [ ] Find what still stalls the camera with priority on, as on 29 December 2026 at 01:17 during an image build, and
      why priority helps at all: the time the camera waits for a core hardly changed
- [ ] Watch the camera for a day with the priority on: the stalls that came without a compilation did not come
      in the quiet measurements, so nothing shows yet that they are gone
- [ ] Find where the incomplete depth frames come from, about three a minute, which priority did not reduce: another cable, another
      port, another computer
- [ ] Read `cpu.weight` of `motion` and `camera` on the Pi, and its cgroup driver, before both run there
- [ ] `dashboard` sends 3 to 6 pictures a second beside a compilation: decide whether it should get priority too
- [ ] `RateGate` lets 7.5 of 10 infrared pictures through at 15 Hz, and as few as 2.5 of 5 depth ones at 5 Hz:
      it could keep to a schedule, as `RateLimit` of the gateway does
- [x] Freeze the camera node and check that the watchdog restarts the `camera` service: back
      34 s after the freeze
- [x] Try librealsense 2.59.2 against the camera: node up, colour at 30 Hz
- [ ] Measure depth, infrared and the IMU again with librealsense 2.59.2
- [x] Try `HEXAPOD_WITH_INFRARED=true` against the camera: 30.0 pictures a second
- [ ] Watch for `get_dev_capabilities: Cannot open '/dev/video1'` at a restart: seen once,
      and the node came up regardless
- [ ] Correct the two check scripts: they report no camera when there is one, and the one
      for the host stops the running camera
- [ ] Bring the camera node back on its own when the camera is lost. The watchdog now ends
      the `camera` service when pictures stop, so that it is restarted; that it does so for a
      camera taken away by `rs-enumerate-devices` is not checked
- [ ] Warn when the camera is on a USB 2 link, where the 848×480 depth profile at 30 Hz
      does not exist
- [x] Update the camera firmware from 5.13.0.50 to 5.17.3.10
- [ ] See whether the `Left MIPI error` comes back on the new firmware
- [ ] Check the depth against a measured distance
- [ ] Remove `dtoverlay=w1-gpio` from `/boot/firmware/config.txt` if nothing uses 1-Wire.
      It finds devices that do not exist, and its kernel thread was seen using 8 to 60 % of
      a core

People and objects, in a ROS node on the Pi:

- [ ] Agree what the robot does with a detection, then the labels it needs
- [ ] Detection node with EfficientDet-Lite0 on LiteRT, 5 times a second, off by default
- [ ] Distance of each object from the aligned depth, published as `Detection3DArray`
- [ ] Tracking, so that one person keeps one identifier
- [ ] Tests on recorded pictures, without the camera
- [ ] Load of the Pi with detection, streaming and servos together
- [ ] Pose with `mediapipe` 0.10.18 in its own container, for gestures or following. Do not
      update it on a Pi 4: 1.5.0 does not start there
- [ ] Optional: Frigate on another machine for recording and alerts

Visual SLAM:

- [ ] Record colour, aligned depth and IMU while the robot walks
- [ ] RTAB-Map on the recording, on a workstation: does tracking survive the gait?
- [ ] RTAB-Map on the Pi 4, about one map update a second: time, load and temperature
- [ ] Decide from those numbers: on the Pi, on the workstation, or a Pi 5

Voxels from the splat, the owner's decision of 28 December 2026: computed as in
<https://youtu.be/vFnYON7xRqM>, on the streaming of a splat made from the colour and depth of
the D455, to get a mesh for collisions and paths. See
[the research](docs/research/09-splat-voxel-pathfinding.md). Thresholds are proposals:

- [x] **Decision** (owner): the source of the voxels is the splat
- [x] **Decision** (owner): the voxels are computed by a separate program, beside the Godot
      client on its machine, not inside Godot
- [x] **Decision** (owner): the splat grows while the robot moves
- [x] **Research: an online / incremental Gaussian-splat producer from D455 colour + depth.**
      Done on 29 December 2026, nothing run: see
      [the annex](docs/research/09g-produttore-splat-online.md). One ready for ROS 2 exists,
      RGBD-3DGS-SLAM, without loop closure and with at most 60,000 Gaussians. Proposed: poses from
      RTAB-Map and a small mapper of our own on gsplat, in submaps that never change once closed
- [ ] **One day: RTAB-Map and a submap mapper**, on the recording listed below, with a throwaway
      script. RTAB-Map runs on the LattePanda beside the usual services: under 10 Hz of
      odometry, or over 1.5 cores, moves it to the workstation. Drop the route if tracking is
      lost more than once or the loop does not close, a keyframe takes over 1 s (p95), VRAM peaks
      over 6 GB, PSNR is under 20 dB, a distance is off by more than 3%, or over 1% of the
      floor strays by more than one 2 cm voxel
- [ ] In the same trial, compare with no optimisation at all, the Gaussians straight from the
      depth. Drop the optimiser if it gains less than 2 dB and no better floor
- [ ] **One day, the fallback: RGBD-3DGS-SLAM as it is**, on the same recording. Needs Linux or
      WSL2 with Docker and CUDA. Drop it if it does not start in half a day, gives under 2 poses a
      second, strays over 10 cm from the path of RTAB-Map, peaks over 6 GB, reaches its
      60,000 Gaussians before the end of the room, changes over 1% of the solid voxels out of
      sight for 30 s, or fails the same floor test
- [ ] **Decision** (owner): may the workstation run WSL2 or Linux with CUDA? Which Windows is it?
- [ ] **Decision** (owner): a mapper of our own to maintain, or a ready program even if worse?
- [ ] **Decision** (owner): are licences for non-commercial use only (Inria) acceptable, and
      GPL or AGPL for separate programs?
- [ ] **Decision** (owner): does the producer get its keyframes through the gateway, which needs a
      new message, or may it be a ROS 2 node on the workstation, against today's rule?
- [ ] **Decision** (owner): a closed loop moves the map. Does the robot stop while voxels and
      paths are computed again?
- [ ] **One day: the reference tool.** `splat-transform` on one room of known scale at 5 and
      2 cm, on the RTX 2080 Super. Drop it if it does not start, takes over 60 s at 2 cm, or
      writes over 100k triangles or 10 MB a room
- [ ] Load its GLB in Godot 4.8 as collision and bake a navmesh. Drop it if over 1% of the floor
      strays by more than one voxel, the bake passes 2 s or one path in five is wrong
- [ ] Time a full pass at 2 cm on the machine that computes: the baseline of the incremental
      version
- [ ] Try the collision generator of GDGS on the same splat, on a copy of the viewer
- [ ] Score the splat grid against a depth grid of the same room. Drop the splat for planning
      if over 0.5% of the occupied cells at body height read empty, or a 5 cm box cannot be
      told from the floor
- [x] Write `voxel_core` in C++20, without ROS or Godot: density, threshold, carve, mesh, with
      tests on known grids. The full pass, see [doc/voxel.md](doc/voxel.md)
- [x] Run `hexapod_voxelise` on a splat of the depth camera: it takes it, and nobody checked the mesh
- [ ] Run `hexapod_voxelise` on a trained splat of known scale, beside `splat-transform` with the same
      voxels, capsule and seed, and compare the solid voxels and the free space
- [ ] Build it on Windows with MSVC, and time it at 2 cm on the workstation
- [ ] **Settle what a rough floor is.** The carve rests on the highest voxel under the robot, so in a
      made-up room with a rough floor 90% of the floor at 2 cm came out invented, and would be missing
      from the navmesh. To try: count a face as seen if something seen is at most a step, 2 cm,
      behind it
- [ ] Treat cells never observed as blocked: ask the producer for poses, intrinsics, reduced
      depth and a revision
- [x] Mark the faces the carve invents: it closes every hole narrower than the robot. They are the
      mesh `invented` of the `.glb`
- [ ] Keep them out of the navmesh, once the rough floor above is settled
- [ ] The incremental version, needed because the splat grows: tiles with exact subtraction,
      labels and portals, each update tested against a full pass
- [ ] Add a GPU backend only if a measured tile takes over 100 ms on the workstation
- [ ] Keep footholds on a fresh 2.5D elevation map, never on the splat or the mesh

Places as Gaussian splats. `tools/splat` makes one from a camera that stands still; what it lacks is below: poses, so that more
than one viewpoint counts, training on the workstation, and a splat that grows:

- [ ] Record once more with the floor in sight: in the recording of 1 January 2027 the camera looked 6 degrees up from
      a surface 4 cm below it, and the splat has hardly any floor
- [ ] Record one room by hand, on the machine with the camera: colour, lossless depth,
      `camera_info` and tf to MCAP, with boxes of 3, 5 and 10 cm, three known distances, a
      white wall and chair legs
- [ ] **One day: splat.** RTAB-Map and a trainer on the recording, one frame in eight held out.
      Drop the route if tracking is lost more than once or the loop does not close, PSNR is
      under 22 dB, a distance is off by more than 3%, or 1.5 million splats need more than
      7.5 GB or one hour
- [ ] Compare Brush, which uses depth only to initialise, with the metric depth loss of
      LichtFeld Studio. Drop LichtFeld if it does not build in half a day
- [ ] Write the converter from the RTAB-Map export to `transforms.json` and `init.ply`, with tests
- [ ] Add `compressed_depth_image_transport` to the images, or record raw depth for short runs
- [ ] Count dropped frames and measure the depth compression on the recording machine
- [ ] Store each splat with its RTAB-Map database and a manifest (`map_id`, frame, units,
      checksum)
- [ ] Repeat with footage taken while walking, once the robot walks

## Defects and gaps

- [x] Correct the swapped names of the L3, R3, L2, R2, Left and Right buttons, with a test
- [x] Replace the `ament_lint` checks of `hexapod_perception`, which disagreed with the git
      hooks on style: the package no longer declares them
- [x] Give `hexapod_perception` tests of its behaviour: `test_stream`, 58 gtest cases
- [ ] Find why only R3 read reversed on both axes, which fe2fd9e corrected in the joypad
      node: the driver, the controller or the table of axes
- [ ] Move the right stick on the Pi and confirm the correction: `hexapod-motion` runs the
      image that has it, and nobody has moved the stick since
- [x] Run `test_stream` in the image: 39 of 39, after one real defect in `StreamNodeName`
- [x] Run clang-tidy on the new code of `hexapod_perception`: LLVM 18.1.3, outside the dev
      container
- [ ] Run clang-tidy on `hexapod_perception` in the dev container, whose LLVM is 21: the
      run without findings was with LLVM 18.1.3
- [ ] Add `hexapod_model` and `hexapod_convert` to the package list in `CLAUDE.md`, and
      `hexapod_model` to the one in `README.md`
- [ ] Correct the misspelt `vector_magnitute` field in `JoypadThumbstick.msg`. This
      changes the interface, so update every consumer with it

## Tooling

- [ ] Add a CI pipeline that runs the hooks, the build and the tests
- [ ] Install the git hooks on the LattePanda: `.git/hooks` holds none there, and
      pre-commit was run by hand with `pipx run pre-commit`
- [ ] **Stage new files before trusting `pre-commit run --all-files`**: it sees tracked
      files only. Six files of `hexapod_perception` and four words reached a commit
      unchecked that way.
- [ ] Three hooks — `shebang-executable`, `black`, `flake8` — fail on files under
      `docs/research/scratch/`. Correct the files or leave that directory out of the hooks
- [ ] Stop `cz bump` from discarding the handwritten `Unreleased` section of the
      changelog
- [ ] Align the package versions: `hexapod_bridge` is at 0.3.0, the others and
      `.cz.toml` at 0.1.0
- [ ] Enable private vulnerability reporting on GitHub, then update
      [SECURITY.md](SECURITY.md)

## Clean-up

- [x] Remove `src/adafruit`, a duplicate of the drivers in `hexapod_servomotor` that
      is never built
- [ ] Use the same section icons across the README and the other documents

## Walking

The walk reaches `joint_command` without Maya since 30 December 2026, off by default, see
[without Maya](doc/gait.md#without-maya). It was never tried with the servos on.

- [ ] Check on the robot that the `A`, `B` and `C` motors are the front, middle and back
      legs, as `tools/maya/README.md` records
- [x] Map the URDF joint names and angles onto the motor names and the 0-180° range:
      `joint_map.cc` and `config/joints.yaml` of `hexapod_model`, unverified on the robot
- [ ] **Settle the rest of the corner coxae**: the walk stands at 90° everywhere, `homing.lua` rests `coxaA` and `coxaC` at
      45°. If the servos have another zero than the URDF, `JointConvention` needs a reference for each joint beside its sign
- [ ] Give the viewer the pose with `joint_signs` applied, `joint_states` in place of `dashboard/joint_degrees`, so that a measured
      sign is corrected in one place: today `axis_of()` in `robot_model.gd` counts each as +1
- [ ] Look at the walk on the 3D robot in the running services, with `HEXAPOD_WALK_FROM_GAIT=true` and the servos off
- [x] Carry the body moves of the joypad into the walk: R2 and L2, L1 and R1, R3, Select and Triangle
- [ ] **Move the body in Maya and look at the 3D robot**, in the running services and on a phone: the body moves and the feet stand, also while the rig follows a
      walk. Only recorded poses were tried, and a recorded walk that was called one of Maya
- [ ] **Look at each move of the body on the 3D robot**, and beside Maya: which way R3 tilts it was worked out from the axes of the
      rig, and nobody has seen it. Read the rotate order and the pivot of `Body_01_ctrl` in the scene, too
- [x] Let the body follow the tilt of the joypad, with Select
- [ ] **Check which way the tilt of the joypad goes**, by [the two lines](doc/gait.md#the-tilt-of-the-joypad) on the 3D robot with the servos off,
      and whether 0.15 s of filter is calm enough and quick enough in the hand. Its axes were worked out from the kernel and SDL
- [ ] Measure on the joypad whether 3 s without a change, `tilt_still_s`, is long enough for a steady hand, how long the device stays after the radio is lost,
      and **whether it ends on a table**: the noise of the sensor may keep the mode on, and then whoever picks the joypad up moves the robot
- [ ] Let the tilt work with two joypads: it needs to be known which one `joy_node` opened
- [ ] A push of the whole joypad counts as a tilt, since the accelerometer cannot tell them apart. The driver gives no usable gyroscope for the PS3 controller
- [ ] The tilt has no zero offset: a joypad whose sensor is a few degrees off, or a person who holds it so, tilts the body by as much. Take the
      tilt at the press of Select as level, or calibrate
- [x] Let the Maya rig follow the tilt as well: the bridge sends it on port 5557, and Select switches it in the panel as on the robot
- [ ] **The owner's trial of the tilt in Maya, with the real joypad and the rig**, nothing sent to the robot: tick **Joypad → rig**, press Select, and look that
      [the left side up and the far side down](doc/gait.md#the-tilt-of-the-joypad) lean the rig that way, as the 3D robot does; that it goes back at a second press;
      that Triangle recentres; that Maya stays quick meanwhile, since each step of the tilt is one more check of the six legs. Run `integration_test.py`, changed for it and not run
- [x] Carry the arrows into the walk as well, which pushed the body to a side in the Maya panel alone
- [ ] Try the arrows with the real joypad on the 3D robot, and with the servos on only with the body supported
- [ ] **The body pushed while the robot walks: 3 cm stays, and that is walked only on the 3D robot or with the real body supported** (the owner,
      31 December 2026: the first option below). Nothing in the software enforces it; the others stay open for a robot that walks pushed without support. Least distance of the
      centre of the body from the edge of the standing feet, in the worst direction found, in cm; below zero it is outside:

      | Gait | Not pushed | One arrow, 3 cm | Two arrows |
      |---|---|---|---|
      | tripod | 3.1 | 0.4 | -0.8 |
      | ripple | 2.5 | -0.2 | -1.5 |
      | wave | 3.1 | 0.5 | -0.9 |

      This takes the centre of mass to be the centre of the body, the body to be level, and leaves out all dynamics. **Nobody measured the centre of mass.**
      A freeze is no safe state either: with two arrows 8 to 10 of 27 walks froze, in the tripod on three feet. The options:
      1. keep 3 cm, and walk with the body pushed only on the 3D robot or with the real body supported
      2. a smaller limit everywhere, in `gait.yaml` and `link_config.json`. By a straight-line estimate 1 cm leaves about 1.6 cm with one arrow and
         1.2 cm with two, in the ripple
      3. 3 cm standing and less while walking, the body drawn in before the first foot lifts. That departs from "the same as in Maya"
      4. limit the diagonal to a circle, which helps only with two arrows
      5. refuse a push that leaves less than a chosen margin. The centre of mass has to be measured first
- [ ] Make the panel follow the body of the robot, `body_x` to `body_yaw` of `gait/state`, instead of working out its own. It needs
      the six on port 5558, and `frozen_by` beside them: the bridge sends none of the seven, so the panel cannot say why the walk
      of the robot stands still. Until then a change of source is a jump when the two differ
- [ ] **Try a freeze with the servos on and the body supported**: does the robot keep its balance on three feet with the body far out,
      and is it right that the body goes back by itself once everything is let go
- [x] Move the body of the 3D robot by the same fields, and the robot over the ground
- [ ] Look at the 3D robot walking in the running services, on a phone too: is it smooth, and what does drawing it at every picture cost
- [x] Keep the feet in place when the steps get slower in the middle of a walk. A foot in the air was thrown 7 cm from its rest by going from
      speed 1 to 0.5, and metres at 0.05; the pace is now how fast time passes for the walk, so no foot takes another way
- [x] Triangle brings the walk back to its rest pose
- [ ] Try Triangle with the real joypad, in the Maya window too: tests only so far
- [ ] Decide whether a robot that is armed, stands and has lost its joypad should disarm by itself after a while: with the walk as
      a source it stays armed until somebody stops it
- [x] Walking cycle in ROS, with three gaits, which the Maya rig follows
- [ ] Make the robot able to follow the walk. At 100% the joints turn at up to about 500°/s, and the
      robot allows 30°/s and updates its servos every 0.9 s. Choose on the bench between a slower
      walk and a faster robot, then limit the walk to what the robot can follow
- [ ] First walk with the body supported and the feet clear of the ground
- [ ] Correct the place of the robot with the camera and the IMU, by moving `Base_main_ctrl`:
      the steps alone do not see a slip. It needs a reliable IMU and visual SLAM
- [x] Walk without Maya: feed `gait/state` to the inverse kinematics of `hexapod_model` and
      publish onto `joint_command`, through the same gate as the poses

## Commands and paths from the client

Decided by the owner on 28 December 2026: the client clicks where the robot is to walk and sets
gait, servo speed and step from the window; being armed is enough, the joypad is only another
way to command; without the client, commands come from the other sources.
**The servos of the real robot stay off until the owner says otherwise**: every test below runs
with them off.

- [x] **Decision** (owner): the client computes and writes through the gateway, the LattePanda
      is the fallback; no confirmation on the joypad for each path
- [ ] **One day: mesh to path in Godot.** Bake from triangles, desktop and web: steps, a table
      and a door, then the mesh of the recorded room. Drop if the desktop bake passes 2 s, a
      path query passes 16 ms (33 ms in the web page) or one case stays wrong; if the web page
      stalls over 500 ms, bake on the desktop only or in chunks
- [ ] Set a goal by clicking in the viewer
- [ ] Make the gait follow a path: it takes orders from `joypad/state` alone, and
      `GaitSettings` has no direction
- [x] Add step length and step height to the changes the gait accepts
- [ ] Make the base change its speed gradually when the gait changes, the stick is thrown the other way and the walk starts:
      up to 0.20 m/s from one tick to the next today, see "Where the base is less smooth" in `doc/gait.md`. A new
      length already changes it gradually, by `GaitEngine::LengthToGoBy`
- [ ] Measure the step the legs can reach on the robot, body supported, and set `step_length_min` to
      `step_height_max` in `gait.yaml` by it: today's range is worked out from the lengths of the leg
- [ ] Arm and stop with the one button on a phone and in the browsers in use: tried only with made-up events in the desktop window.
      Is the second it waits before it says `START` right by hand? Does a system gesture with a finger on `START` send nothing, in Safari above all? Only Chromium was tried
- [ ] **Decision** (owner): when somebody else arms the robot and that word comes late, the button can say `START` for up to about 1 s while the robot
      is armed, and a phone has no other stop. Is that acceptable, or does a phone need a second way to stop?
- [ ] Drag the sliders of the walk on a phone and in the browsers in use, and press the reset: tried only with made-up events in the desktop window
- [x] Decide whether dragging `step` should wait for the finger to lift. The owner, 31 December 2026: "no, I want it in real time". The walk takes
      each new length without stopping, see "Another step while it runs" in `doc/gait.md`
- [x] Say in the tooltip of `step` in the viewer that the walk goes on while the length changes
- [ ] See a drag of `step` on the real robot, body supported, before trusting it: the feet stand less evenly while the length changes, see `doc/gait.md`
- [ ] Try the step in the Maya panel: its two fields were never opened in Maya
- [x] Set the servo speed from the window, within `min_write_interval_ms`:
      `max_joint_speed_deg_s` is read at the start only, and has no control
- [ ] Fix six findings of clang-tidy 21.1.8 in `message_json.cc` and `test_wire.cpp`
- [ ] Clear the panels of the viewer when another gateway is chosen: they show the old one for up to 5 s. The strip of the commands is cleared
- [ ] Try the commands on the robot, with its servos off first
- [ ] Let the servo node say which write interval it uses: the window cannot show it today
- [ ] **Decision** (owner): arming from the window is refused while no pose stream runs. Is that
      right until a node turns `gait/state` into joint angles?
- [ ] Measure the step the robot can climb, its footprint radius and height
- [ ] Join floors over 16 cm stairs: a navmesh with a 2 cm climb does not
- [ ] Add `path_guard` on the robot: check a proposed path against the robot's own local map and
      expire it
- [ ] Stop for a near obstacle on the robot, without the network
- [ ] **Decision** (owner): what the robot climbs without a special manoeuvre, 2 or 3 cm
- [ ] **Decision** (owner): may it pass gaps under 48 cm with its legs tucked in? The radius
      closes them today
- [ ] **Decision** (owner): is a floor never seen forbidden, or walkable with a warning
- [ ] **Decision** (owner): is depth to initialise the splat enough, or must it supervise the
      training

The write path of the gateway. Accepted risk (owner): any client of the local network or
Tailscale may arm, with no authentication for now.

- [x] **Decision** (owner): writing in the same process as the gateway
- [x] **Decision** (owner): no authentication for now; writes from private and Tailscale
      addresses only; a stop always wins and moving again needs a new arm
- [x] Design it in `doc/gateway-protocol.md`, with recorded fixtures: an extension of version 1
- [x] Accept a closed list only, on names fixed in the server: arm, stop, gait, speed, servo
      speed. Never `joint_command` or `motion_enabled`
- [x] Add the step to that list
- [ ] Add to that list: goal, path, cancel, voxel map and mesh. A goal or a path needs a
      heartbeat of the client and a cancel on its silence: today a client that disconnects does
      not stop the robot
- [x] Refuse writes from any other source address, and keep the `Origin` and `Host` check
- [x] Validate and limit in C++: closed schema, finite numbers, size and rate limits
- [ ] Design how maps and meshes are sent: a frame over 1024 bytes ends the connection today
      and the port takes `GET` only
- [x] Check what `stream_timeout_ms` of the bridge does to an arm given by a client: the same as
      to one from the joypad, no arm without a pose in the last 500 ms, and a stop when they end
- [x] Keep an arm that was held up on its way, from the press in the viewer to the bridge, from undoing a
      stop: tickets
- [ ] Update the gateway on the station before the bridge on the robot, or both at once: a newer gateway
      refuses to arm with an older bridge, but an older gateway arms a newer bridge without a ticket
- [x] Change `test_gateway_node` to hold the new rule: nothing a client sends can reach
      `joint_command` or move a servo without the motion gate; a stop wins; nothing is written
      from a public address
- [x] Test each refusal: unknown type, oversized, too fast, public address, arm after stop
      without a new arm
- [x] In the same change as the code, update `CLAUDE.md`, `SECURITY.md`,
      `doc/gateway-protocol.md`, `doc/dashboard.md`, `README.md` and the comment in
      `compose.yaml`, which say that the gateway is read-only

Fallback on the LattePanda:

- [ ] One computing client at a time; the station takes over as soon as its silence is seen and
      hands back when it returns. Choose the heartbeat and any hysteresis by measurement: the
      owner prefers it to be immediate
- [ ] Cancel the path of a client that goes silent
- [ ] Run the voxel program on the station, record its clock, and drop 2 cm there if a tile
      takes over 1 s
- [ ] Choose its planner: Recast without Godot, or Nav2 `SmacPlanner2D`. Drop Nav2 if the 95th
      percentile passes 500 ms, or it takes over 25% of a core or 300 MB

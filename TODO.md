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
- [ ] The URDF still has seven `floating` joints and feet hanging from `root_jnt`: decide
      what they should be before any simulator loads it

## Autonomy research: what the owner has to supply

The research for an autonomous robot is on the branch `docs/autonomy-research`, and its
documents go to `docs/research/`. These answers change its conclusions. Until one is given,
the section that depends on it states its conclusion for each plausible case.

- [ ] **Mass and size**: the total mass of the robot, a kitchen scale will do, and the
      length, width and height of the body. The masses in the URDF look like placeholders
- [ ] **Steps to climb**: the rise and the going of the stairs. A domestic rise of 16 to
      19 cm is almost the length of a stretched leg, about 226 mm, so this number decides
      whether these legs can climb them at all
- [ ] **Servos**: whether the HXT12K may be replaced with serial servos that report their
      position, or modified to read their potentiometer, and the budget for it
- [ ] **Battery**: type, voltage, capacity and the running time expected, or that the robot
      runs from a mains supply today
- [ ] **On-board computer**: which LattePanda is owned or would be bought (Alpha m3-8100Y,
      Delta N4100, 3 Delta N5105), with how much RAM, and whether the Pi 4 stays the base
- [ ] **Remote graphics card**: model and memory, the operating system of its host (Linux,
      or Windows with WSL2), and whether that machine is always on
- [ ] **Network**: Wi-Fi 5 or 6, and whether robot and host share one LAN or talk through
      Tailscale
- [ ] **Paid cloud services**: accepted or not. It decides whether Jev can be considered,
      or everything has to run locally
- [ ] **ROS 2**: whether Jazzy is a choice or only what is installed today, and which
      distribution the host of the graphics card has, if any
- [ ] **Camera mounting**: its height above the ground and the angle it points down at
- [ ] **Commercial use**: planned, possible later, or none. It decides whether the GPL
      candidates stay on the table
- [ ] **Browser and tablet** for the dashboard: a requirement, or only a wish
- [ ] **Where the true geometry lives**: Maya, Blender, a CAD file, or only the DAE meshes

The answers can also be given on the decision page made with the research, which keeps them:
its file is `docs/research/decisioni/index.html`.

Already found in the repository, so not asked: the servos and how they are driven, the
lengths of the leg segments, the Pi 4 with 8 GB that the robot runs on today, and the
state of the IMU.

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
- [ ] Confirm which end of the rig is the front. L3 was the wrong way round on both axes,
      and the table that pairs motors with legs assumes the end of `R_Front_Leg`. Settle it
      before measuring the mapping
- [ ] Measure the sign and the references of the 18 joints for
      `tools/maya/rig_mapping.json`, with `tools/maya/calibrate_mapping.py`. Until then
      the panel refuses to send to the robot
- [ ] Make `make_mappings.py` refuse to overwrite measured values
- [ ] Find out why Maya once paused sending for 453 ms: the design disarms the robot
      after 500 ms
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
- [ ] Publish the IMU in ROS, once it is reliable: librealsense with the RSUSB backend
- [ ] Correct the two check scripts: they report no camera when there is one, and the one
      for the host stops the running camera
- [ ] Bring the camera node back on its own when the camera is lost. Today it stays up and
      silent, and the container still reports itself healthy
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

Places as Gaussian splats:

- [ ] Convert RTAB-Map positions and pictures to the COLMAP or Nerfstudio layout
- [ ] Train a first splat of one room with Brush, on a workstation with a graphics card
- [ ] Store each splat with the map of the same place, sharing one origin

## Defects and gaps

- [x] Correct the swapped names of the L3, R3, L2, R2, Left and Right buttons, with a test
- [ ] Make the `ament_lint` checks of `hexapod_perception` pass, or replace them with
      the checks the git hooks already run: the two disagree on style
- [ ] Give `hexapod_perception` tests of its behaviour. It only declares the
      `ament_lint` checks, so `CLAUDE.md` is wrong to say every package has tests
- [ ] Add `hexapod_model` to the package lists in `README.md` and `CLAUDE.md`,
      `hexapod_perception` to the one in `CLAUDE.md`
- [ ] Correct the misspelt `vector_magnitute` field in `JoypadThumbstick.msg`. This
      changes the interface, so update every consumer with it

## Tooling

- [ ] Add a CI pipeline that runs the hooks, the build and the tests
- [ ] Stop `cz bump` from discarding the handwritten `Unreleased` section of the
      changelog
- [ ] Align the package versions: `hexapod_bridge` is at 0.3.0, the others and
      `.cz.toml` at 0.1.0
- [ ] Enable private vulnerability reporting on GitHub, then update
      [SECURITY.md](SECURITY.md)

## Clean-up

- [ ] Remove `src/adafruit`, a duplicate of the drivers in `hexapod_servomotor` that
      is never built
- [ ] Use the same section icons across the README and the other documents

## Walking

The inverse kinematics exist in `hexapod_model`, but its node publishes nothing.

- [ ] Check on the robot that the `A`, `B` and `C` motors are the front, middle and back
      legs, as `tools/maya/README.md` records
- [ ] Map the URDF joint names and angles onto the motor names and the 0-180° range
- [x] Walking cycle in ROS, with three gaits, which the Maya rig follows
- [ ] Settle which end is the front: the walk goes towards +X, and the table of the legs in
      `tools/maya/README.md` says that the robot faces -X
- [ ] Make the robot able to follow the walk. At 100% the joints turn at up to about 500°/s, and the
      robot allows 30°/s and updates its servos every 0.9 s. Choose on the bench between a slower
      walk and a faster robot, then limit the walk to what the robot can follow
- [ ] First walk with the body supported and the feet clear of the ground
- [ ] Correct the place of the robot with the camera and the IMU, by moving `Base_main_ctrl`:
      the steps alone do not see a slip. It needs a reliable IMU and visual SLAM
- [ ] Walk without Maya: feed `gait/state` to the inverse kinematics of `hexapod_model` and
      publish onto `joint_command`, through the same gate as the poses

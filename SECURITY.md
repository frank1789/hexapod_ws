# Security

This software moves a physical robot. A security fault here can also be a safety
fault.

## Supported versions

There are no releases yet. Fixes go to the `main` branch only.

## Reporting a vulnerability

Do not put the details in a public issue. Private vulnerability reporting is not
enabled on this repository yet, so open an issue that says only that you have a
security report, and ask for a private way to send it.

The report itself should contain:

- the commit you tested, and whether you ran the container or a native build
- the steps that reproduce the problem
- what an attacker gains, and whether the robot can move as a result

## Known constraints

The robot is designed for a trusted local network. **Do not forward any of these
ports to the internet.**

| Port | Machine | Carries | What anyone who can reach it can do |
| --- | --- | --- | --- |
| 5556 | robot | poses, ZeroMQ | move the robot while it is armed; with `HEXAPOD_WALK_FROM_GAIT=true` **take an armed robot over from the walk**, without a new arm |
| 5557 | robot | joypad state, ZeroMQ | read every joypad input |
| 5558 | robot | walk, ZeroMQ | read the gait and the place of the robot |
| 5559 | robot | gait, speed and step of the walk, ZeroMQ | change how the Maya rig walks, and the robot if it is following the rig or the walk |
| 8554 | station | camera, RTSP | watch the camera |
| 8888 | station | camera, HLS | watch the camera |
| 8889, and 8189/UDP | station | camera, WebRTC | watch the camera |
| 8090 | station | the viewer: camera and state of the robot, and commands, HTTP and WebSocket | watch the camera, read the state; from a private or Tailscale address also **arm the robot, stop it and change its walk** |
| DDS, UDP | both | every ROS topic | see below: with the graph opened to another machine, move the robot |

The robot is the machine that runs the `motion` and `camera` services, the station the one
that runs `streaming` and `dashboard`; one machine may be both. See
[running in a container](doc/docker.md#services-and-profiles).

- **No authentication or encryption** on any of them.
- **That a pose was made with unmeasured signs is the word of its sender.** The bridge refuses such a pose while the robot may
  have servos, which guards against a mistake. A program that leaves the mark out is believed, as
  before. In the other direction the panel believes what port 5558 says of the servos.
- **The services use the network of their host** (`network_mode: host`). Nothing is
  published or mapped by Docker any more: a port a service listens on is open on every
  interface of the machine, and a firewall on the host is the only thing in front of it.
  The pose port can no longer be kept to the loopback interface with a variable.
- **ROS 2 topics are open, and DDS here has no authentication.** By default the services
  keep discovery on their own machine, `ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST`.
  With `HEXAPOD_ROS_PEERS` or `HEXAPOD_ROS_DISCOVERY_RANGE=SUBNET` the graph reaches
  another machine, and then **any host that can reach the robot can publish
  `joint_command` and `motion_enabled`**, which is everything the arming protects. A static
  peer is an address to send discovery to, not a list of who may answer. **This is the
  state of the robot since 27 December 2026**: the Pi and the station name each other in
  `HEXAPOD_ROS_PEERS`, on wired Ethernet, and share one graph. Since 29 December 2026 ROS listens
  there on the wired address and the loopback only, no longer on Tailscale and Wi-Fi
  (`docker/fastdds-peers.xml`). That narrows from where it is reached, not who may publish. A profile Fast DDS
  cannot read is ignored and opens ROS to every interface and to multicast: `scripts/check-ros-link.sh` tells. The servos are switched off
  on the Pi, `HEXAPOD_WITH_SERVOS=false`, and that alone is what makes it harmless today.
  A third machine trying to join was not tried. Use the
  two-machine setup only on a network where every device is trusted, preferably a cable
  between the two. SROS2, or Zenoh with access control, is future work, see `TODO.md`.
  A native build does not set the discovery range at all, so set it yourself.
- **Any device on the local network or on Tailscale can arm the robot, without a password.** That
  is the owner's decision of 28 December 2026. Port 8090 has no login and no encryption, and
  listens on every interface. Through it a client can arm, stop, choose the gait, its speed and the length and height of a
  step, and slow the servos down; [the list](doc/gateway-protocol.md#commands) is closed, checked in C++
  and limited in rate. It can send no pose: arming lets those of the rig through, or those of the walk where that is switched on, by the same gate
  as `start` on the joypad, and is refused while neither arrives. **Turn it off** with
  `HEXAPOD_GATEWAY_COMMANDS=false` in `.env`: the gateway is then read-only.
- **The range of the step is worked out, not measured on the robot.** A client chooses within it, on
  port 8090 and on 5559, and the gait node refuses what is outside; see
  [which steps it takes](doc/gait.md#which-steps-it-takes). A step moves no servo by itself, but the walk, where it is a source of poses, takes it. Somebody who
  keeps changing the length keeps the walk nearly standing, and does no more than that.
- **The check of the address is no login, and a proxy defeats it.** Commands are taken from
  loopback, private and Tailscale addresses, as the TCP connection has them. Whatever passes a
  connection on makes everybody look like the machine it runs on, and so allowed: a reverse
  proxy, `tailscale serve` and `tailscale funnel`, an SSH tunnel, Tailscale in userspace
  networking, a port mapped by Docker, and a router that forwards a port
  and writes its own address into what it passes on. **Never put one of those in front of port 8090 without turning
  the commands off.** `100.64.0.0/10` is not Tailscale's alone either: some internet providers give
  it to their customers.
- **Whoever reaches port 8090 can watch.** The gateway limits a frame to 1024 bytes
  and the clients to eight, and serves a browser only when the page came from the gateway itself and
  under an IP address, `localhost` or a name in `HEXAPOD_GATEWAY_HOSTS`, none by default. That keeps
  out a page of another site, also one whose name was pointed at the robot (DNS rebinding). It is
  no login: a program can write any header it likes, and on `/ws` one that sends no `Origin` is let
  in by any name. The page, its files and `/healthz` check the name whoever asks. A
  listed name is trusted as far as whoever answers for it in DNS. Eight clients that hold their places keep everybody else out, a person who wants to
  press STOP in the viewer included: use the joypad or the power switch. Set
  `HEXAPOD_GATEWAY_ADDRESS=127.0.0.1` to keep it to the machine.
- **The log says what the robot did and what its nodes said, and whoever reaches port 8090 can read the end of it**, with no more
  login than for the camera. The files in `HEXAPOD_LOG_DIR`, `./robot_logs` by default, hold for up to 30 days every button of the joypad, every
  arm and stop, the poses, the steps, the names of all nodes and topics and **every line a node logs**, which may name
  files and addresses. No picture, no sound and no password. Who commanded through port 8090 is not in it: the gateway
  does not write to `/rosout`, only to the log of its container. The gateway passes on the last hundred lines
  and never a file. The files belong to user 1000 and are readable to every user of the machine. `HEXAPOD_WITH_LOGGER=false` leaves
  the logger out. **It is no proof against tampering**: a program on the ROS graph can write any line into `/rosout`, under any name, and the reason
  of a stop is read from there. See [the log](doc/logging.md).
- **With `HEXAPOD_POINTS_FILE` set, whoever reaches port 8090 can fetch the room in 3D**: coloured points of what the camera saw once, with the date. That is no more login than for the live
  camera, which the same port shows, but it is a file that can be kept and measured, and it is there when the camera is off. Empty by default: then nothing of it is served. The gateway reads that one file and the two beside it, in a
  folder mounted read-only; no client can name another. It refuses what is not in its format or longer than 1,000,000 points, and the viewer checks the same again before the graphics card gets
  anything. See [the points of a room](doc/points-from-camera.md).
- **A program that joins the ROS graph itself can do everything a node can**, a viewer included.
  The Godot viewer does not join it. Whatever does could publish `joint_command` and
  `motion_enabled`, and nothing refuses it.
- **The services share the IPC namespace of the host** (`ipc: host`), which Fast DDS needs
  for its shared memory. The segments are then those of the host: its processes, and other
  containers started the same way, see them, as far as the file permissions allow.
- **Two containers see the host's `/dev`**, `motion` and `camera`. `device_cgroup_rules`
  limits what each can open, and both run as an unprivileged user. The split narrowed it:
  `motion` opens the I²C and input classes and cannot open the camera; `camera` opens the
  video and USB classes and cannot reach the I²C bus. The input class is **every input device of the host**: a keyboard
  plugged into the robot can be read from `motion`. `joy_node` opens the joystick. `controller_node` opens only the one `event<N>` with the name
  of the motion sensor of the joypad, for reading. `streaming` and `dashboard` are given
  no device.
- **`compose.imu.yaml` widens the `camera` container, and only that one.** It turns
  AppArmor off for it (`apparmor=unconfined`), mounts `/sys/devices` writable and allows
  the IIO device class. The process may then write to any file under `/sys/devices` that
  the host's permissions let its user write; `docker/99-hexapod-realsense-imu.rules` is
  what keeps that to the IIO files of the camera. `motion`, which holds the servos, is not
  named in that file. Use it only where the IMU is wanted.
- **`scripts/realsense-viewer.sh` starts a container wider than any service**: root, no
  AppArmor profile, `/sys/devices` writable, the video, USB, IIO and graphics devices. It
  has no network and lasts as long as the tool it runs. It is a tool for a person at the
  machine, not something to leave running.
- **`docker/99-hexapod-realsense-imu.rules`** gives the group `video` of the host the IIO
  devices, the raw HID node and the USB device node of the camera, with mode 0660. Every
  member of that group can then reach the camera, a firmware update included.
- **The Lua files are code.** `motors.lua`, `homing.lua` and `legs.lua` are executed
  when their node starts, so treat a change to them like a change to the C++.
- **`--splat=<file>` makes the Linux or the Windows program read a file that a person named**, with the rights of that
  person. Nothing of it is sent, and no gateway or web page can name one. The viewer checks the header before it makes room for the
  Gaussians, and takes at most 1,000,000. It refuses a file in which any number for the graphics card is none or infinite. **A number that is only absurd
  passes**, such as a Gaussian a million kilometres wide, and the plugin does not check how much work that makes. The file goes through the plugin GDGS to the driver of the graphics card, which
  nobody has checked against a hostile file: **open only splats you trust**. A splat of a home is a map of it, so keep it off the repository
- **A recording of `tools/splat/capture.sh` holds colour pictures of the room**, and the splat and the points made from it show the same room. None is encrypted: keep them out of the repository too
- **The dev container's browser desktop has no password.** It is meant to be published
  on the loopback interface of the host only; keep it that way.

## Physical safety

- **The robot moves only when armed**, and stops when the poses of every source, the bridge or the servo
  node go silent. Anyone who can publish `motion_enabled` and `joint_command` gets past that;
  anyone who can call `~/arm` or `~/arm_with_ticket`, or reach port 8090 from an allowed address, can arm.
- **A change between Maya and the walk needs no new arm.** That is the owner's decision of 30 December 2026, and
  counts only with `HEXAPOD_WALK_FROM_GAIT=true`, which is off by default. The armed robot goes on with the walk when Maya falls
  silent, and with Maya when it streams again. **A stop is never undone that way**: `playstation`, `~/stop`, a stop of a client, a servo node that is
  not ready and the silence of both sources still need a person to arm again. Two things follow. Stopping the sender no
  longer stops the robot. And the walk is alive as long as its nodes run, so a robot that was armed
  **stays armed, standing, until somebody stops it**, also with the joypad gone; whoever then reaches port 5556 moves it.
- **After a press of Select the body follows the joypad in the hand**, where the walk is a source of poses. With the servos on, whoever tilts the
  joypad, puts it down or hands it on moves the real body, within the limits and the speed of R3 and only while the robot is armed. A
  second press ends it, and so do every stop, a joypad that is out of range for 3 s, and Maya when it takes over. **A joypad that is put down may leave it on**: lying still
  should end it after 3 s, which was not tried, and until then whoever picks it up moves the robot. Press Select, or stop the robot, before putting it down. A change of source never switches it on:
  it goes on only while the armed robot follows the walk. See [the tilt of the joypad](doc/gait.md#the-tilt-of-the-joypad).
- **The Maya rig follows the same tilt, and a robot that follows the rig goes with it.** The panel has a switch of its own, by the same button: it may be on before the robot is armed
  or before the rig is sent, and it does not know whether the robot is stopped, except for `playstation`. Its box 2 says whether it is on. Press Triangle before arming or ticking **Rig → robot**.
- **Walking with the body pushed by the arrows can tip the robot over: do it only on the 3D robot, or with the real body supported** (the owner, 31 December 2026). The reach of the legs is checked, the
  balance is not. Least distance of the centre of the body from the edge of the standing feet, in the worst direction found; below zero it is outside:

  | Gait | Not pushed | One arrow, 3 cm | Two arrows |
  | --- | --- | --- | --- |
  | tripod | 3.1 cm | 0.4 cm | **-0.8 cm** |
  | ripple | 2.5 cm | **-0.2 cm** | **-1.5 cm** |
  | wave | 3.1 cm | 0.5 cm | **-0.9 cm** |

  This takes the centre of mass to be the centre of the body, the body to be level, and leaves out all dynamics. **Nobody measured the centre of mass.**
  **A walk that freezes is not a safe state**: with two arrows 8 to 10 of 27 walks froze, in the tripod on three feet. Arrows pressed while the robot is not
  armed count too: the real body goes there at the next arm. Press Triangle first. Of these the owner chose the first, on 31 December 2026; nothing in the
  software enforces it, and the others stay open should the real robot ever walk pushed without support:
  1. 3 cm as now, and walking with the body pushed only on the 3D robot or with the real body supported
  2. a smaller limit everywhere, in `gait.yaml` and `link_config.json`: by a straight-line estimate 1 cm leaves about 1.6 cm with one arrow and 1.2 cm with
     two, in the ripple
  3. 3 cm standing and less while walking, the body drawn in before the first foot lifts, which departs from "the same as in Maya"
  4. a limit of the diagonal to a circle, which helps only with two arrows
  5. a refusal of every push that leaves less than a chosen margin, for which the centre of mass has to be measured first
- **A viewer that disconnects does not stop the robot**, and the STOP of the viewer needs the
  network, the gateway, the bridge and the servo node all working.
- **A ticket keeps a late arm from undoing a stop**, all the way from the press in the viewer: the arm
  carries the ticket of that moment, every stop ends all tickets, and one is worth `arm_ticket_ms` at most, 1 s,
  counted by the bridge. See [the protocol](doc/gateway-protocol.md#commands). It is no secret and no login:
  whoever may watch gets it, and whoever is on the ROS graph can call `~/arm`, which wants none.
  **A gateway from before the tickets calls just that**, and is not protected: update it with the bridge.
- **STOP is not an emergency stop.** `playstation` makes the joints hold their last angles,
  with the servos powered, and it depends on the joypad, the bridge and the servo node all
  working. Losing the joypad does not stop the robot. Keep the power switch within reach.
- **The first arm moves every joint to rest at full servo speed.** Support the body.
- **The network cannot raise the update speed** past `min_write_interval_ms`, which by
  default is the speed of the robot itself. Lower it for a bench session only.

Arming and stopping are described in
[The ZeroMQ bridge](doc/zeromq-bridge.md#arming-and-stopping).

## Reducing the exposure

- [ ] Keep the robot and the station on a network where you trust every device
- [ ] Leave `HEXAPOD_WALK_FROM_GAIT` off on a robot with its servos on until the walk was tried on the bench
- [ ] With the servos and the walk on together, walk with the body pushed by the arrows only while the body is supported: the owner's rule of
      31 December 2026, see [physical safety](#physical-safety). Nothing in the software enforces it
- [ ] Leave `HEXAPOD_ROS_PEERS` empty and the discovery range at `LOCALHOST` unless a second
      machine needs the topics
- [ ] Before the servos are switched on at the Pi, look at who can reach its address: the
      peers are set there today
- [ ] Set `HEXAPOD_GATEWAY_COMMANDS=false` where the viewer is only there to watch, and always
      behind a proxy or a tunnel
- [ ] Stop the `streaming` and `dashboard` services when nobody is watching
- [ ] Start the camera without `compose.imu.yaml` unless the IMU is needed
- [ ] Put a firewall on the host in front of ports 5556 to 5559 if other devices share the
      network. `HEXAPOD_BRIDGE_PORT=127.0.0.1:5556`, which used to publish the pose port
      locally only, no longer works: the variable is now the port the bridge binds, on
      every interface

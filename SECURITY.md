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

| Port | Carries | What anyone who can reach it can do |
| --- | --- | --- |
| 5556 | poses, ZeroMQ | move the robot while it is armed |
| 5557 | joypad state, ZeroMQ | read every joypad input |
| 5558 | walk, ZeroMQ | read the gait and the place of the robot |
| 5559 | gait and speed of the walk, ZeroMQ | change how the Maya rig walks, and the robot if it is following the rig |
| 8554 | camera, RTSP | watch the camera while streaming is on |
| 8888 | camera, HLS | watch the camera while streaming is on |
| 8889 | camera, WebRTC | watch the camera while streaming is on |

- **No authentication or encryption** on any of them.
- **`compose.yaml` publishes all seven** on every interface of the host, whichever
  parts are switched on.
- **ROS 2 topics are open too.** The container keeps discovery to itself with
  `ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST`. A native build does not set it, so
  set it yourself unless other machines need the topics: `joint_command` and
  `motion_enabled` move the servos.
- **The container sees the host's `/dev`.** `device_cgroup_rules` limits what it can
  open to the I²C, input, video and USB classes, and it runs as an unprivileged
  user.
- **The Lua files are code.** `motors.lua`, `homing.lua` and `legs.lua` are executed
  when their node starts, so treat a change to them like a change to the C++.
- **The dev container's browser desktop has no password.** It is meant to be published
  on the loopback interface of the host only; keep it that way.

## Physical safety

- **The robot moves only when armed**, and stops when the poses, the bridge or the servo
  node go silent. Anyone who can publish `motion_enabled` and `joint_command`, or call
  `~/arm`, gets past that.
- **STOP is not an emergency stop.** `playstation` makes the joints hold their last angles,
  with the servos powered, and it depends on the joypad, the bridge and the servo node all
  working. Losing the joypad does not stop the robot. Keep the power switch within reach.
- **The first arm moves every joint to rest at full servo speed.** Support the body.
- **The network cannot raise the update speed** past `min_write_interval_ms`, which by
  default is the speed of the robot itself. Lower it for a bench session only.

Arming and stopping are described in
[The ZeroMQ bridge](doc/zeromq-bridge.md#arming-and-stopping).

## Reducing the exposure

- [ ] Keep the Pi on a network where you trust every device
- [ ] Leave streaming off when nobody is watching
- [ ] When the sender runs on the Pi itself, publish the pose port locally only:
      `HEXAPOD_BRIDGE_PORT=127.0.0.1:5556 docker compose up -d`

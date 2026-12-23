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
| 5556 | poses, ZeroMQ | move the robot |
| 5557 | joypad state, ZeroMQ | read every joypad input |
| 8554 | camera, RTSP | watch the camera while streaming is on |
| 8888 | camera, HLS | watch the camera while streaming is on |
| 8889 | camera, WebRTC | watch the camera while streaming is on |

- **No authentication or encryption** on any of them.
- **`compose.yaml` publishes all five** on every interface of the host, whichever
  parts are switched on.
- **ROS 2 topics are open too.** The container keeps discovery to itself with
  `ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST`. A native build does not set it, so
  set it yourself unless other machines need the topics: `joint_command` moves the
  servos.
- **The container sees the host's `/dev`.** `device_cgroup_rules` limits what it can
  open to the I²C, input, video and USB classes, and it runs as an unprivileged
  user.
- **The Lua files are code.** `motors.lua`, `homing.lua` and `legs.lua` are executed
  when their node starts, so treat a change to them like a change to the C++.
- **The dev container's browser desktop has no password.** It is meant to be published
  on the loopback interface of the host only; keep it that way.

## Physical safety

- **There is no watchdog on the pose stream.** If it stops, the joints hold the last
  pose.
- **The joypad is not an emergency stop.** It freezes the pose stream, and the stream
  resumes once the joypad has been quiet for `override_timeout_ms`. Keep the power
  switch within reach.
- **The first pose is applied at once**, however far away it is. Support the body
  before starting a stream.

The planned arming and stop behaviour is in [TODO.md](TODO.md).

## Reducing the exposure

- [ ] Keep the Pi on a network where you trust every device
- [ ] Leave streaming off when nobody is watching
- [ ] When the sender runs on the Pi itself, publish the pose port locally only:
      `HEXAPOD_BRIDGE_PORT=127.0.0.1:5556 docker compose up -d`

# The ZeroMQ bridge

`hexapod_bridge` is how a pose leaves Maya or Blender and reaches a servo. It
receives joint angles over ZeroMQ, publishes them into the ROS 2 graph, and
moves nothing until a person has armed the robot.

The reasoning behind choosing ZeroMQ over gRPC is recorded separately, in
[driving the hexapod from Maya or Blender](maya-blender-bridge.md).

- [The chain](#the-chain)
- [Arming and stopping](#arming-and-stopping)
- [The message format](#the-message-format)
- [Parameters](#parameters)
- [The Python sender](#the-python-sender)
- [Running it](#running-it)
- [What is validated](#what-is-validated)
- [Units](#units)
- [What this does not do](#what-this-does-not-do)

## The chain

```mermaid
flowchart LR
  M["Maya / Blender<br/>hexapod_pose_sender.py"] -->|"ZeroMQ PUB/SUB<br/>JSON, degrees"| B
  J["joy_node"] --> R["hexapod_joypad"]
  R -->|"joypad/state"| B
  R -->|"joypad/state"| G["hexapod_gait"]
  G -->|"gait/state"| B
  B["hexapod_bridge"] -->|"joint_command<br/>sensor_msgs/JointState, radians"| S
  B -->|"motion_enabled<br/>write_interval"| S
  S -->|"servo_ready"| B
  S["hexapod_servomotor"] --> P[("PCA9685 ×2")]
```

Everything from the bridge rightwards is ROS 2 over DDS on the robot itself.
The only thing crossing the network is the ZeroMQ link, which is a single
unicast TCP connection — see the transport notes for why that matters over
WiFi.

## Arming and stopping

The robot starts **stopped**, and poses that arrive are dropped. It follows them only
after a person arms it, and every stop has to be followed by a new arm. Nothing resumes on
its own.

| To | Joypad | Without a joypad |
|---|---|---|
| Arm | press `start` | `Arm` in [the viewer](dashboard.md#commanding-the-robot), or `ros2 service call /hexapod_bridge/arm std_srvs/srv/Trigger` |
| Stop | `playstation`, for as long as it is held | `STOP` or the space bar in the viewer, or `ros2 service call /hexapod_bridge/stop std_srvs/srv/Trigger` |

Arming is refused, with the reason in the log and in the reply of the service, while STOP
is held, when no valid pose arrived in the last 500 ms, or when the servo node is not
ready.

**What arms the robot over a network calls `~/arm_with_ticket` instead of `~/arm`**
(`hexapod_msgs/srv/ArmWithTicket`), as `hexapod_gateway` does for the viewer. It carries the
ticket of `~/arm_ticket` (`hexapod_msgs/msg/ArmTicket`, every 100 ms) that was the newest **when the person
pressed**, not when some program on the way passed the request on, and is refused without one.
Whatever disarms the robot, and every stop asked for while it is stopped, ends all tickets issued
before, and none lasts longer than `arm_ticket_ms`. A request that was held up on the way therefore
cannot arm the robot after a stop. `start` and `~/arm` need no ticket: they are for a person beside the
robot, and a call of `~/arm` that is held up still counts when it arrives.

The robot also stops by itself when:

- **the poses go silent** for `stream_timeout_ms`. A sender must keep sending even when
  nothing moves;
- **the servo node restarts or goes silent** for 300 ms;
- **the bridge dies.** It repeats `motion_enabled` every 100 ms, and the servo node holds
  after 300 ms without it.

A stopped robot holds its last angles with the servos powered. Cutting them would drop it.

**Losing the joypad does not stop the robot**, and it takes the STOP button with it. The
bridge logs a warning. Until the joypad is back, stop the sender, call `~/stop` or cut the
power.

The first time the servo node is armed its outputs are still off, so the joints go to their
rest angles first, one every `settle_time_ms`. That move runs at full servo speed, because
nobody knows where the joints are. Only then do they approach the pose, never faster than
`max_joint_speed_deg_s`.

## The message format

One JSON object per message:

```json
{
  "schema": 1,
  "seq": 42,
  "units": "deg",
  "joints": {"L_coxaA": 90.0, "L_femurA": 45.0}
}
```

| Field | Meaning |
|---|---|
| `schema` | Format version. A version this build does not know is refused outright. |
| `seq` | Sender's counter. Optional; used only to report poses lost in flight. |
| `units` | Must be `deg`. Its whole purpose is to make a sender working in radians fail loudly. |
| `write_interval_ms` | Optional. The [update speed](servos.md#the-update-speed) to use: milliseconds between two motors, a whole number from 1 to 1000. The robot raises it to its own floor. Without the field the robot uses its own value. |
| `joints` | Motor name to angle, in degrees, `0`–`180`. Names are those in `motors.lua`. |

JSON rather than a packed binary layout, on purpose: the names travel with the
values, so the two ends cannot silently disagree about the order of eighteen
numbers. At fifty poses a second the verbosity costs a few tens of kilobytes
per second, which is nothing on this link.

The socket is opened with `ZMQ_CONFLATE`, so only the newest message is kept.
This is not tuning. A stalled link must not build a queue of stale poses that
the robot then replays at full rate — a late pose is dropped in favour of the
current one.

## The joypad, going the other way

The bridge publishes the joypad on a second socket, port 5557, so that the
animation package can move its rig with it. It is a `PUB` that the bridge binds
and the workstation connects to:

```json
{
  "schema": 1,
  "type": "joypad",
  "seq": 42,
  "sticks": {"L3": [0.0, 0.0], "R3": [0.0, 0.0]},
  "triggers": {"L2": 0.0, "R2": 0.0},
  "buttons": {"Cross": 0, "Circle": 0, "Triangle": 0, "Square": 0,
              "L1": 0, "R1": 0, "Select": 0, "Start": 0, "Playstation": 0,
              "L3": 0, "R3": 0,
              "Up": 0, "Down": 0, "Left": 0, "Right": 0}
}
```

Each message is the complete state, sent about twenty times a second, so a lost
one does no harm. Sticks run from -1 to 1 with x positive to the right (the joypad node reverses both axes of `R3`, which read the wrong way round); triggers
from 0 to 1. `L3` and `R3` among the buttons are the sticks pressed in. Treat a missing
button as released: a bridge from before 25 December 2026 does not send those two. `seq` restarts from zero with the bridge.

**Silence means the joypad is gone.** Nothing is repeated to fill a gap, so a
receiver that hears nothing for half a second must stop moving the rig.

## The walk

[`hexapod_gait`](gait.md) decides how the robot walks. The bridge sends its walk out on
port 5558, fifty times a second, and every message is complete:

```json
{
  "schema": 1,
  "type": "gait",
  "seq": 42,
  "gait": "tripod",
  "selected": "wave",
  "speed": 1.0,
  "step_length": 0.1,
  "step_height": 0.03,
  "step_length_min": 0.02, "step_length_max": 0.1,
  "step_height_min": 0.02, "step_height_max": 0.05,
  "walking": true,
  "base": [0.12, 0.0, 0.0],
  "feet": {"L_front": [0.14, 0.139, 0.0], "L_mid": [0.0, 0.172, 0.03], "L_back": [-0.13, 0.139, 0.0],
           "R_front": [0.13, -0.139, 0.02], "R_mid": [0.01, -0.172, 0.0], "R_back": [-0.14, -0.139, 0.03]}
}
```

Metres and radians, x ahead, y to the left, z up. `base` is x, y and yaw from where the node
started. `feet` are seen from the base. `gait` differs from `selected` until the feet in the
air are down. `step_length` and `step_height` are the step in use, not the one asked for, and the
four numbers after them [the range the walk accepts](gait.md#which-steps-it-takes). A receiver must
not count on the six: a robot from before 29 December 2026 does not send them.

A change arrives on port 5559. Any of the four fields can be left out, but not all:

```json
{"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5, "step_length": 0.06, "step_height": 0.04}
```

The bridge refuses a message in which one of the three numbers is not above zero, and logs why. Whether the robot
takes that gait, speed or step is for the gait node to say: it refuses and logs each on its own, so
the rest of the message counts. A bridge from before the step ignores the two new fields.

There is no reply: the change is in the next messages of the walk. A sender should repeat it
until then, because ZeroMQ may lose a single message.

**Neither port moves a servo.** Only a pose on port 5556 does, once the robot is armed.

## Parameters

Defaults live in `src/hexapod_bridge/config/bridge.yaml`, which is ordinary ROS
parameter YAML, so `ros2 param` and launch-time overrides work on it as usual.

| Parameter | Type | Default | Meaning |
|---|---|---|---|
| `endpoint` | string | `tcp://0.0.0.0:5556` | Where the pose stream arrives |
| `joypad_endpoint` | string | `tcp://0.0.0.0:5557` | Where the joypad is published; empty disables it |
| `gait_endpoint` | string | `tcp://0.0.0.0:5558` | Where the walk is published; empty disables it |
| `gait_settings_endpoint` | string | `tcp://0.0.0.0:5559` | Where changes to the walk arrive; empty disables it |
| `bind` | bool | `true` | Bind the endpoint; the robot binds, the workstation connects |
| `output_topic` | string | `joint_command` | Topic the decoded poses are published on |
| `poll_period_ms` | int | 5 | How often the socket is drained |
| `stream_timeout_ms` | int | 500 | Silence of the poses that stops the robot |
| `arm_ticket_ms` | int | 1000 | The longest a held-up `~/arm_with_ticket` may still arm the robot, 400 to 5000. It has at least half of that to arrive |

How the servo node moves the joints towards a pose, and the parameters for it, is in
[the update speed](servos.md#the-update-speed). A pose that is overtaken before the joints
get there is never reached, which is the right answer for a robot.

### Configuring a container

docker compose sets `HEXAPOD_BRIDGE_*` environment variables, which the launch
file turns into parameter overrides. The mapping is one to one:
`HEXAPOD_BRIDGE_STREAM_TIMEOUT_MS` overrides `stream_timeout_ms`. A
variable that is set but unreadable stops the launch rather than falling back to
the file, so a typo in a compose file cannot quietly run the robot on a
configuration nobody asked for.

## The Python sender

`tools/hexapod_pose_sender.py` is the workstation half. It is a single file
with one dependency, `pyzmq`, chosen because it installs cleanly into the
Python that Maya and Blender ship.

```python
from hexapod_pose_sender import PoseSender

sender = PoseSender()
sender.send({"L_coxaA": 90.0, "L_femurA": 45.0})
```

**It contains no robot logic** — no gait, no interpolation, no kinematics. It
moves a dictionary of angles onto a socket. Whatever decides those angles stays
in the animation package.

The socket is a `PUB`, which never blocks and never queues: if the bridge is not
listening the poses are discarded, so the animation package is never stalled by
the network.

Run it directly for a connectivity check:

```sh
python3 tools/hexapod_pose_sender.py --endpoint tcp://raspberrypi.local:5556 --rate 10
```

That sends a fixed mid-travel pose. It exists to prove the socket, the bridge
and the servos are talking to each other — it is not an example of how to drive
the robot, and the rest position it does *not* use is the one in `homing.lua`.

## Running it

Everything at once, which is what the container does:

```sh
ros2 launch hexapod_bridge hexapod.launch.py
```

Parts of it:

```sh
# no I2C hardware, for a workstation
ros2 launch hexapod_bridge hexapod.launch.py with_servos:=false with_joypad:=false

# the bridge on its own
ros2 launch hexapod_bridge hexapod_bridge.launch.py

# watch what arrives
ros2 topic echo /joint_command
```

## What is validated

This payload crosses a network from a program that has no idea a robot is on the
other end, so nothing about it is taken on trust. Rejected are: anything that is
not a JSON object, an unknown `schema`, `units` other than `deg`, a missing or
empty `joints`, a joint named with an empty string, a value that is not a number,
a non-finite angle, and any angle outside `0`–`180`.

A rejected payload is **logged and dropped, not thrown**. A node that died on a
bad packet would be a node any unrelated program could switch the robot off
with. Every rejection is counted and reported, throttled so a misconfigured
sender cannot flood the log.

The servo node validates again on its own side — mismatched name and position
array lengths, empty commands, non-finite angles — and a joint name the motor
table does not know is reported and skipped rather than being matched by
position to whichever motor happens to sit at that index.

## Units

| Where | Unit | Why |
|---|---|---|
| ZeroMQ payload | degrees | The unit the robot is configured in: `homing.lua`, `motors.lua` and the 0–180 servo range |
| `sensor_msgs/msg/JointState` | radians | The ROS standard; the URDF and `robot_state_publisher` have to agree with it |
| PCA9685 | microseconds | Pulse width, mapped from degrees by the driver |

The conversions happen once each, at the boundaries: degrees to radians in the
bridge, radians back to degrees in the servo node. Keeping `JointState` in
radians is what lets the same topic drive RViz and the real joints.

## What this does not do

- **No gait, no inverse kinematics.** The bridge carries poses and the walk; it does not
  invent them.
- **No authentication or encryption.** The link is unicast TCP on a trusted LAN.
  Anyone who can reach the port can move the robot — do not forward it.
- **No parking.** When the poses stop, the joints stay where they are; the robot does not
  go back to rest.
- **No check of the pose itself.** Nothing looks for legs that collide or a body that
  loses its balance.
- **No feedback.** Hobby servos report nothing, so nothing is published back
  about where the joints actually are.

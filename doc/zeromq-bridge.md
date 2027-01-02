# The ZeroMQ bridge

`hexapod_bridge` is how a pose leaves Maya or Blender and reaches a servo. It
receives joint angles over ZeroMQ, publishes them into the ROS 2 graph, and
moves nothing until a person has armed the robot.

The reasoning behind choosing ZeroMQ over gRPC is recorded separately, in
[driving the hexapod from Maya or Blender](maya-blender-bridge.md).

- [The chain](#the-chain)
- [Arming and stopping](#arming-and-stopping)
- [Two sources of poses](#two-sources-of-poses)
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
  G -->|"gait/state"| K["hexapod_model"]
  K -.->|"gait/joint_angles<br/>only with walk_from_gait"| B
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
| Arm | press `start` | the button of [the viewer](dashboard.md#commanding-the-robot) while it says `START`, or `ros2 service call /hexapod_bridge/arm std_srvs/srv/Trigger` |
| Stop | `playstation`, for as long as it is held | the same button while it says `STOP`, or the space bar, in the viewer, or `ros2 service call /hexapod_bridge/stop std_srvs/srv/Trigger` |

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

- **the poses go silent** for `stream_timeout_ms`, those of [both sources](#two-sources-of-poses) if the walk
  is one. A sender must keep sending even when nothing moves;
- **the servo node restarts or goes silent** for 300 ms;
- **the bridge dies.** It repeats `motion_enabled` every 100 ms, and the servo node holds
  after 300 ms without it.

A stopped robot holds its last angles with the servos powered. Cutting them would drop it.

**Losing the joypad does not stop the robot**, and it takes the STOP button with it. The
bridge logs a warning. Until the joypad is back, stop the sender, call `~/stop` or cut the
power. With `walk_from_gait` stopping the sender does not stop the robot: it goes on with the walk, which then stands.

The first time the servo node is armed its outputs are still off, so the joints go to their
rest angles first, one every `settle_time_ms`. That move runs at full servo speed, because
nobody knows where the joints are. Only then do they approach the pose, never faster than
`max_joint_speed_deg_s`.

**Arming goes to the pose of that moment, wherever it is.** With `walk_from_gait` that includes the body: R2, L2, L1, R1 and R3
[move it](gait.md#the-body) while the robot is stopped, too, and only the dashboard shows it. Press Triangle before arming. The [tilt of the joypad](gait.md#the-tilt-of-the-joypad) is
never part of it: that is off after every arm, and off while Maya is followed. The rig has [a tilt of its own](../tools/maya/README.md#the-tilt-of-the-joypad), and a robot
that follows the rig leans with it.

## Two sources of poses

With `walk_from_gait`, **off by default**, the [walk of the joypad](gait.md#without-maya) is a second source beside
the ZeroMQ stream, called Maya here whoever sends it. The rules are the owner's, of 30 December 2026:

| | Then |
|---|---|
| Maya's stream is alive | Maya is followed, whatever the walk says |
| Maya is silent for longer than `stream_timeout_ms`, the walk is alive | the walk is followed. **An armed robot stays armed** |
| Maya comes back while the walk is followed | Maya is followed once it has streamed for `stream_timeout_ms` without such a gap. **An armed robot stays armed** |
| neither is alive | the robot stops, and **a person has to arm it again** |

**Only the change of source is automatic, never the end of a stop.** After `playstation`, `~/stop`, a stop of a
client, a servo node that is not ready or the silence of both sources, no source sets the robot moving again.
Arming works with either source alive, by `start` and by a client with its ticket alike.

A source is alive while its last **valid** pose is not older than `stream_timeout_ms`. The wait before Maya takes over keeps a stream
that comes and goes from swinging the robot between two poses: two changes are at least `stream_timeout_ms` apart.

**A change of source is a jump in the pose that is asked for**, since the two know nothing of each other. The servos
go there no faster than `max_joint_speed_deg_s`, one at a time, and not along a planned path: a foot may
drag. The 3D robot of the dashboard jumps. Every change is logged, `pose_source` (`std_msgs/msg/String`:
`maya`, `walk` or `none`, ten times a second) says who is followed, and so does `dashboard/hud`.

A pose of Maya
that names fewer than eighteen motors leaves the others where the walk put them.

**An update speed Maya asked for ends with Maya**: the walk asks for none.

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
| `mapping` | Optional. `worked_out` says that the signs and references behind the angles were never measured on the robot. The bridge [takes such a pose only without a servo node](#whether-the-robot-has-servos). Any other value is refused. |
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
              "Up": 0, "Down": 0, "Left": 0, "Right": 0},
  "tilt": {"known": true, "roll": 0.1, "pitch": -0.05}
}
```

Each message is the complete state, sent about twenty times a second, so a lost
one does no harm. Sticks run from -1 to 1 with x positive to the right (the joypad node reverses both axes of `R3`, which read the wrong way round); triggers
from 0 to 1. `L3` and `R3` among the buttons are the sticks pressed in. Treat a missing
button as released: a bridge from before 25 December 2026 does not send those two. `seq` restarts from zero with the bridge.

`tilt` is [how the joypad is held](gait.md#the-tilt-of-the-joypad), by its motion sensor, **in radians** unlike the poses: `roll` is
positive with its left side up, `pitch` with its far side down. Look at `known` first. While it is false the sensor says
nothing, and both angles are 0, which does not mean level. A bridge from before 2 January 2027 does not send `tilt`: go on
without it. **Which way the axes of the sensor point was not checked with a real joypad.**

**Silence means the joypad is gone.** Nothing is repeated to fill a gap, so a
receiver that hears nothing for half a second must stop moving the rig. A body that followed the tilt is the one exception in the
panel, as on the robot: it goes back to where it was before, at most 20° at 45°/s times **Rig speed**, and stops there.
Where a leg holds that way back for a second in all, the panel gives it up and the body stays where it is: it does not move later, when the leg is free.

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
  "servos": "absent",
  "base": [0.12, 0.0, 0.0],
  "feet": {"L_front": [0.14, 0.139, 0.0], "L_mid": [0.0, 0.172, 0.03], "L_back": [-0.13, 0.139, 0.0],
           "R_front": [0.13, -0.139, 0.02], "R_mid": [0.01, -0.172, 0.0], "R_back": [-0.14, -0.139, 0.03]}
}
```

Metres and radians, x ahead, y to the left, z up. `base` is x, y and yaw from where the node
started. `feet` are seen from the base. `gait` differs from `selected` until the feet in the
air are down. `step_length` and `step_height` are those of the next foot that lifts, and the
four numbers after them [the range the walk accepts](gait.md#which-steps-it-takes). A receiver must
not count on the six: a robot from before 29 December 2026 does not send them.

### Whether the robot has servos

`servos` goes along with the walk because the panel already reads it. A receiver must take a missing
field, an old message or a word it does not know as "it may have servos".

| `servos` | Meaning |
|---|---|
| `absent` | The robot was started with `with_servos:=false`, the bridge has watched the graph for 5 s, and no servo node was ever seen |
| `present` | A servo node was seen since the bridge started: it offers `servo_ready` or listens to `write_interval`. It stays so until the bridge restarts, also if that node dies or is not ready |
| `unknown` | Anything else. A servo node without its boards ends and is started again until they answer, so silence alone is no proof |

**While it is not `absent`, the bridge refuses every pose with `"mapping": "worked_out"`**, logs it, and does not
count it as a live stream, so such poses cannot arm the robot.

**It can only do so once it has found the servo node.** ROS usually takes less than a second for that, and has been seen to take more than three
between two other nodes. Until then the bridge still says `absent`, and passes worked-out poses on while the robot is armed. What
the servo node does with them depends on the gate:

| When the servo node comes up | Then |
|---|---|
| the gate is **open** | The node does not move: it has not heard the gate closed, so it reports that it is not ready. That closes the gate, and a person has to arm again |
| the gate is **closed** | The node is ready at the first `motion_enabled` it hears, which is false. **One arm, the first, is enough to move it.** If that comes before the bridge has found the node, **worked-out poses reach real servos** until it has |

In that last case, once the bridge has found the node, no further worked-out pose passes, but the gate is not closed for it. It closes when the stream has been silent for
`stream_timeout_ms`, up to 500 ms later, and until then the joints go on towards the last pose, at most at `max_joint_speed_deg_s`.
**With `walk_from_gait` and a walk that is alive it does not close at all**: the robot stays armed and follows the walk.
So do not arm while a servo node is starting.

A servo node of another ROS domain is not seen, and does not hear the bridge either. **Anything that subscribes to `write_interval` or offers
`servo_ready` counts as a servo node**, `ros2 topic echo /write_interval` as well: until the bridge restarts it then says `present`.
The flag is the word of the sender: it keeps an honest panel from a mistake, not an attacker out.

`calibrate_mapping.py` reads the same word the other way round: it records a measurement only from a robot that says `present`.

A bridge from before this ignores `mapping`. The panel therefore sends no such pose unless it was told `absent`.

A change arrives on port 5559. Any of the four fields can be left out, but not all:

```json
{"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5, "step_length": 0.06, "step_height": 0.04}
```

The bridge refuses a message in which one of the three numbers is not above zero, and logs why. Whether the robot
takes that gait, speed or step is for the gait node to say: it refuses and logs each on its own, so
the rest of the message counts. A bridge from before the step ignores the two new fields.

There is no reply: the change is in the next messages of the walk. A sender should repeat it
until then, because ZeroMQ may lose a single message.

**Neither port moves a servo by itself.** A pose on port 5556 does, once the robot is armed, and with `walk_from_gait` the walk,
whose gait, speed and step port 5559 changes. Only the joypad gives it a direction.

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
| `walk_from_gait` | bool | `false` | Whether the walk moves the robot when Maya sends no poses. Set it with the launch argument, which also starts `hexapod_model` |
| `without_servos` | bool | `false` | Whether the robot was started without a servo node on purpose. `hexapod.launch.py` sets it from `with_servos`; leave it alone |
| `stream_timeout_ms` | int | 500 | Silence of the poses that stops the robot, and the time of [a change of source](#two-sources-of-poses) |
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
a non-finite angle, a `mapping` other than `worked_out`, and any angle outside `0`–`180`.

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
  invent them. `hexapod_gait` and `hexapod_model` do.
- **No authentication or encryption.** The link is unicast TCP on a trusted LAN.
  Anyone who can reach the port can move the robot — do not forward it.
- **No parking.** When the poses stop, the joints stay where they are; the robot does not
  go back to rest.
- **No check of the pose itself.** Nothing looks for legs that collide or a body that
  loses its balance.
- **No feedback.** Hobby servos report nothing, so nothing is published back
  about where the joints actually are.

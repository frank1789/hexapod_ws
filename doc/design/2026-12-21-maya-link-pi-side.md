# Maya link, Raspberry Pi side: design

**Status:** approved on 21 December 2026, with one change by the owner: losing the
joypad does not stop the robot. Reviewed once by an independent reader. Steps 1 to 3
are implemented. The update interval that a sender may ask for was added on 24 December
2026, and is described in [the servos](../servos.md#the-update-speed).

## Intent

The joypad, plugged into the Raspberry Pi, moves the hexapod rig in Maya on
another machine; the rig in turn drives the physical robot. The Maya half is
described in [the brief for Claude](../maya-claude-brief.md). This is the other
half: sending the joypad to Maya, and making it safe for Maya to move servos.

**Goals**

- Maya receives the complete joypad state on port 5557.
- One joypad button stops the robot, whether or not Maya is responding.
- The robot never moves without being armed, and never jumps to a pose.
- A lost stream, bridge or servo node leaves the robot holding still until re-armed.
- A lost joypad does **not**: the rig in Maya keeps driving the robot.

**Non-goals:** gait or inverse kinematics on the Pi, the RViz preview of the rig,
measuring the rig-to-servo mapping, and authentication on the two ports. The link
stays on a trusted LAN.

**It fails if** the robot can move by itself after a fault clears, or if STOP
depends on anything outside the Pi.

## What the code does today

| Today | Consequence |
|---|---|
| Any joypad input freezes the pose stream for 1.5 s | The joypad cannot drive the rig and the robot at once |
| `Joypad` publishes a button only while it is held, never its release | The existing topics cannot give Maya a complete state |
| Button names L3/R3 and L2/R2 look swapped in `joypad.cc` | They are left out of the new message |
| A pose is written in one blocking loop, 18 × 50 ms | A stop would be noticed up to 0.9 s late |
| A pose is applied at once, however far away it is | The first pose from Maya would make the robot jump |
| Nothing watches for a silent stream | The robot waits, then resumes on its own |
| The servo node homes at full speed whenever it starts, and is respawned 2 s after an I²C fault | After a fault the robot goes limp, then snaps to rest by itself |

## Approaches

**A. Gate in the bridge, limiter in the servo node (recommended).** The bridge
already receives both the joypad and the stream, so it decides *whether* the robot
may move. The servo node knows the last angle it commanded, so it decides *how
fast*. It also holds still when the bridge dies. Cost: both nodes change.

**B. Everything in the bridge.** The servo node stays as it is, but the bridge
would have to guess the starting pose, STOP would still wait for the blocking loop,
and a crashed bridge would stop nothing.

**C. Everything in Maya.** The least work on the Pi, but STOP would depend on Maya
and the network. This breaks the second goal, so it is ruled out.

## Design

```
joy_node ─▶ Joypad ─▶ joypad/state ─▶ BridgeNode ─▶ tcp 5557 ─▶ Maya
                                        │    ▲
                                        │    └────── tcp 5556 ◀─ Maya
                     motion_enabled ◀───┼───▶ joint_command
                           └────▶ ServoController ◀────┘
                                        └─▶ servo_ready ─▶ BridgeNode
```

### 1. Joypad state

New message `hexapod_msgs/msg/JoypadState`: `left_x`, `left_y`, `right_x`,
`right_y`, `l2`, `r2` as `float64`, and one `bool` for each of `cross`, `circle`,
`triangle`, `square`, `l1`, `r1`, `select`, `start`, `playstation`, `up`, `down`,
`left`, `right`. `Joypad` publishes it on `joypad/state` for every accepted `/joy`
message, about 20 Hz at rest. It holds the values after the existing remap. A `/joy`
message with too few buttons is refused, as one with too few axes already is. The
three existing topics are unchanged.

### 2. Joypad to Maya

The bridge opens a second ZeroMQ socket, a `PUB` bound to `joypad_endpoint`
(default `tcp://0.0.0.0:5557`; an empty string disables it). It sends one message for
each `joypad/state` received, in the format fixed by the brief, and never blocks.
It never repeats an old state: when the joypad goes quiet so does the socket, which
is what lets Maya stop the rig. `compose.yaml` publishes port 5557.

### 3. Motion gate

`MotionGate` replaces `OverridePolicy` in `bridge_core`: no ROS, no ZeroMQ, time
passed in.

| State | Poses | Leaves when |
|---|---|---|
| `Stopped` (at start) | dropped | armed |
| `Armed` | forwarded | STOP; stream silent for 500 ms; servo node not ready, or silent for 300 ms once seen |

- **STOP** is `playstation`. It acts for as long as it is held, and wins over
  everything else.
- **Arm** is a fresh press of `start`, which Maya must therefore leave unassigned. It
  is refused, with the reason logged, unless STOP is released, a valid pose arrived
  within the last 500 ms and the servo node, if there is one, is ready.
- **A still rig keeps sending.** Silence means a fault, so Maya sends at a steady
  20 Hz even when nothing moves. Any other sender must stay above 2 Hz.
- Services `~/arm` and `~/stop` (`std_srvs/srv/Trigger`) do the same without a
  joypad.
- **Losing the joypad while `Armed` changes nothing**, but it takes the STOP button
  with it. The bridge logs a warning, and until the joypad is back the ways to stop
  are switching off **Rig → robot** in Maya, `~/stop`, and cutting the power.
- Leaving `Armed` always needs a new arm. Nothing resumes on its own.

The bridge publishes `motion_enabled` (`std_msgs/msg/Bool`) on every change and
every 100 ms.

### 4. Servo node

- **One motor per timer tick** instead of a loop that sleeps. The interval is
  `stream_write_interval_ms`, default 50, so the servos are energised at the same
  pace as today, while a stop is noticed within about one interval. It replaces
  `write_rate_hz`.
- **Speed limit.** `MotionLimiter`, free of ROS and I²C, plans one pass over the 18
  motors at a time, from the last commanded angles towards the newest target. The
  joint with the furthest to go moves at no more than `max_joint_speed_deg_s`
  (default 30) and the others are scaled to **arrive together**, so the robot goes
  straight to the pose instead of through shapes nobody commanded. The elapsed time
  it counts is capped at 100 ms, so no step exceeds 3°.
- **Hold.** If `motion_enabled` is false, or older than 300 ms, the node abandons the
  pass and keeps the last commanded angles. The servos stay powered: cutting them
  would drop the robot.
- **The hold latches.** After a stale gate, and after any start, the node reports
  `servo_ready` false until it has received `motion_enabled` false once. The bridge
  sees that, returns to `Stopped` and logs why, so both nodes agree and only a new
  arm moves the robot. `servo_ready` (`std_msgs/msg/Bool`) is published on every
  change and every 100 ms.
- **Homing waits for the first arm** (*decision 1*). On start the outputs stay off;
  the first arm homes the robot, one motor per tick and interruptible by STOP, and
  only then approaches the rig's pose. That one homing move cannot be slowed down,
  because the node does not know where the joints are.
- `perform_startup_test` stays an explicit, off-by-default exception to the gate.

## What changes physically

- With the defaults the robot follows **more slowly** than today: one step of at
  most 3° every 0.9 s for each joint, so 90° takes about 27 s.
- Following smoothly means lowering `stream_write_interval_ms`. At 5 ms a full pass
  takes about 90 ms, and the 30°/s limit is what governs. This moves more servos at
  once and raises the current peak, so it is a **bench decision** that needs the
  servo model and the power supply rating.
- The robot stays limp at power-on until it is armed, instead of homing at once. After
  an I²C fault it still goes limp, but no longer stands up by itself.
- Pulse widths, PWM frequency and homing angles do not change.
- Nothing checks for legs colliding or for balance. The first arm of a session is
  done with the body supported.

## What changes for the user

- The robot no longer starts to follow as soon as poses arrive: it must be armed.
  This also applies to Blender and to `tools/hexapod_pose_sender.py`.
- Touching the joypad no longer freezes the robot. `playstation` does.
- `override_timeout_ms`, `thumbstick_deadzone` and their `HEXAPOD_BRIDGE_*`
  variables are removed. The new bridge parameters are `joypad_endpoint` and
  `stream_timeout_ms`, each with its variable.
- Any future source of poses, such as a gait node, has to pass the same gate.

## Tests

All run without the robot:

- `MotionGate`: every transition; STOP beating a simultaneous arm; `start` held
  down not re-arming; refusal without a stream; every timeout; a lost joypad
  leaving it `Armed`; a servo node that restarts, is never present or is not ready;
  no automatic resume.
- `MotionLimiter`: the step cap, simultaneous and exact arrival, both directions,
  hold in the middle of a pass, and a long pause not producing a jump.
- The servo latch: a stale gate and a restart both need `false` before `true` counts.
- Joypad encoding: the exact JSON the brief specifies, and refusal of non-finite
  values.
- `Joypad`: raw `/joy` to state, including releases and too few buttons.
- Loopback: a local program sends poses and reads 5557 with the servos disabled.

**Only on hardware:** that button 10 really is `playstation` and 9 `start`; that
`/joy` goes silent when the controller disconnects; the real stop delay; and the
current drawn. The first two are checked with `ros2 topic echo /joy` before the
servos are ever enabled.

## Order of work

1. `JoypadState`, and the joypad on port 5557: useful to Maya at once, moves nothing.
2. `MotionLimiter` and the servo node.
3. `MotionGate` in the bridge, with the launch, compose and documentation changes.
4. Loopback test with Maya, servos disabled.
5. Bench test, with the body supported and the power within reach.

Steps 2 and 3 are deployed together: a servo node with the gate does not move until
the bridge publishes it.

## Decisions taken by the owner

1. The robot stays limp until it is armed.
2. `playstation` is STOP and `start` arms, subject to the check on the real
   controller.
3. The rig keeps driving the robot when the joypad disconnects.

## Left to the builder

Class layout, log wording, test names, and how the two timers are arranged.

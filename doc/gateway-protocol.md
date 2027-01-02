# The gateway and its protocol

`hexapod_gateway` hands the topics of the [dashboard](dashboard.md) to viewers that have no
ROS: the web viewer in a browser, the Linux program and the Windows program, all three
exported from `src/hexapod_viewer`. It is one node and one TCP port, 8090.

| Address | Answers |
|---|---|
| `GET /` and its files | the web viewer, from `web_root` |
| `GET /ws` with an upgrade | the WebSocket described below |
| `GET /points.pts`, `GET /points.json` | [the points of a room](points-from-camera.md), from `points_file`, and the sheet that says when they were recorded; `404` without them |
| `GET /healthz` | the counters as JSON; `503` when the ROS side has been stuck for five seconds |
| anything else | `404`; a method other than `GET` gets `405` |

## What a client can do

Watch, [choose which pictures](#asking-for-a-picture) to be sent, and ask for the four
[commands](#commands) below: `stop`, `arm`, `gait_settings`, `servo_speed`. The rule of the package has two halves, and `test_gateway_node` holds both:

- **Nothing a client sends can reach `joint_command`.** Poses come from the rig or from the walk of the joypad, and the
  bridge decides whether they reach the servos, for a client as for the joypad.
- **The gateway offers the ROS graph nothing beyond the endpoints of its commands**: it calls
  `/hexapod_bridge/stop` and `/hexapod_bridge/arm_with_ticket`, and publishes `/gait/settings` and
  `/write_interval`. The names are fixed in `command_relay.cc`. The test asks the ROS graph for
  the exact list; not even `/rosout` and the parameter services that rclcpp gives every node
  are there.

With `allow_commands` false, or `HEXAPOD_GATEWAY_COMMANDS=false`, none of the four exists: the
node has subscriptions alone, and every command is refused.

Nothing asks who is there: see [SECURITY.md](../SECURITY.md).

## Version 1

The frames below are those of `src/hexapod_gateway/test/fixtures`. The C++ that writes them
and the GDScript that reads them are both tested against these files, byte for byte.

### The hello

The first frame of every connection, as text:

```json
{"type":"hello","protocol":1,"topics":[
  {"name":"colour","kind":"picture","source":"/dashboard/color/compressed","channel":1},
  {"name":"hud","kind":"text","source":"/dashboard/hud"},
  {"name":"status","kind":"text","source":"/dashboard/status"},
  {"name":"motion","kind":"text","source":"/motion_enabled"},
  {"name":"joints","kind":"text","source":"/dashboard/joint_degrees"},
  {"name":"gait","kind":"text","source":"/gait/state"},
  {"name":"track","kind":"text","source":"/dashboard/track"},
  {"name":"obstacles","kind":"text","source":"/dashboard/obstacles"},
  {"name":"gyro","kind":"text","source":"/d455/gyro/sample"},
  {"name":"accel","kind":"text","source":"/d455/accel/sample"},
  {"name":"arm_ticket","kind":"text","source":"/hexapod_bridge/arm_ticket"},
  {"name":"joypad","kind":"text","source":"/joypad/state"},
  {"name":"pose_source","kind":"text","source":"/pose_source"},
  {"name":"gait_defaults","kind":"text","source":"/gait/defaults"},
  {"name":"log","kind":"text","source":"/dashboard/log"},
  {"name":"depth","kind":"picture","source":"/dashboard/depth/compressed","channel":2,
   "optional":true,"near_m":0.3,"far_m":4.0,"aligned_to":"colour"},
  {"name":"infrared","kind":"picture","source":"/dashboard/infrared/compressed","channel":3,
   "optional":true,"aligned_to":"colour"}],
 "commands":{"allowed":true,"types":[
  {"name":"stop"},{"name":"arm"},
  {"name":"gait_settings","fields":["gait","speed","step_length","step_height"],
   "gaits":["tripod","ripple","wave"],"speed_min":0.05,"speed_max":2.0},
  {"name":"servo_speed"}]}}
```

On the wire it is one line, without the breaks. `topics` is what may come, not what is
coming: a topic nobody publishes is announced all the same. `source` is for a person to
read. A client must close the connection when `protocol` is not a number it knows, and must
ignore a topic, a channel, a field or a later frame of a `type` it does not know. The viewer takes
a `channel` that is no whole number from 0 to 255 for a broken hello, and says so.

A topic with `optional` is sent only to a client that [asked for it](#asking-for-a-picture).
`near_m` and `far_m` are the distances at the two ends of the colours of `depth`, for a legend.
`aligned_to` names the picture this one is laid over exactly; that of `depth` holds for the `obstacles` found in it, too. Without
the field, from an older gateway or with the alignment off, a viewer must take the place on `colour` for approximate. **It is said of each
picture by itself**: an older gateway has it for `depth` and not for `infrared`, and then those two do not lie on each other.

`commands` is what **this** client may ask for, with the bounds of the package that walks. A
client that may not is told `{"allowed":false,"reason":"commands_off"}` or
`{"allowed":false,"reason":"address_not_allowed"}`. `fields` are those `gait_settings` may carry; **a client
must send no other**, because the whole frame is then `malformed`. Without `fields` they are `gait` and
`speed`. **A gateway from before the commands sends
no such field, and throws away whatever it is sent without a word: a client must send nothing
that the hello did not offer.**

### Text frames

```json
{"topic":"hud","stamp_ns":1798406513123456789,"data":{"text":"ARMED\nSERVOS READY"}}
```

| Name | `data` |
|---|---|
| `hud` | `text`: [the lines of text](dashboard.md#the-lines-of-text), separated by `\n` |
| `status` | the fields of `hexapod_msgs/msg/DashboardStatus` [under their own names](dashboard.md#the-status) |
| `motion` | `enabled`: whether the bridge lets the servos move |
| `joints` | `name` and `position`, two lists of equal length: the names of the URDF, and degrees as they were commanded, 90 at rest |
| `gait` | the fields of `hexapod_msgs/msg/GaitState` under their own names, in metres and radians. `step_length` and `step_height` are those of the next foot that lifts, and `step_length_min` to `step_height_max` [the range the robot accepts](gait.md#which-steps-it-takes). `body_x`, `body_y`, `body_z`, `body_roll`, `body_pitch` and `body_yaw` are [how far the body is from its rest](gait.md#the-body); `frozen_by` is the leg, `L_front` for one, that [freezes the walk](gait.md#when-the-walk-freezes), and empty while it goes on; `tilt_from_joypad`, whether the body [follows the tilt of the joypad](gait.md#the-tilt-of-the-joypad) |
| `track` | `x` and `y`, two lists of equal length: the way walked, in metres |
| `obstacles` | the fields of `hexapod_msgs/msg/DashboardObstacles` [under their own names](dashboard.md#obstacles), without its `stamp` |
| `gyro` | `x`, `y`, `z`: the angular velocity in rad/s, in the axes of the camera: x to its right, y down, z ahead |
| `accel` | `x`, `y`, `z`: the acceleration in m/s², gravity included, in the same axes |
| `arm_ticket` | `ticket`: what an [`arm`](#commands) sent now has to carry, a whole number of 64 bits **as text**, because a client may read numbers as doubles; `valid_ms`: the longest it is worth anything, counted from when the bridge issued it. About ten times a second. **None at all means that nobody can arm**: no bridge, a silent one, or one from before the tickets |
| `joypad` | the fields of `hexapod_msgs/msg/JoypadState` under their own names: what a person does with the joypad **the robot reads**. Sticks from -1 to 1, x to the right and y away from the person; triggers from 0 to 1; buttons `true` while held. `tilt_roll` and `tilt_pitch`, in radians with the signs of the body, are [how it is held](gait.md#the-tilt-of-the-joypad), and say nothing while `tilt_known` is `false`: without a sensor, with two joypads, or when its values stood still for 3 s. Only to be looked at: no frame of a client gets onto that topic |
| `pose_source` | `text`: whose poses the bridge follows, `maya`, `walk` or `none`. About ten times a second |
| `gait_defaults` | the fields of `hexapod_msgs/msg/GaitSettings` under their own names: the `gait`, `speed`, `step_length` and `step_height` [the walk began with](gait.md#another-step-while-it-runs), whatever was changed since. Once a second. To go back to them, a client sends those it wants as a `gait_settings`; there is no command for it |
| `log` | [the log of the robot](logging.md), its last lines: `lines`, oldest first, each with `t_ms` (milliseconds since 1970), `level` (`debug`, `info`, `warn`, `error` or `fatal`), `source` and `text`. `first` is the number of the first of them, and each one after it has one more. `run` is another when the logger was started again, and the numbers then begin at 0. `file` is the name of the file they are written to, and `problem` why they are not. When something is new, twice a second at most, and every two seconds anyway |

- Numbers that are measured or calculated are rounded to a thousandth, but not the step, its range and `gait_defaults`: a client may send them back.
- `joints`, `gait`, `joypad`, `gyro` and `accel` go out at most `feed_rate_hz` times a second and `track`
  at most `track_rate_hz`: the first message after the due time passes, and those between are not
  sent. The other topics go out as they come.
- The joypad repeats its state 20 times a second, so a release always follows soon, but **a press shorter than about 70 ms can fall between two frames**.
- `log` carries the last hundred lines each time, so a frame that was missed costs nothing until more than those went by; a gap in the
  numbers says how many. Each text is cut after 400 bytes, the file has all of it. **What the nodes say goes to whoever may connect**: see
  [SECURITY.md](../SECURITY.md).
- `gyro` and `accel` are silent unless the camera runs with its IMU on, which is not the default.
- `stamp_ns` is when **the gateway received** the message, in nanoseconds since 1970. A client that reads JSON numbers as doubles loses the
  last few hundred nanoseconds.
- A number that is not finite becomes `null`, and bytes that are not UTF-8 become `U+FFFD`.

### The sign of life

```json
{"type":"alive","stamp_ns":1798406513123456789}
```

Every two seconds, `alive_period_ms`, whatever the topics do. It is no topic, so the hello does
not announce it. It says that the gateway is there, and what its clock says: with that a client
can tell how old a picture is, whatever its own clock says, as long as the clocks of the gateway
and of the camera agree. It comes from the ROS
side of the gateway, so it stops when either half hangs. The pings of the WebSocket do not do
this job, because neither a browser nor Godot shows them to a program.

### Binary frames: pictures

Twelve bytes, little-endian, and then the JPEG **exactly as the topic carried it**. The
gateway never decodes one.

| Offset | Size | Type | Holds |
|---|---|---|---|
| 0 | 1 | `uint8` | the version of the protocol, 1 |
| 1 | 1 | `uint8` | the channel, as the hello announced it; `colour` is 1, `depth` 2, `infrared` 3 |
| 2 | 2 | | zero |
| 4 | 8 | `int64` | `header.stamp` of the picture in nanoseconds: when the camera took it |
| 12 | | | the JPEG |

A picture that does not begin like a JPEG is not sent, and the log says so.

| Name | The picture |
|---|---|
| `colour` | the colour picture, 640×480, as often as the camera gives one |
| `depth` | the depth in [false colour](dashboard.md#the-previews), 320×240, or 424×240 when it is not aligned, at most five a second. **Black is no data**, and no distance is drawn black |
| `infrared` | the left infrared picture; nothing unless the camera publishes it. Aligned to `colour`: 320×240, at most five a second, a JPEG in colour, **grey where it shows something and violet, about `#602070`, where its place is not known**. Not aligned: 424×240, grey, at most ten a second |

`depth` lies over `colour` when the hello says `"aligned_to":"colour"`: scaled to the same size, a point of one is
the same point of the other. The same goes for `infrared`. With neither aligned, `depth` lies pixel on pixel over `infrared`, whose
lens it is computed in.

### Asking for a picture

```json
{"type":"watch","id":1,"topic":"depth"}
{"type":"unwatch","id":2,"topic":"depth"}
```

From the first on the client gets the topic, and from the second on no longer; a picture that was on
its way may still come after the answer. A connection begins with none of the optional topics, so a client asks again after each
one. Asking twice is the same as asking once.

- **This is no command to the robot**: nothing is published or called for it. It is taken from
  every client that may watch, also with `allow_commands` false, and no rate limits it.
- The [answer](#commands) has the form of those to the commands. `out_of_range` is a topic that is not
  optional or does not exist, `malformed` a missing or an extra field.
- **The gateway reads such a topic only while at least one client asks for it.** The node that
  makes the picture rests otherwise, and so does the camera's infrared topic. The first picture
  comes up to a second or so after the request.
- A gateway from before this announces no topic with `optional`, and an older viewer ignores
  the two it is told of and never asks, so nothing is sent to it that it could not read.

### Commands

A client sends a command as a text frame, one JSON object of 1024 bytes at most. So are the requests
[for a picture](#asking-for-a-picture), which are none.

| Command | Fields | Does |
|---|---|---|
| `{"type":"stop","id":1}` | none; whatever else is in the frame, and whatever is wrong with its `id`, is ignored | the same as `playstation`: the joints hold their last angles, and moving again needs a new arm |
| `{"type":"arm","id":2,"ticket":"13835058055282163713"}` | `ticket`: the text of the newest `arm_ticket` the client had **when the person pressed**, 1 to 20 digits | the same as a press of `start`: the bridge lets the poses of the rig reach the servos, or says why not |
| `{"type":"gait_settings","id":3,"gait":"wave","speed":0.5,"step_length":0.08,"step_height":0.04}` | at least one of the four: `gait` and `speed`, a name and a number within the bounds of the hello; `step_length` and `step_height`, in metres within the range that the feed `gait` gives | changes the walk, [the step](gait.md#another-step-while-it-runs) from the next foot that lifts, a new gait once the feet in the air are down. It needs no arm, because it moves nothing by itself; a robot that is armed and follows the walk follows the change |
| `{"type":"servo_speed","id":6,"interval_ms":200}` | a whole number of milliseconds between two motor writes; 0 is the robot's own setting | asks for another [update speed](servos.md#the-update-speed). The servo node keeps it between its floor and 1000 ms. From the factory the floor is its own setting, so a client can only make it slower |
| `{"type":"goal","id":7,"frame":"gait_odom","x":1.25,"y":-0.5,"heartbeat_ms":500}` | | **reserved, always `not_implemented`** |

`id` is a whole number from 0 to 2⁵³−1, chosen by the client. A field that is not in the table
makes the frame `malformed`, except in a `stop`.

**Every frame gets exactly one answer**, with the `id` and the name of the command; both are
`null` when they could not be read, the name also when it is not on the list. It comes before
any topic that waits, and is never replaced by a newer frame.

```json
{"type":"answer","id":2,"command":"arm","result":"accepted","detail":"armed"}
{"type":"answer","id":2,"command":"arm","result":"refused","reason":"robot_refused","detail":"no valid pose is arriving"}
```

`accepted` means for `stop` and `arm` that the bridge confirmed it, and for the other two that it
was published to somebody who listens. **What the robot then does is in `motion` and `gait`, not
in the answer.** `servo_speed` cannot be read back: the servo node does not say which it uses.

**A client that sends while a slider moves** has to stay below `command_rate_hz`, which the hello does not tell, or it gets `rate_limited`. The viewer
sends the first change at once, then one every 125 ms at most and none while the one before has no answer, always the newest value. The one
that counts, when the finger lifts, goes out at once. After a `rate_limited` it sends the value again, unless there is a newer one, for two seconds at most.
Several fields that change together go in one frame.

**A step has two checks.** What no robot could mean, not above zero, longer than 0.2 m or higher than
0.1 m, is refused as `out_of_range` at once. The range itself is the robot's and is written down in `gait.yaml` alone: the
gateway takes it from `gait/state`, the same message the client gets, and refuses a step outside it with a
`detail` such as `the robot takes a step_length from 0.02 to 0.1 m`. Nothing of such a frame is carried
out, neither the gait nor the speed in it. Before the robot has said its range the answer is
`robot_unreachable`: `/gait/settings` is a topic, so a refusal by the gait node itself would reach
nobody but its log. The gait node checks again all the same.

`detail` is for a person, and may be missing. The list of reasons is closed:

| `reason` | Because |
|---|---|
| `malformed` | no JSON object, a binary frame, or a field that is missing, unknown or of the wrong type: also an `arm` without a ticket |
| `unknown_command` | a `type` that is not in the table |
| `not_implemented` | a `type` that is reserved |
| `out_of_range` | a number outside its bounds, no such gait, or no such optional topic |
| `commands_off` | `allow_commands` is false |
| `address_not_allowed` | the client is neither on a private network nor on Tailscale, see below |
| `rate_limited` | more than `command_rate_hz` from this client, or `command_rate_total_hz` from all |
| `robot_unreachable` | nobody on the ROS graph takes this command, the bridge is one from before the tickets, the walk has not said which steps it takes, or it could not be sent |
| `no_answer` | it was sent, and the bridge did not confirm it within `answer_timeout_ms`; for an arm not before its ticket has ended |
| `robot_refused` | the bridge said no; `detail` holds its words |
| `stopped` | a stop came first |

**Who may command** is decided by the address of the other end of the TCP connection, never by a
header: loopback, `10.0.0.0/8`, `172.16.0.0/12`, `192.168.0.0/16`, IPv6 `fc00::/7` and
`fe80::/10`, and [the addresses of Tailscale](https://tailscale.com/docs/reference/reserved-ip-addresses),
`100.64.0.0/10` and `fd7a:115c:a1e0::/48`. The table is `kCommandRanges` in `peer_address.h`. Anybody
else may watch, and cannot even stop.

**A stop wins:**

- it is taken from every allowed address however many commands came before it, and no limit
  counts it;
- each one is sent to the bridge at once, by the thread that read it, also while an earlier one
  has no answer and while the ROS side of the gateway hangs;
- it is sent even when no bridge can be seen, and then answered `robot_unreachable` at once;
- an arm that is still on its way when it comes is answered `stopped`, and **the bridge refuses it
  should it arrive afterwards**;
- no arm is sent while a stop has no answer yet.

**How a late arm is refused.** The bridge hands out tickets, and the gateway passes them on as the
topic `arm_ticket`. An arm carries the one its client held at the press. The gateway checks the form
alone, and **never puts another ticket in its place**: the bridge is the only judge, and refuses with
`robot_refused`. Every stop, by whomever, and everything else that disarms the robot ends all tickets at once; without a stop one lasts for
`arm_ticket_ms` of the bridge at most, 1 s from the factory. So:

- **an arm pressed before a stop never moves the robot after it**, wherever it was held up: in the
  radio of a tablet, in a connection the viewer has long given up, in the gateway or in ROS. It does not
  matter whether the stop came from the joypad, from the same viewer or from another one;
- **`arm_ticket_ms` is the whole bound, end to end.** The bridge counts it by its own clock, from when
  it issued the ticket to when the arm reaches it. The way to the client, the time the client held it and
  the way back are all inside. No clock of another machine and no timeout of a connection comes into it;
- an arm that got `no_answer` or `stopped` cannot come true later: `no_answer` is not said before the ticket
  has ended. **It may have come true already**, when only the answer was lost: `motion` tells;
- the gateway sends nothing twice and undoes nothing, so it cannot stop a robot that somebody else
  armed in the meantime.

What a client has to do for it: send the ticket of the press and never a newer one, make none up, and **take no
ticket it held before it saw a stop or lost the connection**. The button of the viewer says `STOP`, not `START`,
and the strip why, until the next ticket comes.

**What remains.** Without a stop, an arm whose viewer has just lost its connection can still count for the rest
of `arm_ticket_ms`. And on a slow link an arm can be refused as out of date although nobody stopped: a ticket
is up to 0.6 s old when it is sent on, and what is left of the second is for the way there and back. Pressing
again helps, unless the link always takes that long; then `arm_ticket_ms` has to be longer. The tickets
bind what comes through the gateway: `start` of the joypad and a call of `~/arm` need none.

**The joypad and the clients have the same rights**, and there is no priority between them. For the
gait, its speed, the step and the update speed the last one wins, the Maya panel included. Either can stop
what the other armed; while `playstation` is held down nobody can arm. An arm sent after a stop of
the joypad is a new arm, and counts.

**A client that disconnects does not stop the robot**, and neither does one that falls silent.
Commands the gateway has read from it are carried out: an arm without an answer is not
sent again, and its ticket ends it within `arm_ticket_ms`. What stops the robot is the silence of the rig, of the
bridge or of the servo node, as [before](zeromq-bridge.md#arming-and-stopping). This is enough
only because nothing here makes the robot walk by itself: `goal` and paths will need a heartbeat
from the client and a cancel on its silence, and `heartbeat_ms` is reserved for that.

A client that is owed more than 64 answers is disconnected, after a stop behind them in the same read
was handed on; so is one that sends a frame longer than 1024 bytes, or one that breaks the WebSocket protocol.
`/healthz` counts the frames refused by the gateway itself, whatever the reason, in
`frames_discarded`, and those handed on in `commands_passed`. The log names the address behind
every command that was handed on. Stops are not limited in number, so those that come from one address
while an earlier one of the same address has no answer yet share its line.

### What a slow client gets

The newest, and never a queue. The gateway keeps **one frame a topic for each client**, and
gives it to the connection only when what went before has left. A newer one takes its place,
and `frames_dropped` of `/healthz` counts that. (`frames_overtaken` counts those replaced before
the gateway itself came to them: then the machine is busy, and no client is slow.) No client waits for another. What the kernel
holds unsent is limited to 128 KiB as well, because its own limit is megabytes: seconds of
pictures, all of them old. **What the client's own machine has already accepted cannot be
taken back**: a program that reads slower than its network delivers sees pictures that waited in
its own receive buffer, about ten seconds of them in the test below.

Measured on the LattePanda on 28 December 2026, live camera, everything on one machine, pictures
of 144 kB: a client alone got 28.4 pictures a second, and 28.4 beside one that read 0.1 MB/s,
which got 0.6 a second while `frames_dropped` rose by 900. Their median age at the fast client
was 27 ms.

### Coming and going

- A client need not send anything after the handshake. It must answer the pings of the server, which
  every WebSocket library does by itself: a client silent for 30 s is dropped.
- For the same reason a client cannot tell a dead link from a quiet one by sending. The
  viewer gives up a link on which nothing at all came for 10 s, not even the sign of life, and
  tries again after 0.5 s, then 1, 2, 4 and 8. Quiet topics are another matter: it stays
  connected and says `NO DATA`.
- While it waits, the viewer says what happened: `no answer`, `no answer, or refused`, `connected, but no hello came`,
  `what answers there is no gateway`, `the gateway speaks another protocol`,
  `the gateway fell silent`, `connection lost`. The engine does not tell a program whether nobody
  listens or the handshake got a `403` or `503`, hence the "or".
- The handshake is refused with `403` to a page of another site, or one that calls the gateway
  by a name it does not know, and with `503` past `max_clients`.
- **The topics are read from ROS only while a client is connected**, so that the
  previews and the camera rest when nobody looks. The first frame comes up to half a second
  after the hello, plus the time ROS needs to find the publisher.

### Which pages may read it

A browser says two things with the handshake: the page that asks, in `Origin`, and the name it
was reached by, in `Host`. Both must hold:

1. `Origin` is the address in `Host`: the page came from here, not from another site.
2. `Host` is an IP address, `localhost`, or a name in `allowed_hosts`, which is empty by
   default. Without this a hostile site could point its own name at the address of the robot
   once its page is open (DNS rebinding), and the first rule would hold.

The second goes for the page, its files and `/healthz` too; the `403` says what to do. **So to
open the page by a name, the Tailscale name of the station for one, that name has to be listed:**
`HEXAPOD_GATEWAY_HOSTS=station,station.local` in `.env`.

The Linux and the Windows program send no `Origin`, and connect by any name. Only the points they fetch as a page would, so those need a listed name or the IP address. This keeps other
people's web pages out, not people: whoever reaches the port can watch, and from an address that
[may command](#commands) also command.

### Not carried

- **The depth in millimetres.** `/dashboard/depth_preview` is a raw `sensor_msgs/msg/Image` of
  sixteen bits, not a JPEG, so it has no place in a binary frame of version 1. `depth` is a
  picture to look at: no distance can be read off it but by its colour.
- `joint_states` and the model of the robot, until there is a panel that shows them.
- `/dashboard/footholds`: `gait` holds the same feet, without the shapes to draw them with.

A new topic, a new channel, a new field or a new `type` keeps the version. Anything an older client would read wrongly
raises it, in `wire.h` and in `gateway_frame.gd`, with new recorded frames.

**The commands kept version 1** for that reason: they are a new field of the hello and new types.
An older viewer ignores both and still shows the camera, where a version 2 would have made it
refuse the connection; a new viewer sees an old gateway by the missing field, and says that it
takes no commands.

**`depth` and `infrared` kept it too**: two new topics, two new fields of the hello and two new
types.

**`ticket` became a field of `arm` after the commands were first written down**, and that is no
compatible change: an `arm` without it is `malformed`. The version stayed 1 because no gateway with
commands had been deployed anywhere by then. A viewer built from the days between cannot arm, and
stops as before.

**The step kept it as well**: two new fields of `gait_settings`, six of the feed `gait` and `fields`
in the hello.

| Viewer | Gateway | What happens |
|---|---|---|
| from before the step | this one | it ignores the new fields and never sends one; gait and speed work as before |
| this one | from before the step | that gateway would refuse a step as `malformed`. The hello has no `fields`, so the viewer never sends one: its two sliders are off and say why, and the rest works |

**The body kept it too**: five new fields of the feed `gait`, which a viewer that does not know them ignores.

**The tilt of the joypad kept it**: three new fields of `joypad` and one of `gait`. With a gateway from before them the guide says `NO DATA` for the tilt.

**`joypad` and `pose_source` kept it**: two new topics. With a gateway from before them the viewer shows its guide without any button lit, and
works the body of the 3D robot out from the angles, as for poses of Maya.

**`gait_defaults` kept it**: one new topic. With a gateway or a robot from before it the button that resets the step is off, and says that the robot does not
say what it started with. It is a new ROS topic of an old type, so **robot and station need not be updated together** for it.

**`log` kept it**: a new topic. With a gateway from before it the panel of the log says `NO DATA`.

**The points of a room kept it**: two files beside the page, and nothing in the WebSocket. With a gateway from before them the viewer says that this gateway has none.

**Between the programs of the robot there is no such freedom**: `GaitState` and `GaitSettings` are ROS
messages and grew, so whatever reads or writes them has to be built from the same version: `hexapod_gait`,
`hexapod_model`, `hexapod_bridge`, `hexapod_dashboard` and `hexapod_gateway`, on both machines. What an older one makes of a newer
message was not tried.

**Bridge and gateway belong together**, though they may run on two machines:

| Bridge | Gateway | Arming from a viewer |
|---|---|---|
| without tickets | this one | refused: no ticket comes, so the button never says `START`. Stopping works |
| this one | from before the tickets | **not refused, and not protected**: it calls `~/arm`, which the bridge takes without a ticket, so an arm that is held up can undo a stop |

So update the gateway first, or both at once.

## Parameters

`src/hexapod_gateway/config/gateway.yaml`; those with a name in capitals also as
environment variables, which `compose.yaml` passes on.

| Parameter | Default | Meaning |
|---|---|---|
| `port` | 8090, or `HEXAPOD_GATEWAY_PORT` | nothing else of this project uses it: the bridge has 5556 to 5559, MediaMTX 8554, 8888 and 8889 |
| `address` | `0.0.0.0`, or `HEXAPOD_GATEWAY_ADDRESS` | every interface; `127.0.0.1` keeps it to the machine |
| `allowed_hosts` | none, or `HEXAPOD_GATEWAY_HOSTS`, with commas between them | the names a browser may use beside `localhost` and an IP address, without a port; see [which pages](#which-pages-may-read-it) |
| `allow_commands` | true, or `HEXAPOD_GATEWAY_COMMANDS` | false makes the gateway read-only |
| `command_rate_hz` | 10 | commands a second from one client, 0.1 to 100; one second's worth may come at once. Stops are not counted |
| `command_rate_total_hz` | 30 | the same for all clients together |
| `answer_timeout_ms` | 1000 | how long the bridge has to confirm an arm or a stop, 100 to 10 000 |
| `alive_period_ms` | 2000 | how often the sign of life goes out, 100 to 4000 |
| `max_clients` | 8 | 1 to 64 |
| `feed_rate_hz` | 15 | the most a client gets of `joints`, `gait`, `joypad`, `gyro` and `accel` each, a second; 0.1 to 100 |
| `track_rate_hz` | 2 | the same for `track`, whose every message holds up to 500 points |
| `depth_near_m`, `depth_far_m` | 0.3, 4.0 | the ends of the colours of `depth`, which the hello tells. **They must be those `hexapod_depth_preview_node` draws with**: arguments of `hexapod.launch.py` of the same names set both |
| `depth_alignment` | true | whether the hello says that `depth` and `infrared` are aligned to `colour`. **It must be that of `hexapod_depth_preview_node`**, which does it: the argument of `hexapod.launch.py` sets both |
| `color_topic` and, for every other name in the hello, `<name>_topic` | the `source` above | the topic it is read from |
| `points_file` | none, or `HEXAPOD_GATEWAY_POINTS_FILE` | the `.pts` to serve, with its `.pts.gz` and `.json` beside it. Looked at twice a second, unlike the page |
| `web_root` | `/opt/hexapod-viewer/web` | read once, at the start |

The files of the page are read into memory when the node starts, and an address is only looked up among
them. No path is put together from what a client sent, so `..` leads nowhere.

The points are kept in memory too, and read again when one of the three files changed, by the thread of ROS and never by the one that sends a stop. Whoever is being sent the old ones
gets them whole. `ETag` is the checksum of the points, on both answers, so that a viewer can tell whether the sheet belongs to them. `Cache-Control: no-store`: they show a home, and no browser should
keep them.

## Why uWebSockets

The server needs HTTP and WebSocket on one port, and to know when a connection is full.
Everything was looked up in the baseline `vcpkg-configuration.json` pins, on 27 December 2026.

| Library | Version | Why, or why not |
|---|---|---|
| **uWebSockets**, with uSockets | 20.79.0, 0.8.8 | Apache-2.0. Headers and one small C library: the least to build, and **a Raspberry Pi builds this too**. Both on one port, one thread for every client, and it says how much a connection still holds |
| Boost.Beast | 1.91.0 | does it all, and depends on 57 Boost ports, which the Pi would have to fetch and build |
| IXWebSocket | 12.0.1 | one thread a client, and a queue to each without a limit |

On the LattePanda the two took vcpkg **5.1 s** of an image build whose dependencies took 47
minutes, 36 of them for assimp. Changing `vcpkg.json` makes that whole layer build again,
once: here that was the real price, and it will be on the Pi.

vcpkg builds uSockets without TLS and uWebSockets without compression, which is what is
wanted: a JPEG does not compress. Debian packages neither, so a build without vcpkg fetches
the same two versions.

# The gateway and its protocol

`hexapod_gateway` hands the topics of the [dashboard](dashboard.md) to viewers that have no
ROS: the web viewer in a browser, the Linux program and the Windows program, all three
exported from `src/hexapod_viewer`. It is one node and one TCP port, 8090.

| Address | Answers |
|---|---|
| `GET /` and its files | the web viewer, from `web_root` |
| `GET /ws` with an upgrade | the WebSocket described below |
| `GET /healthz` | the counters as JSON; `503` when the ROS side has been stuck for five seconds |
| anything else | `404`; a method other than `GET` gets `405` |

## What a client can do

Watch, and ask for the four [commands](#commands) below: `stop`, `arm`, `gait_settings`,
`servo_speed`. The rule of the package has two halves, and `test_gateway_node` holds both:

- **Nothing a client sends can reach `joint_command`.** Poses come from the rig alone, and the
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
  {"name":"accel","kind":"text","source":"/d455/accel/sample"}],
 "commands":{"allowed":true,"types":[
  {"name":"stop"},{"name":"arm"},
  {"name":"gait_settings","gaits":["tripod","ripple","wave"],"speed_min":0.05,"speed_max":2.0},
  {"name":"servo_speed"}]}}
```

On the wire it is one line, without the breaks. `topics` is what may come, not what is
coming: a topic nobody publishes is announced all the same. `source` is for a person to
read. A client must close the connection when `protocol` is not a number it knows, and must
ignore a topic, a channel, a field or a later frame of a `type` it does not know. The viewer takes
a `channel` that is no whole number from 0 to 255 for a broken hello, and says so.

`commands` is what **this** client may ask for, with the bounds of the package that walks. A
client that may not is told `{"allowed":false,"reason":"commands_off"}` or
`{"allowed":false,"reason":"address_not_allowed"}`. **A gateway from before the commands sends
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
| `gait` | the fields of `hexapod_msgs/msg/GaitState` under their own names, in metres and radians |
| `track` | `x` and `y`, two lists of equal length: the way walked, in metres |
| `obstacles` | the fields of `hexapod_msgs/msg/DashboardObstacles` [under their own names](dashboard.md#obstacles), without its `stamp` |
| `gyro` | `x`, `y`, `z`: the angular velocity in rad/s, in the axes of the camera: x to its right, y down, z ahead |
| `accel` | `x`, `y`, `z`: the acceleration in m/s², gravity included, in the same axes |

- Numbers that are measured or calculated are rounded to a thousandth.
- `joints`, `gait`, `gyro` and `accel` go out at most `feed_rate_hz` times a second and `track`
  at most `track_rate_hz`: the first message after the due time passes, and those between are not
  sent. The other topics go out as they come.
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
| 1 | 1 | `uint8` | the channel, as the hello announced it; `colour` is 1 |
| 2 | 2 | | zero |
| 4 | 8 | `int64` | `header.stamp` of the picture in nanoseconds: when the camera took it |
| 12 | | | the JPEG |

A picture that does not begin like a JPEG is not sent, and the log says so.

### Commands

A client sends a command as a text frame, one JSON object of 1024 bytes at most:

| Command | Fields | Does |
|---|---|---|
| `{"type":"stop","id":1}` | none; whatever else is in the frame, and whatever is wrong with its `id`, is ignored | the same as `playstation`: the joints hold their last angles, and moving again needs a new arm |
| `{"type":"arm","id":2}` | none | the same as a press of `start`: the bridge lets the poses of the rig reach the servos, or says why not |
| `{"type":"gait_settings","id":3,"gait":"wave","speed":0.5}` | `gait`, `speed`, or both: a name and a number within the bounds of the hello | changes the walk. It needs no arm, because it moves nothing by itself; a robot that is armed and follows the walk follows the change |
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
`detail` is for a person, and may be missing. The list of reasons is closed:

| `reason` | Because |
|---|---|
| `malformed` | no JSON object, a binary frame, or a field that is missing, unknown or of the wrong type |
| `unknown_command` | a `type` that is not in the table |
| `not_implemented` | a `type` that is reserved |
| `out_of_range` | a number outside its bounds, or no such gait |
| `commands_off` | `allow_commands` is false |
| `address_not_allowed` | the client is neither on a private network nor on Tailscale, see below |
| `rate_limited` | more than `command_rate_hz` from this client, or `command_rate_total_hz` from all |
| `robot_unreachable` | nobody on the ROS graph takes this command, the bridge hands out no ticket to arm with, or it could not be sent |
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

**How a late arm is refused.** The bridge hands out a ticket on `/hexapod_bridge/arm_ticket`, ten
times a second. An arm carries the newest one the gateway held when it read the client's frame, and
the bridge takes no arm from the gateway without a ticket that is still good. Every stop, by whomever, and
everything else that disarms the robot ends all tickets at once; without a stop one lasts for
`arm_ticket_ms` of the bridge at most, 1 s from the factory. So:

- an arm the gateway sent before a stop never moves the robot after it, however late it arrives;
- an arm that got `no_answer` or `stopped` cannot come true later: `no_answer` is not said before the ticket
  has ended. **It may have come true already**, when only the answer was lost: `motion` tells;
- the gateway sends nothing twice and undoes nothing, so it cannot stop a robot that somebody else
  armed in the meantime.

**What this does not cover is the way from the client to the gateway.** A frame that TCP
delivers late counts from when the gateway reads it. A viewer that lost its Wi-Fi right after
`arm` can therefore still arm the robot when it returns, also after a stop of the joypad in between.
The viewer gives such a connection up after 10 s of silence.

**The joypad and the clients have the same rights**, and there is no priority between them. For the
gait, its speed and the update speed the last one wins, the Maya panel included. Either can stop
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
every command that was handed on.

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

The Linux and the Windows program send no `Origin`, and connect by any name. This keeps other
people's web pages out, not people: whoever reaches the port can watch, and from an address that
[may command](#commands) also command.

### Not carried

- **The depth preview.** `/dashboard/depth_preview` is a raw `sensor_msgs/msg/Image` of
  sixteen bits, not a JPEG, so it has no place in a binary frame of version 1.
- `joint_states` and the model of the robot, until there is a panel that shows them.
- `/dashboard/footholds`: `gait` holds the same feet, without the shapes to draw them with.

A new topic, a new channel, a new field or a new `type` keeps the version. Anything an older client would read wrongly
raises it, in `wire.h` and in `gateway_frame.gd`, with new recorded frames.

**The commands kept version 1** for that reason: they are a new field of the hello and new types.
An older viewer ignores both and still shows the camera, where a version 2 would have made it
refuse the connection; a new viewer sees an old gateway by the missing field, and says that it
takes no commands.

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
| `feed_rate_hz` | 15 | the most a client gets of `joints`, `gait`, `gyro` and `accel` each, a second; 0.1 to 100 |
| `track_rate_hz` | 2 | the same for `track`, whose every message holds up to 500 points |
| `color_topic` and, for every other name in the hello, `<name>_topic` | the `source` above | the topic it is read from |
| `web_root` | `/opt/hexapod-viewer/web` | read once, at the start |

The files are read into memory when the node starts, and an address is only looked up among
them. No path is put together from what a client sent, so `..` leads nowhere.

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

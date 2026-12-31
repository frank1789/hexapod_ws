# The log of the robot

`hexapod_logger` listens to the whole ROS graph and writes down what happens on it, so that somebody with nothing but
a shell on the station can say what the robot did between 14:02 and 14:05. It runs in the `dashboard` service, on the station, and
hears both machines. The end of the log is in [the viewer](dashboard.md#the-log) too.

```sh
tools/robot_log/robot_log.py --from 14:02 --to 14:05      # in the checkout, on the station
tools/robot_log/robot_log.py --last 10                    # the last ten minutes
tail -f robot_logs/*.jsonl | grep '"kind":"event"'        # what happens now
```

## Reading it

`robot_log.py` needs Python 3.10 and no ROS. It reads `HEXAPOD_LOG_DIR`, or `robot_logs` in the folder it is started in, or
the files and folders it is given. A time without a date is on the day of the last line that was written. **All times are UTC**, as in
the files; `--local` takes and prints those of the machine. `--info` adds what the nodes say as info. It prints, for the span:

1. where a file begins, how many lines were lost before it, and **every pause in which nothing was logged**
2. how the robot was when the span began: armed or not, whose poses, the servo node, the walk; `null` is not known
3. everything that happened, in order: events, warnings and errors
4. each topic: its mean and its least rate, its longest pause, and how many messages were missed
5. each walk: from when to when, the gait, which way, how far and how fast, how long it was frozen and by which leg, and
   for the joints their range and their largest jump
6. the range and the largest jump of the joints in the whole span, which counts for the poses of Maya

```
Walks: 1, their way counted from the steps, not measured
  1. 22:31:44.278 to 22:32:00.578, 16.3 s, tripod then ripple
     ahead and left: +0.667 m ahead, +0.680 m left, turned +325.1 deg to the left
     way 1.702 m, 0.104 m/s on average
     largest jump between two lines: 57.31 deg of R_coxaB within 0.24 s, at 22:31:49.653
     largest jump between two messages: 54.92 deg of L_coxaB within 0.14 s, at 22:31:47.452
     joints, degrees asked for, 90 is the rest pose:
       L_coxaA     56.48 to  121.50  (65.02)
       ...
```

- **The way is counted from the steps**, as everywhere: no sensor measures where the robot is. Ahead and left are those of the
  robot as it stood when the walk began.
- **The angles are those asked for**, not those of the servos, which report none.
- `between two lines` compares the poses in the file, up to ten a second. `between two messages` is worked out by the logger over **every**
  pose it heard, so a jump that was undone 20 ms later is in it. After a pause the first pose may be far from the last one: the seconds
  beside it tell. **Both are by the time of arrival at the logger**: on a busy machine or a bad cable messages are lost or come in a bunch, and then a
  jump is larger, or its seconds are fewer, than what the bridge sent. Look at `pause s` of `/joint_command` before believing one.

## The files

`hexapod-20261230T140203123Z.jsonl`, by the time each was begun, one JSON object a line. A text comparison of `t` is a
comparison of times. Every line has

| Field | |
|---|---|
| `t` | when the logger heard of it, or when an event happened, UTC, milliseconds. An event may be found out up to a second after it happened, so `t` can go back by that much from one line to the next |
| `kind` | which of the five below it is |

**`file`**, the first line of each file. `run` is when the logger was started: files with the same one are one run. `lost` is how
many lines no file took since the file before.

```json
{"t":"2026-12-30T14:02:00.000Z","kind":"file","format":1,"run":"2026-12-30T14:02:00.000Z","lost":3}
```

**`event`**, something that changed. `event` is a fixed word to search for, `text` the same for a person, `data` its values.

```json
{"t":"2026-12-30T14:02:01.900Z","kind":"event","level":"warn","event":"stopped","source":"motion","text":"the robot stopped: STOP (playstation) was pressed","data":{"why":"STOP (playstation) was pressed"}}
```

| `source` | `event` |
|---|---|
| `motion` | `armed`; `stopped`, with `why`; `arm_refused`, with `why`; `pose_source`, whose poses are followed `now` and `before`; `first_heard_stopped` |
| `walk` | `walking_started`; `came_to_rest`, with `seconds` and `counted_m`; `gait_selected` and `gait_changed`: asked for, and walked; `walk_settings`: speed and step, once they stood still for half a second; `walk_frozen` with the `leg` that does not reach; `walk_goes_on` with `leg` and `seconds`; `body_recentred` with the buttons `held` just then; `tilt_on` and `tilt_off`: the body [follows the tilt of the joypad](gait.md#the-tilt-of-the-joypad), or no longer. **The tilt itself is not written down**: a hand never holds still, so it would be a line ten times a second for as long as the joypad is on. The roll and the pitch the body made of it are in the `data` of `/gait/state` |
| `joypad` | `button`, with `button` and `down`: every press and every release |
| `servos` | `servo_node_seen` and `servo_node_absent`: whether the graph has one, by the same two signs the bridge goes by; `servos_ready` and `servos_not_ready`: what it says of itself |
| `camera` | `camera_restarted`: its `camera_info` comes from another publisher than before |
| `topics` | `topic_silent` and `topic_back`, with `topic` and `seconds`; `topics_found`, with what is `counted` and what is `not_counted` and why; `topic_dropped`; `topic_mismatch`, `topic_never_heard`, `messages_missed` and `topic_unreadable`, see [below](#when-a-topic-cannot-be-heard) |
| `nodes` | `nodes_appeared` and `nodes_gone`, looked for every two seconds |
| `logger` | `logger_started`, `logger_ended`, `lines_left_out`; `setting_unknown`: a name in `logger.yaml` that does nothing, as `camera_info_topic`, which is the list `camera_info_topics` now |

**`log`**, a line a node wrote to `/rosout`: `stamp` is the time the node gave it, `at` the place in its source.

```json
{"t":"2026-12-30T14:02:01.000Z","kind":"log","level":"warn","source":"hexapod_bridge","text":"ARMED: the poses move the robot, from: walk","stamp":"2026-12-30T14:02:00.990Z","at":"bridge_node.cc:516"}
```

**`rates`**, every ten seconds: each topic that is counted, and how the robot is, so that every window of the log has it. `hz` over those
ten seconds; `gap_s`, the longest pause, one that has not ended included; `age_s`, since the last message, `null` when there never was one; `kb_s`, 0
for the topics whose content is read; `missed`, only when there are any: messages that were sent and did not come. A `null` in `state` is not known: never heard, or fallen silent.

```json
{"t":"2026-12-30T14:02:04.000Z","kind":"rates","period_s":10.0,"state":{"armed":null},"topics":{"/gait/state":{"hz":50.0,"gap_s":0.03,"age_s":0.01,"kb_s":0.0},"/robot_description":{"hz":0.0,"gap_s":0.0,"age_s":null,"kb_s":0.0}}}
```

**`data`**, for looking at a movement afterwards. `stamp` is the one in the message, where it has one. `messages` is how many came since the line before
was looked at.

```json
{"t":"2026-12-30T14:02:03.000Z","kind":"data","topic":"/joint_command","stamp":"2026-12-30T14:02:02.990Z","data":{"deg":{"L_coxaA":90.5},"messages":5}}
```

| `topic` | `data` |
|---|---|
| `/joint_command` | `deg`: degrees by the name of the motor, 90 at rest, as on the wire. `jump`: the largest step of a joint between two messages since the last line, over all of them, with the seconds between the two |
| `/gait/state` | the gait and its settings, `walking`, `frozen_by`; `base`: x, y in metres and the heading in radians; `body`: z in metres, roll, pitch, yaw in radians; `body_shift`: how far the arrows pushed it, ahead and to the left, in metres, in the files since 31 December 2026; the six feet. The fields are those of `GaitState.msg` |
| `/joypad/state` | `left` and `right`, the sticks; `l2` and `r2`; `held`, the names of the buttons that are down |
| `/motion_enabled` | `armed` |
| the IMU of the camera, **only with `imu_rate_hz` above 0** | `gyro` in rad/s, `accel` in m/s²: with 1, one sample a second of two hundred, to see whether it lives and how the camera hangs, not to see a movement |

A topic is written at most ten times a second, `data_rate_hz`, and only when it changed: a robot that stands still writes nothing new. Every ten seconds it is
written all the same. The last message before a silence is always there.

## What it listens to

It looks for topics every two seconds and counts every one that somebody publishes, with these exceptions, **which it never subscribes to**. Each is named in a `topics_found` event with
its reason.

| Not listened to | Why |
|---|---|
| **`write_interval`, under any namespace** | whoever reads it is a servo node to the bridge, which then refuses the worked-out poses of the Maya panel |
| **`gait/settings`, under any namespace** | the gateway tells by its readers whether there is a gait node to obey. Read here, a change of the walk would be `accepted` with nobody there. What became of it is in `gait/state` |
| pictures, compressed or not, point clouds, disparity, the metadata of the camera | reading them is the load. The camera is counted by the `camera_info` of colour and depth, which come with every picture |
| **the IMU, and any other `camera_info`** | `realsense2_camera` asks before each of these messages whether anybody reads it, and sends none if not. The logger would be the one that makes the camera send 63 messages a second of the accelerometer, over the cable. `camera_info_topics` names those that are read, colour and depth. **Of those two the logger is a constant reader over the cable**, some thirty small messages a second each; where the watchdog of the camera is off, it is the logger that makes the camera send them. `imu_rate_hz` above 0 reads the IMU all the same |
| `dashboard/obstacles` | the preview node fetches the raw depth over the cable, 24 MB/s, while anybody reads them |
| its own `dashboard/log` | |
| a topic that turned out to bring more than 500 kB a second | told with `topic_dropped`, once it was seen in the rates |
| a topic of a type that is not in the image | |

- **Counted** means: the messages are received, not taken apart. `joint_command`, `gait/state`, `joypad/state`, `motion_enabled`,
  `pose_source`, `servo_ready` and `/rosout` are read, every message of them. Of the IMU only the sample that is written is.
- `dashboard/joint_degrees` is counted and not written: it is `joint_command` once more.
- `gait/defaults`, what the walk began with, is **counted and not written**: it never changes, and what is in force is in every line of `/gait/state`. Nobody
  counts its readers. It comes once a second, so that one lost message would pass for a silence of two seconds: it is among the `irregular_topics`, and is never
  told as silent. That the gait node is gone is told by `/gait/state`.
- **A slider that is dragged** sends up to eight changes a second. They are one `walk_settings`, half a second after the last, and in between the lines of
  `/gait/state`. The line the gateway logs for each of them is in the log of its container only, and takes nothing of `rosout_lines_per_s`.
- **How a topic is asked for is settled when it is found.** Where every publisher keeps its last message for latecomers, as with `/robot_description`,
  that is asked for too; a publisher that joins the same topic later and keeps none is then not counted.
- **A topic fell silent** when it had come at least six times without a pause of two seconds, and then nothing came for two seconds. A topic that never
  kept a beat cannot be missed. The list `irregular_topics` in `config/logger.yaml` names those that only speak when there is something
  to say. The silence of `joint_command` is information and no warning while the robot is stopped.
- **`dashboard/log` is all it offers the graph.** It calls no service and offers none, and does not write to `/rosout`. A test asks the graph for the exact list.

### When a topic cannot be heard

All but `messages_missed` are in the log of the container as well.

| `event` | Means |
|---|---|
| `topic_mismatch` | a publisher offers less than the logger asks for, best effort where it asks for reliable, or another type. The middleware does not join the two, and nothing will be heard from that node. Told once for each publisher |
| `topic_never_heard` | a topic whose content is read has a publisher, and nothing came for three times the limit of a silence, six seconds. `/rosout` is left out, for a node may have nothing to say, and `joint_command` while the robot is stopped. Told once. Of `joypad/state` it is information and no warning, for that is how it is **while the joypad is off or not paired**: its node offers the topic and has nothing to pass on. Messages that are damaged look the same: the middleware drops them |
| `messages_missed` | so many messages of a topic whose content is read were sent since the last `rates` and did not come, by the numbers their publishers give them, `/rosout` included. Told with every `rates` in which there are any. **An event, or the reason of a stop, may be missing here** |
| `topic_unreadable` | reading a topic failed. The others go on, and it is tried again at each fetch. Told when it begins, and again if it fails after it worked, at most once in ten seconds, `data_repeat_s` |

A topic that is only counted is asked for as best effort: a message lost on the way is not sent again, and `missed` in the `rates` says how good the link is, no more. One that is read is
asked for as reliable, and then `missed` means that a queue was full, here or at the publisher, or that the link was broken for longer than the publisher keeps its messages.

## Where, and how much of the disk

`docker compose` writes to `./robot_logs` in the checkout, or to `HEXAPOD_LOG_DIR` in `.env`. The folder has to belong to user 1000, the one of
the image. **One Docker made itself belongs to root**, and then the viewer and `docker logs hexapod-dashboard` say that nothing is written:

```sh
mkdir -p /somewhere/robot && sudo chown 1000 /somewhere/robot
```

Without the container, `ros2 launch hexapod_logger hexapod_logger.launch.py` writes to `~/.ros/hexapod_log`, or to `HEXAPOD_LOGGER_DIRECTORY`.

| Parameter of `config/logger.yaml` | Default | Why |
|---|---|---|
| `file_mb` | 20 | small enough to copy and to search |
| `file_hours` | 24 | a day at most in one file |
| `total_mb` | **1000**, `HEXAPOD_LOG_TOTAL_MB` | the cap: the oldest file is deleted before a new one is begun, so all of them together never take more. **Not below 40**, room for two files of `file_mb`: with less the logger ends with an error, again and again |
| `keep_days` | 30 | a file nobody wrote to for so long is deleted, the next time a file is begun |
| `min_free_mb` | 2000 | with less left on the disk, whoever filled it, nothing is written |
| `data_rate_hz` | 10, `HEXAPOD_LOG_DATA_RATE_HZ` | the feet are in the air for some tenths of a second |
| `imu_rate_hz` | **0**, not at all | the camera sends its samples only for whoever reads them, see above |
| `rosout_info` | true | warnings and errors are written in any case |
| `rosout_lines_per_s` | 50 | of one node; how many were left out is written |

**What it costs**, measured on 31 December 2026 on the station (Intel N5105): the CPU time of the process over 40 s. The graph was one of its own with made-up
publishers, at the rates and sizes of the live one of that day: 21 topics that speak, 680 messages a second, of them 200 of the gyroscope, 63 of the accelerometer
and 90 `camera_info`. "Before" is the logger of the day before, which was woken for every message.

| Share of one core | Before | Now, as shipped | Now, with the IMU |
|---|---|---|---|
| Standing still | 9.7 to 9.9 % | **1.7 to 2.0 %** | 2.6 % |
| The same, every topic by UDP, as those of the robot come | 12.5 % | **1.9 %** | 2.9 % |
| Walking all the time | 13.0 % | **2.1 %** | not measured |
| Nothing on the graph | 0.1 % | 0.1 % | |

It takes 30 MB of memory, as before, and writes 0.8 MB an hour standing still and 31 MB an hour walking. So 1 GB holds more than 30 hours of walking without a pause; standing still, the 30
days end first.

What each kind of topic adds, with the IMU on, from leaving it out; good to about 0.2 %:

| | Messages a second | Before | Now |
|---|---|---|---|
| IMU | 263 | 4.4 % | 0.8 % |
| `gait/state`, `gait/joint_angles` | 100 | 1.7 % | 0.3 % |
| `joy` and `joypad/*` | 108 | 1.7 % | 0.4 % |
| `dashboard/*`, `joint_states`, `tf` | 100 | 1.9 % | 0.3 % |
| `camera_info`, three of them | 90 | 1.8 % | 0.1 % |
| `motion_enabled`, `pose_source`, `arm_ticket` | 30 | 0.8 % | below what can be told |

- **What is left is receiving**: 1.2 to 1.5 % is the thread of Fast DDS that takes each message off the network, 0.3 % all the logger does itself. Only fewer messages make it less.
- **It was the waking, not the work.** Three quarters went into waking the node for each message. Now no message does: every 100 ms the queues of all topics are emptied at once,
  each message with the time it came at, in the order they came. An event is told up to a tenth of a second later, with the right time.
- **On the live graph the version before took 11.6 %** on 31 December, ten minutes after its start, and 16.8 % on average since it; 21.5 % was seen in its first minutes, and why it was
  more then is not known. **The new one was not measured there.**

It deletes only files whose names it could have given. When a line cannot be written, the robot and the dashboard go on: the logger is a process of its own. It says so
in the log of its container and in the viewer, tries again every five seconds, and writes into the head of the next file how many lines were lost. When it is stopped it first writes what had come until then. The last second may be missing
after a power cut: lines are handed to the system once a second, and the system writes them when it likes.

## What it does not tell

- **Nothing before it was started**, and nothing while the station was off. The Pi keeps no log of its own but that of Docker.
- **What did not cross the cable.** With the link broken every topic of the robot falls silent at once, and that is all the log can say.
- **What a node says on its way out** may not arrive. `docker logs` has it.
- **Who armed or stopped through port 8090.** The gateway does not write to `/rosout`, so that it offers the graph nothing; the address is in `docker logs hexapod-dashboard`.
  A stop of a client is `on request`, as the bridge has it.
- **The word of the bridge for the servos, `unknown`, `absent` or `present`.** It goes out on port 5558 only and is on no ROS topic. The log has
  what the bridge goes by, whether a servo node is seen on the graph; that the robot was started without one on purpose is not in it.
- **A press of a button shorter than the 50 ms between two states of the joypad.** The robot does not see it either.
- That a servo moved, or where the robot is: nothing on it measures either.

Whoever can reach port 8090 can read the last hundred lines, see [SECURITY.md](../SECURITY.md).

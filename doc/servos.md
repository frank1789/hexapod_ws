# The servos

The robot has eighteen **Hextronik HXT12K** servos, sold by HobbyKing. The owner of the
robot identifies them as "HXT12K Hi Speed".

**No data sheet from the manufacturer was found.** The figures below come from a shop and
from a hobby database, read on 24 December 2026. They disagree, and none of them is a
measurement. Do not size a fuse, a cable or a pulse range on them.

- [What is published](#what-is-published)
- [What is not published](#what-is-not-published)
- [What it means for this robot](#what-it-means-for-this-robot)
- [The update speed](#the-update-speed)
- [On the bench](#on-the-bench)

## What is published

| | Shop listing [1] | Servo Database [2] |
|---|---|---|
| Speed at 4.8 V | 0.20 s/60° (300°/s) | 0.17 s/60° (353°/s) |
| Speed at 6 V | 0.16 s/60° (375°/s) | 0.13 s/60° (462°/s) |
| Torque at 4.8 V | 9.4 kg·cm | 12.96 kg·cm |
| Torque at 6 V | 11.0 kg·cm | 14.98 kg·cm |
| Supply voltage | "4.8v / 6v", and "Input: 5~7v" | 4.8 to 7.2 V |
| Current at idle | not stated | 9 mA |
| Pulse range | not stated | **1100 to 1900 µs, 1500 µs neutral** |
| Travel | not stated | **90°** |
| Dead band | not stated | 4 µs |
| Type | digital | digital |
| Motor | "Brushless" | 3-pole |
| Gears, spline | metal, 25 teeth | metal, 25 teeth |
| Weight | 55 g | 47.9 g |
| Size | 40.7 × 19.7 × 42.9 mm | 39.6 × 20.1 × 38.1 mm |

1. [RC World](https://www.rcworld.co.za/mobile/product_details.php?proid=205), under the
   title "HXT12K Metal Gear Servo 25T 11kg / 0.16sec / 55g". The titles of HobbyKing and
   of other shops give the same speed and weight, but their pages could not be read.
2. [Servo Database](https://servodatabase.com/servo/hextronik/hxt12k), which says that part
   of its data comes from its users "with the help of AI".

Neither source mentions a "Hi Speed" version. The database lists a faster and stronger
servo than the shop does, so two versions may exist under one name; that is a guess.
The label on the servo itself settles it.

## What is not published

- **The current**, running or stalled. Nobody states it, and it decides everything about
  the update speed. It has to be measured.
- **The end stops**: at which pulse this servo reaches its mechanical limit.
- **The pulse frequency** it accepts. The robot uses 50 Hz, which any hobby servo takes.

## What it means for this robot

**The pulse range needs checking first.** The robot maps 0-180° onto 650-2350 µs, which is
wider than the 1100-1900 µs in the database. If the database is right, the ends of that
range ask the servo for a place it cannot reach: it stalls there, draws its full current
and heats up. The rest angles are well inside: 45° is 1075 µs and 90° is 1500 µs. Until
one servo has been tested, avoid commanding angles near 0° and 180°. The limits in the
configuration have **not** been changed: that is a decision for the bench.

**The speed limit leaves a wide margin.** The slowest published figure is 300°/s, unloaded.
The robot moves a joint at 30°/s at most (`max_joint_speed_deg_s`), a tenth of that.

**The supply is 5 V**, inside the published range and near its lower end, so expect the
4.8 V column rather than the 6 V one.

**One step of the PWM board is about half a degree**: 4.9 µs, at 50 Hz and 12 bits. The
servo can resolve about that much, if the 4 µs dead band is right.

## The update speed

The robot writes one motor at a time. The time between two motors is the update interval,
and a pass over all eighteen takes eighteen times as long. Three values decide how the
robot follows a pose:

| Where | Name | Default | What it does |
|---|---|---|---|
| Raspberry Pi | `stream_write_interval_ms`, or `HEXAPOD_SERVO_WRITE_INTERVAL_MS` | 50 ms | The interval when nobody asks for another |
| Raspberry Pi | `min_write_interval_ms`, or `HEXAPOD_SERVO_MIN_WRITE_INTERVAL_MS` | 0 | The shortest interval a sender may ask for. 0 means the value above |
| Raspberry Pi | `max_joint_speed_deg_s`, or `HEXAPOD_SERVO_MAX_JOINT_SPEED_DEG_S` | 30°/s | The speed limit of a joint |
| Sender | `write_interval_ms` in the [ZeroMQ message](zeromq-bridge.md#the-message-format) | absent | Asks for an interval, 1 to 1000 ms |

In Maya the last one is **Robot update interval** in the panel. In Python it is an argument:

```python
sender.send(pose, write_interval_ms=20)
```

**With the defaults a sender can only slow the robot down.** Port 5556 has no
authentication, so the network does not get to choose how many servos start at once. To
tune from Maya during a bench session, lower the floor on the Raspberry Pi first:

```sh
HEXAPOD_SERVO_MIN_WRITE_INTERVAL_MS=5 docker compose --profile robot up -d motion
```

A request below the floor is raised to it, and the servo node logs both values.

### What it was measured to do

Measured on 24 December 2026 with `tools/servo_bench/bench.py`, on the Raspberry Pi of the
robot. The two real nodes ran against **simulated** boards, which take as long to answer as
a 100 kHz bus. All 18 joints were moving. Two runs, the worse one shown; another build was
loading the machine, with a load average of about 7.

| Interval | A pass over 18 motors | 99% of the gaps below | Speed of a joint | 90° takes |
|---|---|---|---|---|
| 50 ms (default) | 900 ms | 65 ms | 3.4°/s | about 27 s |
| 20 ms | 360 ms | 28 ms | 8.6°/s | about 11 s |
| 10 ms | 180 ms | 17 ms | 16.8°/s | about 5.4 s |
| 5 ms | 100 ms | 20 ms | 28.7°/s | about 3 s |

The last column is calculated from the others. No step was larger than 3°, give or take one
count of the PWM, and the last write came at most 9 ms after a stop was confirmed. Above
5 ms the length of the pass is what limits the speed; at 5 ms it is the 30°/s limit, so a
shorter interval would gain nothing.

**The walk asks for more than this.** At 100 % its joints turn at up to about 500°/s, and the limit is 30°/s:
[followed without Maya](gait.md#without-maya), the servos would lag far behind.
Nothing slows the walk down for them yet, and no limit was changed for it.

These are the angles **commanded**. Nothing here says that the servos follow, or what
current they draw.

## On the bench

Support the body with the legs clear of the ground, and keep the power switch within
reach. Do the steps in this order:

- [ ] Read the label of a servo and the maximum current of the power supply. Write both here
- [ ] With one servo off the robot, move the pulse outwards from 1500 µs in small steps and
      note where it stops turning or starts to buzz. Set `min_pulse_width_us` and
      `max_pulse_width_us` inside those points
- [ ] Measure the current of one servo: still, moving, and held for an instant against a stop
- [ ] Arm the robot at 50 ms and measure the total current while it follows a slow pose
- [ ] Repeat at 20, 10 and 5 ms. Stop when the peak comes near what the supply allows, or
      when a servo gets hot
- [ ] Write the interval that passed into `servoconfiguration.yaml`

| Interval | Peak current | Servo temperature | Result |
|---|---|---|---|
| 50 ms | | | |
| 20 ms | | | |
| 10 ms | | | |
| 5 ms | | | |

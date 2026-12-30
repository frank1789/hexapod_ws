# Seeing: the camera, detection, SLAM and splats

What the RealSense D455 delivers on this robot today, and what can be built on it:
recognising people and objects, visual SLAM, and keeping a place as a Gaussian splat.
Nothing past the camera itself is implemented. Checked on 24 December 2026 on the Pi; the
measurements on the LattePanda and the IMU on a PC were added on 27 December 2026.

- [In short](#in-short)
- [The camera, as measured](#the-camera-as-measured)
- [Recognising people and objects](#recognising-people-and-objects)
- [Visual SLAM](#visual-slam)
- [Remembering a place with Gaussian splatting](#remembering-a-place-with-gaussian-splatting)
- [Which hardware would change the answer](#which-hardware-would-change-the-answer)
- [Order of work](#order-of-work)
- [Sources](#sources)

## In short

The robot has a **Raspberry Pi 4 Model B with 8 GB**.

| Goal | On this Pi 4 | Proposal |
|---|---|---|
| Colour and depth at 30 Hz, the default | Yes, on a USB 3 port | Done |
| The IMU of the camera in ROS | No: its kernel does not show it | On a PC it works, with `compose.imu.yaml` |
| People and objects | Yes, at about 5 detections a second | EfficientDet-Lite0 on LiteRT, in a ROS node |
| Recording and alerts, as Frigate does | Not on the Pi | Frigate on another machine, reading the RTSP stream |
| Visual SLAM | Not proven: a Pi 5 is already short of real time | RTAB-Map, first on recordings on a workstation |
| Making a splat | No: it needs a graphics card | Record on the robot, train on a workstation |

## The camera, as measured

Pi 4 Model B Rev 1.4, 8 GB, Raspberry Pi OS Bookworm on the host, and the `hexapod`
container, which was one service then, with `realsense2_camera` 4.59.1 and librealsense
2.59.1. Measured on 24 December 2026.

| Check | Result |
|---|---|
| USB link | 5000 Mb/s, reported as USB 3.2 |
| Colour, 640×480 | 30.0 Hz over 12 s, longest gap 33 ms |
| Depth, 848×480 | 29.8 Hz, longest gap 67 ms, 2 late frames of 359 |
| Depth aligned to colour | 29.8 Hz, longest gap 67 ms |
| Depth pixels with a value | 85 to 87 % in one indoor scene |
| RTSP colour stream | H.264, 640×480, 30 fps |
| CPU of the camera node | 39 to 61 % of one core |
| Temperature and power | 63 °C, no throttling |
| IMU | Works, but **not available in ROS on the Pi**, see below |

The rates come from the time stamps in `camera_info`. A Python subscriber to the images
loses frames when the Pi is busy: the same camera looked like 17 to 24 Hz that way. The
accuracy of the depth was not checked against a known distance.

Depth aligned to colour was always on when this was measured. It is off by default since
27 December 2026, see below.

### What the camera publishes, and the switches

The `camera` service reads the sensor and publishes what it reads: no alignment and no
encoding. Whoever wants a picture made smaller or lighter does that work on the station,
see [the previews](dashboard.md#the-previews) and [streaming](camera-streaming.md).

| Topic | Picture | Size |
|---|---|---|
| `/d455/color/image_raw` | 640×480, `rgb8`, 30 Hz | 27.6 MB/s |
| `/d455/depth/image_rect_raw` | 848×480, `16UC1` in millimetres, 30 Hz | 24.4 MB/s |

Size and rate are the defaults, and [can be set](#the-profiles). The MB/s are worked out from the dimensions. What that means between two machines is in
[running in a container](docker.md#what-crosses-the-link). With the
camera on the Pi they reach the station raw, over a cable, since 29 December 2026: 30 colour pictures a second at the
dashboard, and 22.6 of colour, 27.0 of depth and 29.9 of infrared when a second reader takes all three and the cable is
full, see [measured](docker.md#raw-pictures-measured).

Three switches add to that, all **off by default**:

| In `compose.yaml` | `hexapod.launch.py` | `realsense_d455.launch.py` | Adds |
|---|---|---|---|
| `HEXAPOD_WITH_ALIGNED_DEPTH` | `with_aligned_depth` | `align_depth` | `/d455/aligned_depth_to_color`, depth warped onto the colour picture |
| `HEXAPOD_WITH_INFRARED` | `with_infrared` | `enable_infrared` | the left infrared picture, which the depth is computed from |
| `HEXAPOD_WITH_IMU` | `with_imu` | `enable_imu` | the gyroscope and the accelerometer, see [below](#on-a-pc-the-imu-through-the-kernel) |

The infrared picture is what the layer [`IR`](dashboard.md#the-layers-of-the-camera) of the
viewer shows. It is computed in the camera anyway, so publishing it adds 12 MB/s to the USB link and no work to the lens.

Aligned depth was always on until 27 December 2026. It is work done inside the camera
node, on the machine that holds the camera, for every picture and whether or not anybody
reads the result. The dashboard does not need it: the station
[lays the depth over the colour picture itself](#laying-the-depth-over-the-colour-picture), for its own small
preview and only while somebody looks.

The launch file names the gyroscope and the accelerometer in both cases, never leaving
them to the default of the node. The reason is under [the IMU on a PC](#on-a-pc-the-imu-through-the-kernel).

### Laying the depth over the colour picture

The depth is computed in the picture of the left infrared lens. The colour lens sits 59 mm beside it and sees
another field, so a pixel of one is not the same pixel of the other, and how far off it is depends on the
distance. `DepthAlignment` in `hexapod_perception` works out the depth the colour lens would have seen, for the
[depth preview](dashboard.md#the-previews), after the decimation. For two opposite corners of each pixel with a distance:

1. back into space, with the focal lengths and the centre of the depth lens;
2. turned and moved into the frame of the colour lens;
3. onto the colour picture, distortion of the lens included;
4. the rectangle between them gets the distance, and where several meet **the nearest wins**. One that leaves the picture
   is dropped.

**The two lenses do not see the same field.** The depth lens sees more to the sides, which is lost, and less up and
down: by the calibration, about 35 rows at the top and 20 at the bottom of a colour picture of 480 never have a depth. The 35 were
seen on the recorded pictures as well.

Other pixels nothing landed on stay 0 too, no data: at the edge of a near thing the colour lens sees past it to a place the
depth lens did not. The distance written is the depth the camera gave, not the one from the colour lens, as in librealsense;
the two differ by the 0.3 mm the lenses are apart in depth, and by the slight tilt.

The calibration comes from three topics of the camera node, which it publishes without being asked:
`/d455/depth/camera_info`, `/d455/color/camera_info` and `/d455/extrinsics/depth_to_color`, the last once and kept for who
comes later. What the source of librealsense 2.59.2 and of the node 4.59.2 says about them:

- **`depth_to_color` takes a point from the depth lens to the colour lens**, in metres, and its rotation is written
  **by columns**, unlike the matrices of ROS.
- **Without a calibration between the lenses the node sends the identity and no distance on that topic**, and says so in its own
  log only ("using unity as default"). That is refused, with an error, and nothing is published: the depth would lie 6 cm off.
- The depth picture is rectified, its five coefficients are 0. A depth lens with any other is refused.
- `camera_info` says `plumb_bob` for every Brown-Conrady model, also for the *inverse* one the colour stream of the D455
  has. librealsense projects with its coefficients as they are, and so does this.

**It does not match the aligned depth of the camera node pixel by pixel, on purpose.** The vectorised code the node runs,
on a PC and on the Pi alike, leaves out the distortion of the colour lens for this model; the plain code beside it
does not. Compared at full size on four pictures of 29 December 2026: without the distortion 99.3 to 99.5 % of the pixels
both have are within 1 mm or 1 % of the official ones, with it 79 %. Which is closer to the colour picture was tried
with the dots of the projector, which show in both the infrared and the colour picture: with the distortion they
match better, most of all away from the centre. The best match was at a little over half its strength, so an
error of the order of a pixel or two of 640 may remain near the edge.

### The infrared picture with it

The depth is computed in the picture of the left infrared lens: `/d455/extrinsics/depth_to_infra1` is the identity, and the two
`camera_info` held the same size and the same numbers on 30 December 2026. Pixel for pixel they are one grid, so an infrared pixel
lies on the colour picture where the depth of the same pixel lies, and where two meet the one of the nearer thing shows.
`DepthAlignment::AlignInfrared` takes the places Align() has just worked out; no sum is done twice. The camera node has no option for it: it
aligns the depth to other pictures only.

- **Both have to be of one moment.** The camera gives them one stamp: 587 of 587 in 20 s at the station, the
  infrared first in 586. The preview node pairs by it, exactly.
- **Without a depth there is no place, and the picture has a hole**, drawn in violet. In three pictures of a room those were
  40 % of the pixels, among them a whole table top close to the camera, burnt out white in the infrared.
  Of these pictures the node and a second version of the sum, in Python, agreed on every hole and every grey.
- **Filling the holes was tried and dropped**: with the distance of the farther neighbour on the row, as is usual, that table top landed
  far from where the colour picture shows it, because its neighbours are the wall behind. That is a guess, wrong where it matters most, and
  tinting it would not have made it right. Whoever wants the whole picture switches the alignment off.

### The depth preset

How the camera computes the depth: which pixels it dares to give a distance. `depth_preset` of
`realsense_d455.launch.py` and of `hexapod.launch.py`, `HEXAPOD_DEPTH_PRESET` in `.env`:

| Name | Number in the camera node | Intel's name |
|---|---|---|
| **`as_is`**, the default | none is sent | whatever the camera has. After a start that is 0, `Custom`: read on 28 December 2026, right after the watchdog had restarted the camera twice |
| `default` | 1 | Default |
| `hand` | 2 | Hand |
| `high_accuracy` | 3 | High Accuracy: fewer pixels, the sure ones |
| `high_density` | 4 | High Density: more pixels, more of them wrong |
| `medium_density` | 5 | Medium Density |
| `edge_enhancement` | 7 | Edge Enhancement |

The numbers are those this D455 lists for `depth_module.visual_preset`, with `realsense2_camera`
4.59.2 on 28 December 2026. **Any other word ends the launch**, and in the container the service, with
the names in the log. `Custom`, 0, is no choice: it stands for settings made by hand.

A preset set at run time, with `ros2 param set`, is gone when the camera starts again, and the
watchdog may start it at any time. Hence the variable:

```sh
echo HEXAPOD_DEPTH_PRESET=high_density >> .env && docker compose up -d camera
docker exec hexapod-camera bash -c \
  'source /opt/ros/$ROS_DISTRO/setup.bash && ros2 param get /d455 depth_module.visual_preset'   # 4
```

With High Density set at run time 44.0 % of the pixels of the depth had a value, over 317 pictures
of one room, on 28 December 2026. **That is a figure for that room**: compare two presets only with the camera
unmoved. **The variable takes effect at the start**: on 29 December 2026 the camera, recreated with
`HEXAPOD_DEPTH_PRESET=high_density`, read 4 back. In `realsense2_camera` 4.59.2 it goes this way: `Parameters::setParam()`
in `src/dynamic_params.cpp` calls the setter of the option when the value the node was started with is not the
one the camera has, and `SensorParams::set_parameter()` in `src/sensor_params.cpp` then sets it on the sensor.

### The profiles

The size and the rate of the pictures, width x height x pictures a second. `HEXAPOD_DEPTH_PROFILE` and
`HEXAPOD_COLOR_PROFILE` in `.env`, `depth_profile` and `color_profile` of `realsense_d455.launch.py` and
`hexapod.launch.py`. The defaults, `848x480x30` and `640x480x30`, are what the camera always ran at.

| Size | Depth and infrared, pictures a second | Colour, pictures a second |
|---|---|---|
| 1280x800 | | 5, 10, 15, 30 |
| 1280x720 | 5, 15, 30 | 5, 10, 15, 30 |
| 848x480 | 5, 15, **30**, 60, 90 | 5, 15, 30, 60 |
| 848x100 | 100 | |
| 640x480 | 5, 15, 30, 60, 90 | 5, 15, **30**, 60 |
| 640x360, 480x270, 424x240 | 5, 15, 30, 60, 90 | 5, 15, 30, 60, 90 |
| 256x144 | 90, with the infrared off | |

That is the list of this D455 itself, on USB 3, from `ros2 param describe` of the camera node 4.59.2 and
from `rs-enumerate-devices` on 28 December 2026. **Any other profile ends the launch**, with the list in the log:
the node would log one line and stream its own default. The list is that of USB 3; [on USB 2](#use-a-blue-usb-3-port) the
camera has fewer, and that is not checked. Of these only 848x480 at 15 and 30 with the colour at 640x480x30 was run here.

**The infrared has the profile of the depth, and there is no variable for it**, because the camera does not take
another. Both were tried on 28 December 2026, 20 s each:

| Depth | Infrared | What came |
|---|---|---|
| 848x480x15 | 848x480x30 | the node logged 15 for the depth, and 28 a second arrived |
| 848x480x15 | 640x480x15 | the depth at 14, no infrared at all, and `overflow video frame detected` every 1.5 s |

What reads the rate:

| Who | With a slower camera |
|---|---|
| the streaming | ffmpeg dates the pictures by a rate it is told, now that of the profile. Its node warns when it takes pictures at a rate more than a quarter off that, which a slow encoder causes too. **On two machines set the same two variables on the station** |
| the preview of the depth, at most 5 a second | from 15 a second 3.75 to 5; from 5 a second 2.5 to 5 |
| the infrared of the viewer, at most 10 a second, not aligned | from 30 a second 7.5 to 10; from 15 a second 7.5; from 5 a second 5 |
| the watchdog, 15 s; `NOT LIVE` of the viewer and the silence of the dashboard, 1 s | nothing: at the slowest rate, 5, a picture comes every 0.2 s, and a preview at the latest after 0.4 s |
| the rates in the viewer and in `dashboard/hud` | they are counted, not assumed |

### On a LattePanda 3 Delta

Measured on 27 December 2026: x86-64, Celeron N5105, Ubuntu 26.04, kernel 7.0, in a
privileged test container, with `realsense2_camera` 4.59.1 and librealsense 2.59.1, and the
D455 on firmware 5.17.3.10 on USB 3.2.

| Check | Result |
|---|---|
| Colour, 640×480 | 30.0 Hz, no picture lost |
| Depth, 848×480 | 29.1 Hz, 23 of 745 pictures lost |
| Infrared, left and right, with everything else on | 27.4 Hz |
| Gyroscope | 200.1 Hz; at rest within 0.002 rad/s of zero |
| Accelerometer | 63.6 Hz; 9.40 to 9.43 m/s² at rest |
| Depth pixels with a value | 90.8 % |
| Clean starts | 9 of 9 |

- **Every figure here is pessimistic.** The processor was held at 400 MHz of its 2900 by a
  thermal limit for the whole session: the package was at 85 to 89 °C while drawing 3.8 W.
  That is a cooling problem of this unit, for its owner to inspect, not a property of the
  board.
- The accelerometer reads 4 % low: gravity is 9.81 m/s². The camera holds no IMU
  calibration.
- A privileged container is not what `compose.yaml` runs. The four services as they are
  deployed were run on this machine later that day: all started, and the camera's pictures
  reached the dashboard and the streams. The figures are in
  [running in a container](docker.md#all-four-on-one-machine-measured).
- **librealsense 2.59.2**, which the rebuilt image carries, works with the D455: the node
  comes up, colour at 30 Hz. The other rows of the table were not measured again with it.
- At one restart the node logged `ERROR ... get_dev_capabilities: Cannot open '/dev/video1'`
  once and came up regardless: the camera enumerates again on `initial_reset`. Seen once,
  harmless so far.
- **The infrared switch works**: with `HEXAPOD_WITH_INFRARED=true`,
  `/d455/infra1/image_rect_raw/compressed` arrived at 30.0 messages a second, 3.40 MB/s, with a
  median delay of 17 ms.

The kernel says three things about this camera that are not faults:
`uvcvideo: Unknown video format`,
`UVC non compliance: permanently disabling control ... Region of Interest` and
`hid-sensor-hub: No report with id 0xffffffff found`.

### A camera that stops

**What happened, the first time.** On 27 December 2026, on the LattePanda and with the
single container of the time, the D455 logged

```
Hardware Notification: Incomplete video frame detected! Size 213768 out of 814335 bytes (26%) ... Frame Corrupted
```

twice, the second at 38 %, and then delivered no picture for about 49 minutes.
`realsense2_camera_node` stayed up at 2 % of a core and logged nothing more. The bridge
of the dashboard and the RTSP node simply waited.

**What happened, the second time.** The same afternoon, with the four services and the
watchdog running, the camera stalled for real, and the watchdog worked, but late:

| When | What |
|---|---|
| 16:32 to 17:18 | 61 `Incomplete video frame detected` warnings |
| about 17:02 | the **colour** stream stopped; the depth went on |
| | the watchdog, which watched the depth alone, said nothing for a quarter of an hour |
| 17:18:07 | the depth stopped too; the watchdog logged its FATAL, the container restarted, and the camera came back by itself |

So one stream can stop while the other goes on, and a watchdog on one of them does not
see it. It watches both now, see below.

**What happened to the IMU.** On 30 December 2026, on the Pi, the IMU went silent 4 h 43 min after the `camera` service had
started, while the pictures went on. librealsense logged `iio_hid_sensor: Frames didn't arrived within the predefined
interval` every 5 s; the kernel log had no USB event, and the HID modules were loaded. The watchdog listened to the pictures alone, so
nothing restarted the camera until the owner saw it on the dashboard. Recreating the service brought the IMU
back. **The cause is unknown.** With the IMU on the watchdog listens to the gyroscope too now.

**The cause is not established.** The first stall happened while the machine, held at
400 MHz by its thermal limit, was also compiling, and that the USB reader was starved of
CPU was the guess. **The second weakens it**: that afternoon the processor ran at 1.5 to
2.2 GHz, no longer throttled. **The first was not a replug**: the kernel log shows no
disconnect and no reset of the camera, `usb 2-5`, between 12:29 and the end of the stall.
Neither was seen on the Pi, where the camera has not run since the split. **On 28 December 2026 stalls came beside a
compilation and stayed away with priority in runs of five minutes, and one came with priority that night**, see [below](#priority-and-rate-measured); that a shortage of processor time caused
these two fits that and is not proven.

**What the robot does about it.** `hexapod_camera_watchdog_node` listens to the
`camera_info` of **both streams** — its parameter `topics`, a list, by default
`/d455/depth/camera_info` and `/d455/color/camera_info` — and exits when pictures that
were arriving **on either** stop for `timeout_s`. Each stream is watched by itself, and
one that never delivered is not watched, so a camera started with one stream switched off
does not trip it. Until the second stall the parameter was `topic`, the depth alone.

**With `enable_imu:=true` it listens to the gyroscope as well**, `/d455/gyro/sample`, its parameter `imu_topics`: a list of its own,
because these are `sensor_msgs/msg/Imu` and ROS joins no reader to a topic of another type. There is no light topic to
listen to instead: `imu_info` is not sent with the samples. The same rule holds, so an IMU that never came up ends nothing.

- **A gyroscope that stops takes the pictures with it**, for the half minute the camera takes to come back.
- **The accelerometer is not watched.** Where a pause of the IMU was recorded, [on the Pi](#the-imu), both paused
  together, so it would add another way to end the service and no known case. If it ever stops alone, it is one more name in `imu_topics`.
- The pauses of two seconds seen there are well below the 15 s.
- **It costs more than the pictures**: with samples at 200 Hz the watchdog took 5.1 % of a core of the LattePanda over 10 s, and 0.8 and 0.9 %
  without. Not measured on the Pi.
- Tried on 30 December 2026 with the real launch file and the real node against made-up messages, without a camera, see
  the log line `no sample on /d455/gyro/sample any more: the IMU has stalled`. **Not tried: a camera whose IMU stops, and the Pi.**

**Watching both streams was started, not tried.** On the rebuilt image the watchdog
logged that it is watching `/d455/depth/camera_info` and `/d455/color/camera_info`, and of
each that it is delivering. A colour stream that stops alone has not been provoked and has
not happened under it. What follows about the test with `SIGSTOP` was done with the
watchdog on the depth alone.

`camera_info` is a few hundred bytes sent with every picture, so the camera copies no
picture for the watchdog. In `realsense_d455.launch.py` its exit shuts the whole launch down, so that
whatever supervises it starts the camera again; the restart resets the device, because the
launch file asks for `initial_reset`.

| Where | Name | Default |
|---|---|---|
| `realsense_d455.launch.py` | `watchdog_timeout_s` | `0`, no watchdog |
| `hexapod.launch.py` | `camera_watchdog_s` | `0`, no watchdog |
| the `camera` service of `compose.yaml` | `HEXAPOD_CAMERA_WATCHDOG_S` | `15`; `0` turns it off |

- It says nothing about a stream until its first picture or sample arrives: a camera that is not
  plugged in is not a stall, and the node goes on waiting.
- **It ends everything that launch started.** Leave it at 0 in any launch that also runs
  the servos. The `camera` service runs the camera alone, which is why it may set it.
- Outside a container nothing restarts the launch: the watchdog then only stops it.
- The part that decides, `StallDetector`, has no ROS in it and is tested without a camera.
- **Tested on 27 December 2026 with a frozen node, not with a real stall.** The camera node
  was stopped with `SIGSTOP` at 14:58:04. Fifteen seconds later the watchdog logged
  `no picture on /d455/depth/camera_info any more: the camera has stalled`, the launch
  ended, Docker restarted the container (`RestartCount` 0 to 1), and
  `RealSense Node Is Up!` came 34 s after the freeze.
- **A real stall then restarted the camera**, at 17:18:07 as above, once the stream that
  was watched stopped. The new watchdog has since started and armed itself on both
  streams. Not tested: the colour stream stopping alone under it, and the Pi.

If the watchdog is off and the pictures stop, `docker restart hexapod-camera`.

### Priority and rate, measured

On 28 December 2026 Docker's `RestartCount` of `hexapod-camera` on the LattePanda, counted from its recreation at 20:05, was read as
11 at 23:00 and 20 at 23:35. That night the camera ran for five minutes at a time, started afresh for each row, with
[priority](docker.md#who-gets-the-processor-first), with the depth and the infrared at 15 a second, with both and with
neither. Colour 640x480x30, depth and infrared 848x480, IMU on. The load is one compilation over and over, `nice -n 19`, one
file at a time, in a container of its own.

| | Load | Restarts | Incomplete frames | Colour, depth, infrared a second | Longest gap | Camera node, of a core | Pictures a second at the gateway | Load average |
|---|---|---|---|---|---|---|---|---|
| as it was | no | 0 | 15 | 28.7, 27.3, 30.0 | 0.3 s | 62 % | 18.0 | 9.8 |
| priority | no | 0 | 16 | 30.0, 27.6, 30.0 | 0.1 s | 65 % | 18.2 | 10.2 |
| 15 Hz | no | 0 | 13 | 29.3, 14.0, 15.0 | 0.3 s | 52 % | 21.5 | 7.6 |
| both | no | 0 | 14 | 30.0, 13.9, 15.0 | 0.3 s | 55 % | 18.6 | 9.6 |
| **as it was** | **yes** | **3** | 9 | 18.9, 15.2, 23.4 | 34 s | 44 % | 3.8 | 20.0 |
| the same again | yes | **4** | 10 | 19.9, 14.2, 24.3 | 34 s | 42 % | 4.4 | 15.5 |
| **priority** | **yes** | **0** | 18 | 29.9, 27.3, 30.0 | 0.1 s | 65 % | 2.6 | 23.7 |
| the same again | yes | **0** | 16 | 30.0, 27.5, 30.0 | 0.1 s | 65 % | 2.9 | 19.6 |
| 15 Hz | yes | 0 | 15 | 24.7, 13.9, 15.0 | 0.6 s | 50 % | 6.2 | 17.6 |
| both | yes | 0 | 17 | 30.0, 13.7, 15.0 | 0.3 s | 58 % | 4.6 | 18.2 |
| priority, and the load at `--cpu-shares 2` | yes | 0 | 17 | 29.8, 27.4, 29.9 | 0.2 s | 65 % | 4.5 | 15.4 |

The stream rates are those of `camera_info` at a listener beside the camera, the gap the longest of the three; the gateway sent the colour.
Desktop, terminals and what ran in them used 1.5 to 1.6 of the four cores in every row. The clock,
read in the last seven rows, was 1.4 GHz of 2.9 on average.

**What it shows:**

- **Beside one compilation the camera stalled without priority and did not with it, in these runs**: seven restarts in ten minutes,
  none in fifteen. The listener missed the depth for up to 34 s as well, so the watchdog was not mistaken.
- **At 15 a second without priority it did not stall either**, in the one run of five minutes, though the colour then fell to 25.
- **Priority did not reduce the incomplete frames.** There were 13 to 18 in each window without a stall, with and without load. The two
  windows with stalls had 9 and 10; the camera was down for part of those, which may be why. The ones looked at were
  frames of the depth, by their size, and most did not lead to a stall.

**Priority is not a cure.** On 29 December 2026 at 01:17, after 27 minutes, the camera stalled with it: `hexapod.slice` at 100 and the
camera at 639, both read in the kernel afterwards. An image build was running, and a short run of tests in a container at `--cpu-shares 2`. The
colour had been silent for 15 s when the watchdog ended the service; an incomplete frame of the depth still came 7 s before that. The kernel
logged no USB disconnect before it. What set it off is not known.

**What it does not show:**

- **Why priority helped.** The time in which something in the camera container waited for a core, `some` of its `cpu.pressure`, hardly changed under
  load: 35 and 33 % without, 33 % in the three runs with it at 30 a second. With it and 15 a second it was 25 %, in one run. So the mechanism is not explained.
- **Whether the incomplete frames come from USB.** The kernel receives the pictures in threads of its own, which the
  priority of the container does not reach, so a delay there is not ruled out. Another cable, port or computer would tell.
- That the stalls without a compilation are cured: twenty restarts included some of those, and none came in the four quiet rows,
  with priority or without.
- Anything about the Pi.

**The dashboard may pay for it.** Under load and at 30 a second the gateway sent 3.8 and 4.4 pictures a second without priority and
2.6 and 2.9 with it, although the camera delivered more. Two runs each do not prove a cost, and that is the direction they point in. In the one run
with the load at `--cpu-shares 2` it was 4.5, at 15 a second 4.6 and 6.2, against 18 to 21 without load: `dashboard` has no priority, and a
compilation in a container, `nice` or not, weighs as much as it does.

**The rate stays at 30 on this machine**, by the owner's decision of 29 December 2026. 15 a second for the depth,
`HEXAPOD_DEPTH_PROFILE=848x480x15`, is something to try if the stalls come back, no more than that: it rests on one run of five minutes
under load with priority and one without. The viewer shows at most 5 depth and 10 infrared pictures a second.

### Looking at the camera with Intel's tools

`scripts/realsense-viewer.sh` runs Intel's RealSense Viewer, or any other `rs-*` tool,
out of the robot image. Nothing is installed on the host: the ROS package of librealsense
ships the tools, and Ubuntu 26.04 has no package of its own for them.

```sh
docker compose stop camera                           # only one program can hold the camera
scripts/realsense-viewer.sh                          # the viewer, on this desktop
scripts/realsense-viewer.sh rs-enumerate-devices -s  # which camera, which firmware
scripts/realsense-viewer.sh rs-motion                # the IMU as a moving picture
docker compose start camera                          # when the window is closed
```

- **The camera has to be free.** The script refuses to start while `hexapod-camera` runs.
- **The viewer needs a desktop session**: run it from a terminal of the desktop, where
  `DISPLAY` is set. The other tools need none.
- **The container it starts is wider than the `camera` service, on purpose and for as long
  as the window is open.** It runs as root, without the AppArmor profile, with
  `/sys/devices` writable and the IIO devices allowed — what `compose.imu.yaml` gives — so
  that the IMU shows without the udev rules having been installed. It has no network.

Tested on the LattePanda on 27 December 2026: `rs-enumerate-devices -s` listed the D455
with firmware 5.17.3.10, and the viewer process started on the desktop and ran without
logging an error. **That its window showed pictures was not seen.**

This is the safe way to do what
[the next section but one](#do-not-run-rs-enumerate-devices-on-the-host-while-the-robot-runs)
warns against doing from the host.

### Use a blue USB 3 port

On a USB 2 port the camera is found and looks healthy, but the link is 480 Mb/s. The
camera then offers 848×480 depth at 5 or 10 Hz only, so the `848x480x30` profile, the default of
`realsense_d455.launch.py`, does not exist: set [`HEXAPOD_DEPTH_PROFILE`](#the-profiles) to `848x480x5` there. Check the link with:

```sh
lsusb -t          # the "Class=Video" lines must say 5000M, not 480M
```

If only USB 2 is available, 640×480 at 15 or 30 Hz is offered for both streams.

### Do not run `rs-enumerate-devices` on the host while the robot runs

It stops the camera. The librealsense on this Pi's host is built with its own USB
backend (RSUSB), which takes the device away from the kernel driver. The `/dev/video*`
nodes come back under other numbers, and the node in the container keeps failing with
`DQBUF failed with ENODEV`. It does not recover, and the container still counts as
running: the `camera` service has no health check. `docker restart hexapod-camera` brings
it back.

`check_camera_permissions.sh` runs that same command, so it has the same effect. Both
check scripts also **report a missing camera when it is there**:

- `grep -q` closes the pipe early, `rs-enumerate-devices` then exits with 141, and
  `set -o pipefail` turns that into a failure
- librealsense 2.59 names the camera `RealSense D455`, and the container script looks
  for `Intel RealSense`
- in the container, the tool is only on the path once the ROS environment is sourced

Until they are fixed, ask the running node instead:

```sh
docker logs --tail 200 hexapod-camera 2>&1 | grep -E "USB type|Open profile|Is Up"
docker exec hexapod-camera bash -c \
  'source /opt/ros/$ROS_DISTRO/setup.bash && ros2 topic hz /d455/color/camera_info'
```

### The IMU

The D455 has an accelerometer and a gyroscope, and both work. Read directly from the host
of the Pi for six seconds, with the robot still:

| Sensor | Rate | Reading |
|---|---|---|
| Accelerometer | 239 Hz, asked for 250 | 9.45 m/s² in total; gravity is 9.81, so it needs calibration |
| Gyroscope | 187 Hz, asked for 200 | within 0.002 rad/s of zero |

**On the Pi the kernel lacks the drivers, and `scripts/build-hid-sensor-modules.sh` adds
them.** Without them librealsense logs `No HID info provided, IMU is disabled` in the
container: the packaged library reads the IMU through the kernel's HID sensor drivers, and
the Raspberry Pi OS kernel is built without them (`CONFIG_HID_SENSOR_HUB` is not set). No
parameter of the camera node changes that. The script builds the five modules for the
running kernel from the sources of its version, installs them, and loads them at every
start; then the Pi is [a machine with the IMU through the kernel](#on-a-pc-the-imu-through-the-kernel),
with the same udev rule and `scripts/configure-machine.sh`:

```sh
scripts/build-hid-sensor-modules.sh
sudo install -m 0644 docker/99-hexapod-realsense-imu.rules /etc/udev/rules.d/
sudo udevadm control --reload
sudo udevadm trigger --action=add --subsystem-match=iio --subsystem-match=hidraw --subsystem-match=usb
scripts/configure-machine.sh        # and HEXAPOD_WITH_IMU=true in .env
```

Done on the Pi 4 on 29 December 2026, kernel 6.12.119+rpt-rpi-v8: the camera node opened
the accelerometer and the gyroscope beside depth, infrared and colour, and both reached the
gateway of the station. **Their rates and readings were not measured there, and the faults
below were not looked for.** Run the script again after every update of the kernel: a new
kernel starts without the modules, and the camera node then sends no picture while
`HEXAPOD_WITH_IMU=true`. Where Intel's `99-realsense-libusb.rules` is installed as well it
gave the IMU to the group `plugdev`; the rule of this repository now sets its group with
`:=`, which a later file cannot change.

The other way round it is librealsense built with the RSUSB backend, as on the host.

**That was tested in the container, and it is not reliable enough to deploy.** The IMU
arrives at 200 Hz next to colour and depth, but in 22 starts of the camera on firmware
5.17.3.10, each recorded for 8 to 18 seconds:

| Fault | Starts |
|---|---|
| The accelerometer reads 19.2 m/s² instead of 9.46, for the whole recording | 3 |
| Accelerometer and gyroscope pause for 2 seconds, while colour and depth go on | 4 |
| No colour image within 45 seconds | 1 |

Two starts had both of the first two faults. The first two also happened on the old
firmware, so the update did not cure them. What is known about the cause:

- The raw topics show both faults, so the way the node combines them is not the cause.
- librealsense read and wrote the same IMU settings in a start with the double reading and
  in the good ones. The Pi sees no difference between them.
- Not tested: the camera on another computer, another cable, a powered USB hub. The first
  would tell a fault of the camera from one of the Pi.

**The first fault is not one of the Pi.** On 28 December 2026 the same camera on the LattePanda, with
the IMU read through the kernel and the robot standing, gave 9.37 m/s² in one start of the service, 19.04 in the
next, each time it was looked at, and 9.37 again in the three after. The viewer takes a sample more than a
fifth off 9.81 for no measurement of the tilt. **So in such a start `camera roll` and `camera pitch` say `n/a` and the
layer `Gyroscope` cannot be switched on, although `IMU OK` is green**: that lamp follows the gyroscope, which
goes on. Restarting the `camera` service is the way out.

Gravity is read on **-y** at rest, x -0.37 and z +0.16 m/s² beside it: the camera stood upright, with y down
in its axes. No tilt was seen, so the signs of roll and pitch are still unconfirmed.

Do not use the IMU for SLAM or for balance until this is solved. Visual SLAM without an
IMU does not depend on it.

### On a PC: the IMU through the kernel

A kernel with the HID sensor drivers — an x86 PC, not Raspberry Pi OS — shows the
accelerometer and the gyroscope as two IIO devices. librealsense writes to their files
under `/sys/devices` to choose the channels and the rate, then reads the samples from
`/dev/iio:device*`.

**That first broke the whole camera.** On such a kernel the camera node opens the motion
module without being asked. Lacking write access to the IIO files, it logged
`Failed to open scan_element ... Permission denied` and gave up everything: no colour, no
depth. `realsense_d455.launch.py` now sets `enable_gyro` and `enable_accel` explicitly,
off unless `enable_imu:=true`, so a PC without the access below still gets its pictures.

A container is kept from each of the three steps, and `compose.imu.yaml` lifts them for
the `camera` service alone:

| Line in `compose.imu.yaml` | Lifts |
|---|---|
| `/sys/devices` mounted read-write | Docker mounts `/sys` read-only. The IIO files of a USB device sit under a path that names the port, so the mount cannot be narrower without breaking when the cable moves |
| `apparmor=unconfined` | Docker's default AppArmor profile denies every write under `/sys`, whatever the mount and the file permissions say |
| a device cgroup rule for the IIO major | `/dev/iio:device*`. The kernel gives the number out when the IIO core loads: it was 510 on the LattePanda, and `grep iio /proc/devices` prints it |

Each was tried alone on the LattePanda 3 Delta: with any one missing, the node logs the
same `Failed to open scan_element` and starts no stream.

```sh
HEXAPOD_WITH_IMU=true \
HEXAPOD_IIO_MAJOR="$(awk '$2 == "iio" {print $1}' /proc/devices)" \
  docker compose -f compose.yaml -f compose.imu.yaml --profile robot up -d camera
```

**`scripts/configure-machine.sh` writes that down for good**: `HEXAPOD_IIO_MAJOR` and
`COMPOSE_FILE=compose.yaml:compose.imu.yaml`, once it finds the IMU and the rules below applied to
it. Then only `HEXAPOD_WITH_IMU=true` is left to add to `.env`, and plain `docker compose up -d` is
enough. **Run it again after an update of the kernel**: the number may be another one then.

`HEXAPOD_IIO_MAJOR` has no default on purpose: a wrong number fails the same way as a
missing one, so compose refuses to start without it.

The devices belong to root. `docker/99-hexapod-realsense-imu.rules` is a udev rules file
for the host that hands to the group `video`, which the container's user is in:

- the IIO devices of this camera, and their files under `/sys`;
- the raw HID node of its motion module;
- its USB device node, which librealsense opens for control transfers and for a firmware
  update.

The group can write and nobody else gains anything; Intel's own rules file sets all of
this to mode 0777.

The same file keeps the camera out of USB autosuspend: it writes `on` to `power/control`
of the USB device, which Linux leaves on `auto`. That is a trial, installed on the Pi on
30 December 2026 after the IMU stopped twice while the pictures went on. Autosuspend is a
suspect and nothing proved it; `TODO.md` says how the trial is judged.

```sh
sudo install -m 0644 docker/99-hexapod-realsense-imu.rules /etc/udev/rules.d/
sudo udevadm control --reload
sudo udevadm trigger --action=add --subsystem-match=iio --subsystem-match=hidraw --subsystem-match=usb
```

`ls -l /dev/iio:device*` then shows the group `video`, and
`cat /sys/bus/usb/devices/*/power/control` says `on` for the camera.

The state of the LattePanda on 27 December 2026, with no RealSense rule installed:
`/dev/video*` belong to the group `video`, so colour and depth work for an ordinary user;
`/dev/iio:device*`, `/dev/hidraw*` and the IIO files under `/sys` are root's alone.

What was checked, and what was not:

- **Verified** on 27 December 2026, in a test container run **as root** with the three
  lines above: the node comes up, with the gyroscope at 200 Hz and the accelerometer at
  63 Hz.
- **Not verified: as the unprivileged user of the image, through the udev rules.** The file
  passes `udevadm verify` and was never installed, because that needs `sudo` on the host.
- Setting the permissions by hand is no substitute: `initial_reset: True` in the launch
  file makes the camera enumerate again at every start, and the files come back owned by
  root. The rule exists for that reason.
- The faults seen on the Pi with the RSUSB backend — the double reading, the two-second
  pauses — were not looked for here. The nine starts of the table above were clean,
  against 22 on the Pi: too few to say the faults are absent.
- The accelerometer is uncalibrated here as well: 9.40 to 9.43 m/s² at rest.

The overlay turns AppArmor off for the camera container and lets it write under
`/sys/devices` wherever the host's file permissions allow. What that costs is in
[SECURITY.md](../SECURITY.md).

### Firmware

The camera runs firmware **5.17.3.10**, the version that the librealsense 2.59.1 release
lists as the oldest for the D455. It replaced 5.13.0.50 on 24 December 2026. Colour and
depth keep 29 to 30 Hz with it. To update again:

1. Download the file from the RealSense site. The licence has to be accepted, and it does
   not allow the file to be passed on, so do not add it to this repository.
2. Stop the robot container, and leave the power and the USB cable alone.
3. Save the flash of the camera, then write the new firmware:

   ```sh
   docker stop hexapod-camera
   rs-fw-update -l                              # serial number and version
   rs-fw-update -b d455-flash-before.bin
   rs-fw-update -s <serial> -f Signed_Image_UVC_5_17_3_10.bin
   docker start hexapod-camera
   ```

If the write is interrupted, the camera comes back in recovery mode, and
`rs-fw-update -r -f <file>` writes it again. That was not needed here.

One start on USB 3 with the old firmware logged a `Left MIPI error`; the next start did
not. The maintainers relate that message to the cable or to a connection inside the
camera, and no source says an update fixes it. Keep watching for it.

## Recognising people and objects

### How Frigate does it

Frigate looks for motion first, cuts out the region that moved, and gives only that to a
detector, which returns a label, a box and a score. The detections then drive tracked
objects and alerts. Its documentation calls 320×320 models the best choice for most
setups. The idea carries over to the robot, with one difference: **when the robot walks,
the whole picture moves**, so motion only saves work while it stands still. Walking needs
a fixed detection rate instead.

Frigate itself does not belong on this Pi. Its documentation:

- does not recommend the CPU detector for actual use
- asks for 4 GB of RAM as a minimum and recommends 16 GB
- no longer recommends the Google Coral for new installations, except where power is
  very limited or nothing else fits

On another machine it works today: give it `rtsp://<station>:8554/color`, as
[streaming the camera](camera-streaming.md#frigate-and-home-assistant) explains.

### What this Pi 4 can do

Inference time on one real frame from the camera, with the camera, the joypad and the
bridge running. "Quiet" had no other heavy work; "busy" had C++ compilers running next to
it, at a load of about 5 to 7.

| Model | Input | Threads | Quiet, median | Busy, median |
|---|---|---:|---:|---:|
| EfficientDet-Lite0, int8, LiteRT | 320×320 | 1 | 149 ms | |
| **EfficientDet-Lite0, int8, LiteRT** | 320×320 | 2 | **80 ms** | 143 ms |
| MediaPipe pose, detector step | 224×224 | 2 | 57 ms | 116 ms |
| MediaPipe pose, landmark step | 256×256 | 2 | 66 ms | 126 ms |
| Object detection, `mediapipe` 0.10.18 | 320×320 | default | | 215 ms |
| Whole-body pose, `mediapipe` 0.10.18 | | default | | 273 ms |
| YOLOX-Nano, ONNX Runtime | 416×416 | 2 | | 410 ms |
| YOLOX-Tiny, ONNX Runtime | 416×416 | 2 | | 868 ms |

- EfficientDet-Lite0 found the person (0.68), the chairs, a backpack and a screen in the
  frame. That shows it works; it is not a measure of accuracy.
- The two `mediapipe` rows were taken on the host. In the robot's own image, with Python
  3.12 and at a load of 15, the same release also worked, at 487 and 741 ms.
- **More threads made it slower** on the busy Pi: four were never better than two.
- At 5 detections a second, 80 ms on two threads costs about 0.8 of a core.
- The YOLOX rows were only measured under load. Do not compare them with the quiet
  column.
- No timing for YOLO26 or YOLO11 on a Pi 4 was found. Ultralytics publishes about 65 ms
  for YOLO26n at 640×640 on a **Pi 5**.

### Is MediaPipe worth using?

**Its models, yes. Its current Python package does not run on this Pi; an older one does.**

| Way to run it | Result on the Pi 4 |
|---|---|
| `mediapipe` 1.5.0, the current release | **Does not start**: it is compiled with AES instructions, which the Pi 4 processor lacks |
| Other 1.x releases, from July 2026 | Not tried; users report the same failure for 1.0 on a Pi 4 |
| `mediapipe` 0.10.18, from November 2024 | **Works**, and is the last release before 1.0 with an ARM Linux package |
| The same model files on LiteRT alone | **Work**, with far fewer dependencies |

Google lists the Raspberry Pi 5 or newer as supported, not the Pi 4. Hence the proposal:

- **People and objects: LiteRT** (`ai-edge-litert`) with MediaPipe's EfficientDet-Lite0. It
  is the faster way and does not hold the robot to a release of 2024.
- **Pose, for gestures or "follow me": `mediapipe` 0.10.18**, pinned and in a container of
  its own. The pose needs a good deal of code around its two models, and that package
  already has it. Being old, it should only ever see the pictures of this camera.
- **On a Pi 5**, the current release becomes the simple answer for both. Not tried here.
- Building the current release without AES would also do. It is a large build to repeat
  at every update, so it is the last resort.

MediaPipe is Apache 2.0, which suits this MIT repository.

Its pose model is the interesting part for later: 33 points on the body, enough for
"follow me" or for gestures. OpenPose does a similar job, but its licence allows
non-commercial research only.

### Proposed design

A new node in `hexapod_perception`, off by default behind `with_detection`:

1. Take the newest colour frame, never a queue of old ones, at `detection_rate_hz`
   (5 by default).
2. Run EfficientDet-Lite0 on two threads, and keep the chosen labels above a threshold.
3. Read the median of `/d455/aligned_depth_to_color/image_raw` inside the box. This gives
   the distance, which Frigate cannot know from a picture. The topic exists only with
   `HEXAPOD_WITH_ALIGNED_DEPTH=true`.
4. Publish `vision_msgs/msg/Detection3DArray`, a standard message packaged for Jazzy.
5. Track the objects between frames, so that one person keeps one identifier.

It never writes to `joint_command`. What the robot does about a person is another node
and another decision.

### Licences

| Component | Licence |
|---|---|
| MediaPipe | Apache 2.0 |
| Ultralytics YOLO, code and trained models | AGPL-3.0, or a paid licence |
| OpenPose | non-commercial research only |

Using an Ultralytics model would ask for the whole project to be released under AGPL-3.0,
which is why it is not the first choice here.

## Visual SLAM

### Where things stand

| System | Sensors that fit the D455 | Licence | Notes |
|---|---|---|---|
| **RTAB-Map** 0.23.13 | colour and depth, stereo | BSD-3-Clause for the ROS wrapper | packaged for Jazzy on arm64; merges maps from several sessions |
| ORB-SLAM3 | colour and depth, stereo, with or without IMU | GPL-3.0 | faster for each frame, loses tracking more often |
| OpenVINS | stereo with IMU | GPL-3.0 | odometry only, no map; its ROS 2 guide stops at older distributions |

The closest measurement is a paper of November 2026 on a **Raspberry Pi 5** with 16 GB
and active cooling. It has no Pi 4 numbers.

| On a Pi 5, for each frame | RTAB-Map | ORB-SLAM3 |
|---|---:|---:|
| 640×480, whole pipeline | 462 ms | 62 ms |
| 320×240, whole pipeline | 318 ms | 42 ms |
| 160×120, whole pipeline | 150 ms | 26 ms |
| Runs that kept tracking | 12 of 18 | 9 of 18 |

A 30 Hz camera leaves 33 ms for each frame. The authors call their RTAB-Map setting a
worst case rather than a tuned one: it processes every frame, while mapping normally runs
about once a second. The only Pi 4 report found is a hobby project with ORB-SLAM3 and one
webcam: 15 to 18 frames a second, with repeated loss of tracking.

### What it means here

- The Pi 4 is slower than the Pi 5, and already runs the camera and the servos. Expect
  slow mapping at best. **This was not measured.**
- A walking hexapod shakes the camera at every step. Blur and jolts are what breaks visual
  tracking, and an IMU is the usual help, but on the Pi it is not available.
- RTAB-Map comes first: its licence fits, it is one `apt` package, and it can reuse a map.
- Try it on a recording on a workstation. That separates "does it work with this camera on
  this robot" from "is the Pi fast enough".
- If the Pi is too slow, run RTAB-Map on the workstation and send it the camera at a low
  rate. The robot then depends on the network, so stopping must stay on the Pi.

## Remembering a place with Gaussian splatting

A splat describes a place as many thousands of small coloured blobs, fitted to photographs
until the picture they draw matches. It can be viewed from any angle and looks close to a
photograph. It is **not a map to walk by**: it does not say what is solid. Keep the
RTAB-Map map for navigation, and the splat as the visual memory of the place.

### State of the art

| System | Reported speed | Hardware | Licence |
|---|---|---|---|
| Original 3D Gaussian Splatting | trains offline | CUDA card, 24 GB for the quality of the paper | non-commercial research |
| SplaTAM | below 1 fps, as measured by MemGS | desktop card | BSD-3-Clause |
| MonoGS | up to 10 fps | RTX 4090; **tested with a D455** | non-commercial research |
| MemGS | over 30 fps, 0.5 to 2 GB for colour and depth | RTX 4080 SUPER; also tried on a Jetson AGX Orin 64 GB | code not checked |
| Brush | trains offline, no CUDA needed | AMD, NVIDIA, Intel or Apple graphics | Apache 2.0 |
| OpenSplat | on a CPU about 100 times slower than on a graphics card | either | AGPL-3.0 |

Even on a Jetson AGX Orin, a 2025 hardware paper reports about 4 fps for the mapping of
splat-based SLAM. No source found reports any of these on a Raspberry Pi.

### On the Pi 4

**Not possible to train there in useful time.** The Pi has no CUDA, and the CPU route is
about 100 times slower than a graphics card on a processor much stronger than this one.
What the robot can do is collect good data:

1. **On the robot**, record colour, aligned depth, the camera parameters and the time
   stamps with `ros2 bag`. Aligned depth needs `HEXAPOD_WITH_ALIGNED_DEPTH=true`.
2. **On a workstation**, RTAB-Map computes where the camera was for each picture.
3. Convert the pictures and positions to the COLMAP or Nerfstudio layout.
4. **Brush** trains the splat and writes a `.ply`.
5. Store the splat next to the RTAB-Map database of the same place, so that both share
   one origin.

Step 3 is the open one: no source confirmed a direct path from RTAB-Map to Brush, so
expect a small converter. If it fails, COLMAP can find the positions from the pictures
alone, more slowly.

**Mind the disk.** Uncompressed colour and aligned depth at 640×480 and 30 Hz are about
46 MB each second, or 2.8 GB a minute; the card has 23 GB free. A splat needs varied and
sharp pictures, not many: 2 Hz is 3 MB a second.

## Which hardware would change the answer

| Option | Helps with | Limits |
|---|---|---|
| Nothing new | detection at about 5 Hz, recording | no SLAM promised |
| Coral USB on the Pi 4 | detection, about 10 ms each in Frigate's documentation | Google archived its library in October 2025; Frigate advises against it for new installations |
| Pi 5 with AI HAT+ (Hailo-8L) | detection in 10 to 18 ms, and a faster processor for SLAM | the HAT is documented for the Pi 5 only, **it does not fit the Pi 4** |
| Workstation with a graphics card | SLAM on recordings, all splat training | needs the network, not for reflexes |
| Jetson Orin on the robot | detection, SLAM, research on live splats | cost, power and a new image to maintain |

Suggestion: buy nothing for detection. If SLAM on board matters and the test on recordings
succeeds, a Pi 5 with the AI HAT+ is the smallest useful step.

## Order of work

The tasks are in [TODO.md](../TODO.md#camera-and-vision).

1. Make the camera dependable: check scripts, recovery, firmware, IMU, and the cause of
   [the stall](#a-camera-that-stops).
2. The detection node, with distance.
3. Recording, then RTAB-Map on a workstation.
4. SLAM on the robot, if step 3 gives the numbers for it.
5. Splats from the same recordings.

People will be in these pictures. Keep recordings and splats off the repository, and
remember that the RTSP streams have [no password](../SECURITY.md).

## Sources

Read on 24 December 2026. The measurements on the Pi 4 and on the LattePanda are our own.

- RealSense: [D400 firmware](https://dev.realsenseai.com/docs/firmware-releases-d400/),
  [librealsense releases](https://github.com/realsenseai/librealsense/releases),
  [MIPI error report](https://github.com/realsenseai/librealsense/issues/13196),
  [D455 on a Pi 4](https://github.com/realsenseai/realsense-ros/issues/3246)
- Frigate: [hardware](https://docs.frigate.video/frigate/hardware/),
  [detectors](https://docs.frigate.video/configuration/object_detectors/),
  [planning](https://docs.frigate.video/frigate/planning_setup/)
- MediaPipe:
  [Python setup](https://developers.google.com/edge/mediapipe/solutions/setup_python),
  [object detector](https://developers.google.com/edge/mediapipe/solutions/vision/object_detector),
  [pose](https://developers.google.com/edge/mediapipe/solutions/vision/pose_landmarker),
  [releases](https://pypi.org/project/mediapipe/#history),
  [the failure on a Pi 4](https://github.com/pgianotto/fpp-live-follow/issues/2)
- Other detection: [Ultralytics on the Pi](https://docs.ultralytics.com/guides/raspberry-pi),
  [Ultralytics licence](https://www.ultralytics.com/license),
  [OpenPose licence](https://github.com/CMU-Perceptual-Computing-Lab/openpose/blob/master/LICENSE),
  [YOLOX](https://github.com/Megvii-BaseDetection/YOLOX)
- Accelerators:
  [AI HAT+](https://www.raspberrypi.com/documentation/accessories/ai-hat-plus.html),
  [Coral library](https://github.com/google-coral/libedgetpu)
- SLAM: [RTAB-Map and ORB-SLAM3 on a Pi 5](https://arxiv.org/abs/2611.16472),
  [rtabmap_ros](https://github.com/introlab/rtabmap_ros),
  [ORB-SLAM3 on a Pi 4](https://github.com/Haridharan-D/ORB_SLAM3),
  [OpenVINS](https://github.com/rpng/open_vins)
- Splatting:
  [the original](https://github.com/graphdeco-inria/gaussian-splatting),
  [SplaTAM](https://github.com/spla-tam/SplaTAM),
  [MonoGS](https://github.com/muskie82/MonoGS),
  [MemGS](https://arxiv.org/abs/2509.13536),
  [Brush](https://github.com/ArthurBrussee/brush),
  [OpenSplat](https://github.com/WebODM/OpenSplat),
  [REACT3D](https://dl.acm.org/doi/10.1145/3725843.3756109), of which only the abstract
  was seen

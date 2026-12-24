# Seeing: the camera, detection, SLAM and splats

What the RealSense D455 delivers on this robot today, and what can be built on it:
recognising people and objects, visual SLAM, and keeping a place as a Gaussian splat.
Nothing past the camera itself is implemented. Checked on 24 December 2026.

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
| Colour and depth at 30 Hz | Yes, on a USB 3 port | Done |
| People and objects | Yes, at about 5 detections a second | EfficientDet-Lite0 on LiteRT, in a ROS node |
| Recording and alerts, as Frigate does | Not on the Pi | Frigate on another machine, reading the RTSP stream |
| Visual SLAM | Not proven: a Pi 5 is already short of real time | RTAB-Map, first on recordings on a workstation |
| Making a splat | No: it needs a graphics card | Record on the robot, train on a workstation |

## The camera, as measured

Pi 4 Model B Rev 1.4, 8 GB, Raspberry Pi OS Bookworm on the host, and the `hexapod`
container with `realsense2_camera` 4.59.1 and librealsense 2.59.1.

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
| IMU | Works, but **not available in ROS yet**, see below |

The rates come from the time stamps in `camera_info`. A Python subscriber to the images
loses frames when the Pi is busy: the same camera looked like 17 to 24 Hz that way. The
accuracy of the depth was not checked against a known distance.

### Use a blue USB 3 port

On a USB 2 port the camera is found and looks healthy, but the link is 480 Mb/s. The
camera then offers 848×480 depth at 5 or 10 Hz only, so the `848x480x30` profile in
`realsense_d455.launch.py` does not exist. Check the link with:

```sh
lsusb -t          # the "Class=Video" lines must say 5000M, not 480M
```

If only USB 2 is available, 640×480 at 15 or 30 Hz is offered for both streams.

### Do not run `rs-enumerate-devices` on the host while the robot runs

It stops the camera. The librealsense on this Pi's host is built with its own USB
backend (RSUSB), which takes the device away from the kernel driver. The `/dev/video*`
nodes come back under other numbers, and the node in the container keeps failing with
`DQBUF failed with ENODEV`. It does not recover, and the container still reports itself
healthy. `docker restart hexapod` brings it back.

`check_camera_permissions.sh` runs that same command, so it has the same effect. Both
check scripts also **report a missing camera when it is there**:

- `grep -q` closes the pipe early, `rs-enumerate-devices` then exits with 141, and
  `set -o pipefail` turns that into a failure
- librealsense 2.59 names the camera `RealSense D455`, and the container script looks
  for `Intel RealSense`
- in the container, the tool is only on the path once the ROS environment is sourced

Until they are fixed, ask the running node instead:

```sh
docker logs --tail 200 hexapod 2>&1 | grep -E "USB type|Open profile|Is Up"
docker exec hexapod bash -c \
  'source /opt/ros/$ROS_DISTRO/setup.bash && ros2 topic hz /d455/color/camera_info'
```

### The IMU

The D455 has an accelerometer and a gyroscope, and both work. Read directly from the host
for six seconds, with the robot still:

| Sensor | Rate | Reading |
|---|---|---|
| Accelerometer | 239 Hz, asked for 250 | 9.45 m/s² in total; gravity is 9.81, so it needs calibration |
| Gyroscope | 187 Hz, asked for 200 | within 0.002 rad/s of zero |

**ROS does not see them yet.** In the container librealsense logs
`No HID info provided, IMU is disabled`. The packaged library reads the IMU through the
kernel's HID sensor drivers, and the Raspberry Pi OS kernel is built without them
(`CONFIG_HID_SENSOR_HUB` is not set). No parameter of the camera node changes that. The
way round it is librealsense built with the RSUSB backend, as on the host.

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

Do not use the IMU for SLAM or for balance until this is solved. Visual SLAM without an
IMU does not depend on it.

### Firmware

The camera runs firmware **5.17.3.10**, the version that the librealsense 2.59.1 release
lists as the oldest for the D455. It replaced 5.13.0.50 on 24 December 2026. Colour and
depth keep 29 to 30 Hz with it. To update again:

1. Download the file from the RealSense site. The licence has to be accepted, and it does
   not allow the file to be passed on, so do not add it to this repository.
2. Stop the robot container, and leave the power and the USB cable alone.
3. Save the flash of the camera, then write the new firmware:

   ```sh
   docker stop hexapod
   rs-fw-update -l                              # serial number and version
   rs-fw-update -b d455-flash-before.bin
   rs-fw-update -s <serial> -f Signed_Image_UVC_5_17_3_10.bin
   docker start hexapod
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

On another machine it works today: give it `rtsp://<pi>:8554/color`, as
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
   the distance, which Frigate cannot know from a picture.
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
  tracking, and an IMU is the usual help, but it is not available yet.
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
   stamps with `ros2 bag`.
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

1. Make the camera dependable: check scripts, recovery, firmware, IMU.
2. The detection node, with distance.
3. Recording, then RTAB-Map on a workstation.
4. SLAM on the robot, if step 3 gives the numbers for it.
5. Splats from the same recordings.

People will be in these pictures. Keep recordings and splats off the repository, and
remember that the RTSP streams have [no password](../SECURITY.md).

## Sources

Read on 24 December 2026. The measurements on the Pi 4 are our own.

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

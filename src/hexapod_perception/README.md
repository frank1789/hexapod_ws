# hexapod_perception

Intel RealSense D455 depth camera integration for the hexapod robot: the camera, its
RTSP streams, the light copies of its pictures for the dashboard, and a watchdog.

## Features

- Intel RealSense D455 depth camera support
- Graceful handling of missing camera (ROS won't crash if camera is not connected)
- Configurable RGB and depth streams
- Depth aligned to the colour frame, the infrared picture and the IMU, each off by default
- The depth preset of the camera by name, `depth_preset`, and the size and rate of its pictures, `depth_profile` and `color_profile`
- Small pictures for the dashboard, colour, depth in false colour and infrared, each made only while read
- A watchdog that ends the launch when a camera that was streaming goes silent

## Nodes

All three are C++20, and each keeps its ROS in one file.

| Executable | Does | Started by |
|---|---|---|
| `hexapod_stream_node` | one image topic to an RTSP server as H.264, through an ffmpeg it starts | MediaMTX, through the `hexapod-stream` wrapper, on the first viewer of a path |
| `hexapod_depth_preview_node` | the depth picture with one pixel in two each way, laid over the colour picture (`depth_alignment`), at 5 Hz, still `16UC1`, and the same in false colour; the infrared picture as small and laid over the colour picture too, by the depth of the same moment; and `dashboard/obstacles`, a box and a distance on each cell of a grid with something nearer than `obstacle_distance_m` | `camera_preview.launch.py` |
| `hexapod_camera_watchdog_node` | exits 1 when the `camera_info` messages of the depth or of the colour stream, having arrived, stop for `timeout_s`, or the samples of the gyroscope with `enable_imu:=true`; the streams are its parameters `topics` and `imu_topics` | `realsense_d455.launch.py`, with `watchdog_timeout_s` above 0 |

`hexapod_stream_node` replaced the Python script `stream_topic.py` on 27 December 2026:
same command line, same environment variables, same ffmpeg command. Each instance names
itself after its RTSP path, `stream_color` and `stream_depth`. It exits with 0 when asked
to stop, 1 when the stream broke and 2 for a bad command line. See
[streaming the camera](../../doc/camera-streaming.md).

| Launch file | Starts |
|---|---|
| `realsense_d455.launch.py` | the camera node, and the watchdog when asked |
| `camera_streaming.launch.py` | MediaMTX |
| `camera_preview.launch.py` | `republish` of `image_transport` three times, for colour, depth and infrared, and the depth preview node; see [the dashboard](../../doc/dashboard.md#the-previews) |

## Tests

```sh
colcon test --packages-select hexapod_perception && colcon test-result --all --verbose
```

`test_stream` holds 90 gtest cases over the parts that have no ROS in them: the command
line, the heatmap, the conversion of a picture, the pipe into a child process, the depth
preview, its alignment, the obstacles, the stall detector and the check of the rate. None needs a camera or a ROS graph.
`test_preview_node` runs the preview node with made-up pictures, `test_watchdog_node` the watchdog with streams that stop, and
`test_depth_preset` reads what the launch file starts the camera node and the watchdog with. `colcon test` on 30 December 2026:
153 cases, 90 + 17 + 5 + 41, 0 failures. An earlier run found a real
defect in `StreamNodeName`, which is fixed.

clang-tidy was run on this package on 27 December 2026, and again on the 29th without a finding: Ubuntu LLVM 18.1.3, with the
repository's `.clang-tidy`, in a throwaway container of the robot image. That is not the
dev container, whose `LLVM_VERSION` is 21, so a newer clang-tidy may still find something.
The first run had 34 findings — 29 magic numbers, almost all in the tests, `environ`, an
ignored `nodiscard`, a method that could be `const` — all fixed, with one documented
`NOLINT` for `environ`. The second run left one, a `long long`, which was fixed; the
third run, on the final tree, has no findings.

## Dependencies

- `realsense2_camera` - ROS 2 wrapper for Intel RealSense SDK
- `librealsense2` - Intel RealSense SDK 2.0
- `image_transport` and `compressed_image_transport` - the colour preview
- `ffmpeg` and MediaMTX - the streams; MediaMTX is a binary the image fetches

## Installation

The RealSense SDK is installed automatically by `scripts/install-raspberrypi.sh`.

For manual installation:

```sh
# Add Intel RealSense repository
sudo apt-key adv --keyserver keyserver.ubuntu.com --recv-key F6E65AC044F831AC80A06380C8B3A55A6F3EFCDE
sudo add-apt-repository "deb https://librealsense.intel.com/Debian/apt-repo $(lsb_release -cs) main"
sudo apt update

# Install RealSense SDK and ROS wrapper
sudo apt install librealsense2-dkms librealsense2-utils librealsense2-dev
sudo apt install ros-${ROS_DISTRO}-realsense2-camera ros-${ROS_DISTRO}-realsense2-description
```

## Usage

### Launch with camera enabled (default)

```sh
ros2 launch hexapod_perception realsense_d455.launch.py
```

### Launch without camera (for testing)

```sh
ros2 launch hexapod_perception realsense_d455.launch.py enable_camera:=false
```

### Configure streams

```sh
# RGB only
ros2 launch hexapod_perception realsense_d455.launch.py enable_depth:=false

# Depth only
ros2 launch hexapod_perception realsense_d455.launch.py enable_rgb:=false

# Depth warped onto the colour picture, off by default since 27 December 2026
ros2 launch hexapod_perception realsense_d455.launch.py align_depth:=true

# The left infrared picture
ros2 launch hexapod_perception realsense_d455.launch.py enable_infrared:=true

# How the camera computes the depth: default, hand, high_accuracy, high_density,
# medium_density or edge_enhancement; as_is, the default, leaves it to the camera
ros2 launch hexapod_perception realsense_d455.launch.py depth_preset:=high_density

# Size and rate of the depth and the infrared, and of the colour: one the camera lists,
# see doc/vision.md; any other ends the launch
ros2 launch hexapod_perception realsense_d455.launch.py depth_profile:=848x480x15 color_profile:=640x480x15

# The gyroscope and the accelerometer: needs write access to the IIO files of the kernel
ros2 launch hexapod_perception realsense_d455.launch.py enable_imu:=true

# End the launch when a camera that was streaming is silent for 15 seconds, with
# enable_imu:=true also when its gyroscope alone is
ros2 launch hexapod_perception realsense_d455.launch.py watchdog_timeout_s:=15
```

The gyroscope and the accelerometer are named off or on in both cases. On a kernel with
the HID sensor drivers the camera node otherwise opens them unasked and, refused, gives up
colour and depth with them: see
[the IMU on a PC](../../doc/vision.md#on-a-pc-the-imu-through-the-kernel).

The watchdog ends **everything** its launch started. Leave it at 0 in a launch that also
runs the servos; see [a camera that stops](../../doc/vision.md#a-camera-that-stops).

## Topics

When the camera is running, it publishes to:

- `/d455/color/image_raw` - RGB camera stream
- `/d455/depth/image_rect_raw` - Depth image
- `/d455/aligned_depth_to_color/image_raw` - Depth aligned to RGB frame, only with `align_depth:=true`
- `/d455/infra1/image_rect_raw` - Left infrared picture, only with `enable_infrared:=true`
- `/d455/color/camera_info` - RGB camera intrinsics
- `/d455/depth/camera_info` - Depth camera intrinsics
- `/d455/extrinsics/depth_to_color` - where the colour lens is, seen from the depth lens; published once and kept

The pictures are published raw: 27.6 MB/s of colour and 24.4 MB/s of depth.

With `camera_preview.launch.py`, on the machine the dashboard runs on:

- `/dashboard/color/compressed` - the colour picture as JPEG
- `/dashboard/depth/compressed` - depth in false colour as JPEG, 320×240 at 5 Hz, laid over the colour picture: dark blue at 0.3 m to
  dark red at 4 m, black where there is no data. `/dashboard/depth` is the same before the JPEG, `bgr8`
- `/dashboard/infrared/compressed` - the infrared picture as JPEG, 320×240 at 5 Hz, laid over the colour picture,
  violet where there is no depth to lay it by; `/dashboard/infrared` before the JPEG, `bgr8`
- `/dashboard/depth_preview` - depth, laid over the colour picture, 320×240 at 5 Hz, `16UC1` in millimetres
- `/dashboard/obstacles` - the near parts of the depth preview, `DashboardObstacles`;
  not a map, and nothing in the robot acts on it

With `depth_alignment:=false` depth and infrared are 424×240, as their lens saw them, and the infrared `mono8` at 10 Hz. See
[how it is laid over the colour picture](../../doc/vision.md#laying-the-depth-over-the-colour-picture).

## Docker

The camera is the `camera` service of `compose.yaml`, in the `robot` profile. It
requires USB device access: `/dev` is bind-mounted and the cgroup rules `c 81:*` and
`c 189:*` allow the video nodes and the USB control channel. It cannot open the I2C bus.

```sh
scripts/configure-machine.sh && docker compose up -d   # camera is chosen when one is on USB
docker compose --profile robot up -d camera            # or by hand
```

That runs `hexapod.launch.py` with `with_camera:=true` and everything else off, which
includes this package's `realsense_d455.launch.py`. `HEXAPOD_WITH_ALIGNED_DEPTH`,
`HEXAPOD_WITH_INFRARED`, `HEXAPOD_WITH_IMU`, `HEXAPOD_DEPTH_PRESET` and
`HEXAPOD_CAMERA_WATCHDOG_S` are its switches. Streaming and the previews are the `streaming` and `dashboard` services, in the
`station` profile. See [running in a container](../../doc/docker.md).

## Intel's own tools

`scripts/realsense-viewer.sh`, at the root of the workspace, runs the RealSense Viewer or
any `rs-*` tool out of the robot image, with nothing installed on the host:

```sh
docker compose stop camera                           # the camera must be free
scripts/realsense-viewer.sh                          # the viewer; needs a desktop session
scripts/realsense-viewer.sh rs-enumerate-devices -s
docker compose start camera
```

It runs as root and without AppArmor, so that the IMU shows without the udev rules. See
[the vision notes](../../doc/vision.md#looking-at-the-camera-with-intels-tools).

## Validation Scripts

The package includes scripts to validate camera permissions and Docker access:

### On the host system

```sh
# Check camera permissions and detection
./src/hexapod_perception/scripts/check_camera_permissions.sh
```

### Inside Docker container

```sh
# First, enter the running container
docker compose exec camera bash

# Then run the validation script
./src/hexapod_perception/scripts/test_docker_camera.sh
```

## Troubleshooting

Two things to know before using the scripts above:

- They report no camera even when it works, and the one for the host **stops the camera**
  of a running container. [The vision notes](../../doc/vision.md#do-not-run-rs-enumerate-devices-on-the-host-while-the-robot-runs)
  explain why and what to use instead.
- The camera needs a USB 3 port: `lsusb -t` must show `5000M`.

### Camera not detected

The ROS node will **not crash** if the camera is not connected. It will launch successfully
but won't publish any data. To diagnose camera issues:

```sh
# Check if camera is connected (host)
rs-enumerate-devices

# Check permissions (host)
ls -l /dev/video*
groups  # user should be in 'video' group

# Run validation script
./src/hexapod_perception/scripts/check_camera_permissions.sh
```

### Permission denied

Add your user to the video group:

```sh
sudo usermod -aG video $USER
# Log out and back in for changes to take effect
```

### Camera works on host but not in Docker

1. Check the device cgroup rules of the `camera` service in `compose.yaml`
2. Verify `/dev/bus/usb` is mounted
3. Run the Docker validation script:

```sh
docker compose exec camera \
  ./src/hexapod_perception/scripts/test_docker_camera.sh
```

### ROS node crashes with camera error

The launch file is designed to prevent crashes. If ROS still crashes:

1. Disable the camera: `enable_camera:=false`
2. Check ROS logs: `ros2 topic list` and `ros2 node list`
3. Verify RealSense packages: `ros2 pkg list | grep realsense`

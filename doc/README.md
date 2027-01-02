# Documentation

| Document | Contents |
|---|---|
| [Setting up a Raspberry Pi](raspberry-pi.md) | The install script, which image to flash, enabling I²C, sizing the build, and what to do when a step fails |
| [Running without a robot](simulation.md) | Building and seeing the workspace on Linux, an Intel or Apple Silicon Mac, or Windows: RViz with no GPU, the browser display, where the dependencies come from, and the LuaJIT runtime |
| [Running in a container](docker.md) | The multistage image, the four services and the profile of each machine, two machines on one ROS graph, and what each container is given access to |
| [The ZeroMQ bridge](zeromq-bridge.md) | The link from Maya or Blender, arming and stopping, the message format and every parameter |
| [Maya and Blender transport](maya-blender-bridge.md) | Why ZeroMQ rather than gRPC, and where the ROS boundary belongs |
| [The Maya panel](../tools/maya/README.md) | The window that links the Maya rig to the joypad and the robot: install, simulators, joint names, tests |
| [Maya side: brief for Claude](maya-claude-brief.md) | Instructions for a Claude session on the Maya workstation: inspect the rig, write the Maya script, test it without the robot |
| [Streaming the camera](camera-streaming.md) | The D455 topics as RTSP for Frigate and Home Assistant, why the depth stream is a heatmap, and what it costs |
| [Seeing: camera, detection, SLAM and splats](vision.md) | What the D455 delivers, measured; which detectors a Pi 4 can run; the state of the art for visual SLAM and Gaussian splatting |
| [The dashboard](dashboard.md) | The viewer in a browser, on Linux and on Windows, what the robot publishes for it, the light pictures, the obstacles, the lines of text, and what is not measured |
| [The gateway and its protocol](gateway-protocol.md) | `hexapod_gateway`: the port the viewer connects to, every frame it sends, what a client may command and who may, what a slow client gets, and its settings |
| [The log of the robot](logging.md) | `hexapod_logger`: what it writes down and what it never listens to, the format of the files, reading them with `robot_log.py`, how much disk and processor it takes |
| [Converting the description of the robot](convert.md) | `hexapod_convert`: deriving mass and inertia from the meshes, checking a model, writing it as USD, and the plan for FBX |
| [A splat from the depth camera](splat-from-camera.md) | `tools/splat`: recording the D455 while it stands still, one Gaussian for each depth pixel, the format of the recording, the axes, what is left out and why, and its limits |
| [The points of a room](points-from-camera.md) | `tools/splat`: coloured points of the same recording for the web page and the programs, the format `PTS1`, how the gateway serves them, and what they are not |
| [From a Gaussian splat to a collision mesh](voxel.md) | `hexapod_voxel`: the steps from a splat to a mesh, every option and where its default comes from, the two parts of the `.glb`, what it costs, and its limits |
| [The servos](servos.md) | What is known about the HXT12K, how to tune the update speed, and the bench procedure |
| [The PCA9685 servo board](pca9685.md) | How the hardware generates PWM, its registers and timing, the wiring, and what the driver validates |
| [Configuring the robot](configuration.md) | Every node parameter, the two Lua scripts, how to tune the pulse limits, and how to read the logs |
| [Architecture](architecture.md) | The four packages, the topics between them, and how failures are handled |
| [What the kinematic model costs](kinematics-performance.md) | Why there are no `-mavx2` flags, what a six-leg solve actually costs, and where the real bottleneck is |

Build, install and run instructions are in the [top-level README](../README.md).
Working rules for this repository — coding standard, error handling and the
commit workflow — are in [CLAUDE.md](../CLAUDE.md).

## Generating the API reference

Every source file carries Doxygen comments. There is no Doxyfile in the
repository yet; the quickest way to read the API is:

```sh
cd src/hexapod_servomotor
doxygen -g            # writes a default Doxyfile
doxygen               # writes html/index.html
```

## Photographs

Reference photographs of the assembled robot are in
[`src/reference_img`](../src/reference_img): [front](../src/reference_img/Front.JPG)
and [top](../src/reference_img/Top.JPG).

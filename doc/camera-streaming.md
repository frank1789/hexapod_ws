# Streaming the camera

The D455 publishes into the ROS graph, which is the right place for it and the
wrong place to look at it from. This turns the two camera topics into ordinary
RTSP streams, the kind Frigate, Home Assistant, VLC and a browser already know
how to open.

Streaming is the `streaming` service of `compose.yaml`, in the `station` profile:
the encoding happens on the computer with power to spare, not on the robot. In
the addresses below `<station>` is that machine — the robot itself when one
computer runs everything.

- [The chain](#the-chain)
- [What comes out](#what-comes-out)
- [The heatmap is not depth](#the-heatmap-is-not-depth)
- [Nothing runs until somebody watches](#nothing-runs-until-somebody-watches)
- [Running it](#running-it)
- [Parameters](#parameters)
- [What it costs](#what-it-costs)
- [The hardware encoder](#the-hardware-encoder)
- [Frigate and Home Assistant](#frigate-and-home-assistant)
- [What this does not do](#what-this-does-not-do)

## The chain

```mermaid
flowchart LR
  D[("RealSense D455")] --> C["realsense2_camera"]
  C -->|"/d455/color/image_raw<br/>rgb8"| S1["hexapod_stream_node"]
  C -->|"/d455/depth/image_rect_raw<br/>16UC1, millimetres"| S2["hexapod_stream_node<br/>+ JET heatmap"]
  S1 --> F1["ffmpeg<br/>H.264"]
  S2 --> F2["ffmpeg<br/>H.264"]
  F1 --> M["MediaMTX"]
  F2 --> M
  M -->|"RTSP :8554"| V["Frigate · Home Assistant · VLC"]
  M -->|"WebRTC :8889<br/>HLS :8888"| B["browser"]
```

`hexapod_stream_node` lives in `hexapod_perception`; MediaMTX starts it through the
`hexapod-stream` wrapper the image puts on the PATH. The camera and its node are
the `camera` service, on the robot; everything to the right of them is the
`streaming` service.

### The node

It is C++20 since 27 December 2026. It replaced `stream_topic.py`, which did the
same with rclpy, numpy and OpenCV: same command line, same environment variables,
same ffmpeg command, same wrapper. The image no longer names `python3-numpy` and
`python3-opencv`.

| Part | Does |
|---|---|
| `StreamOptions` | reads the command line, then the environment, then the defaults |
| `DepthHeatmap` | the JET colour of every millimetre from 0 to 65 535, worked out once: a frame costs one look-up a pixel. The colours are those of the script, and zero stays black |
| `FrameConverter` | `rgb8` goes through without a copy when its rows are not padded; `16UC1` is drawn as the heatmap; padded rows are handled |
| `FfmpegCommand` | the command line of ffmpeg for a size and a pixel format |
| `ChildProcess` | starts ffmpeg with `posix_spawn` and owns the pipe into it |
| `StreamNode` | subscribes to the topic, starts ffmpeg on the first picture, which says the size, and feeds it |

Only `StreamNode` knows ROS. The others are tested without a camera and without a
graph. `test_stream` holds 58 gtest cases, counted in `test/*.cpp`; they also
cover the depth preview and the obstacles of [the dashboard](dashboard.md#the-previews)
and the [camera watchdog](vision.md#a-camera-that-stops). `colcon test` for the
package on 27 December 2026: 59 tests, 0 failures. Before the 19 cases of the
obstacles were added there were 39.

The first run was 38 of 39, and the failure was a real defect: `StreamNodeName`
took the last slash of the address before removing the query, so
`...?user=a/b` named the node `stream_b`. It is fixed, and the test stays.

Each instance names itself after its RTSP path, `stream_color` and
`stream_depth`. The Python script called every instance `stream_topic`, so two
streams were two nodes of one name, which a graph cannot tell apart.

**Every failure ends the program**, and MediaMTX starts it again: a picture of the
wrong kind, a size that changes, an ffmpeg that has gone. `SIGPIPE` is ignored, so
writing to a dead ffmpeg is an exception and not a silent death.

| Exit code | Meaning |
|---|---|
| 0 | it was asked to stop: the last viewer left |
| 1 | the stream broke |
| 2 | the command line was wrong |

When ffmpeg cannot keep up, the write waits and the subscription drops the pictures
that arrive meanwhile: the stream falls behind in rate, never in time.

clang-tidy was run on this package on 27 December 2026: Ubuntu LLVM 18.1.3, with the
repository's `.clang-tidy`, in a throwaway container of the robot image. That is not the
dev container, whose `LLVM_VERSION` is 21, so a newer clang-tidy may still find something.
The first run had 34 findings — 29 magic numbers, almost all in the tests, `environ`, an
ignored `nodiscard`, a method that could be `const` — all fixed, with one documented
`NOLINT` for `environ`. The second run left one, a `long long`, which was fixed; the
third run, on the final tree, has no findings.

## What comes out

| Path | Source topic | Size | Encoding |
|---|---|---|---|
| `rtsp://<station>:8554/color` | `/d455/color/image_raw` | 640×480 | H.264, 2 Mb/s |
| `rtsp://<station>:8554/depth` | `/d455/depth/image_rect_raw` | 848×480 | H.264, 4 Mb/s |

The same two are served as WebRTC at `http://<station>:8889/color/` and as HLS at
`http://<station>:8888/color/index.m3u8`. WebRTC has the lowest latency and needs no
plugin; HLS plays on iOS and Safari, at the cost of several seconds.

WebRTC needs one more port than the page it is served from: MediaMTX also opens
**8189/UDP** for ICE. While the container had Docker's own network that port was
not published, the candidates named an address nothing outside could reach, and
the page loaded without the video starting. The service is on the network of its
host since 27 December 2026, so the port is a port of the machine and nothing is
left to publish. Whether WebRTC plays from another machine now **has not been
tested**; `webrtcAdditionalHosts` in `mediamtx.yml` is where to name the LAN
address if it does not. RTSP and HLS are TCP and were never affected.

The three ports — 8554, 8888 and 8889 — are fixed by `config/mediamtx.yml`. The
variables that moved them, `HEXAPOD_RTSP_PORT`, `HEXAPOD_HLS_PORT` and
`HEXAPOD_WEBRTC_PORT`, are gone with the port mapping.

The depth stream is given twice the bitrate for a reason. False colour compresses
far worse than a photograph: the speckle of unresolved pixels changes every
frame and defeats inter-frame prediction. Measured on this camera, four seconds
of heatmap cost 1.6 MB against 141 KB for the same four seconds of colour.

## The heatmap is not depth

Depth arrives as `16UC1` — sixteen bits per pixel, one channel, the distance in
millimetres. H.264 carries eight-bit YUV. There is no flag that fixes this; the
format has nowhere to put those bits. So the stream carries a picture *of* the
depth rather than the depth itself: distances are clipped to a fixed window and
mapped onto a JET ramp, blue near, red far, black where the camera resolved
nothing.

It is something to look at, not something to measure with.

The colourising happens in `hexapod_stream_node`, not in the camera node, and that
is the whole point. `realsense2_camera` has a `colorizer` filter that does the
same job, but it **replaces** the depth topic: turn it on and
`/d455/depth/image_rect_raw` stops carrying millimetres and starts carrying
false colour, taking metric depth away from every other subscriber. Doing it in
the streaming path leaves the topic alone.

Two settings decide whether the result is readable:

- The window, `HEXAPOD_STREAM_DEPTH_MIN_M` and `..._MAX_M`. Everything outside
  it saturates at one end of the ramp.
- Histogram equalisation, which this node does not do. The camera node's
  colouriser has it **on** by default, and it renormalises the ramp on every
  frame, so the same colour means different distances from one frame to the
  next. A fixed window is what makes a colour mean a distance.

Pixels the camera could not resolve come through as zero. They are forced black
rather than left to clip to the near end of the ramp, where they would read as
an object right in front of the lens.

## Nothing runs until somebody watches

MediaMTX listens; it does not encode. On the first viewer it runs the command
for that path, and `runOnDemandCloseAfter` stops it ten seconds after the last
one leaves. A stream nobody has opened costs a listening socket.

This is not a refinement. On a four-core Pi 4 already running the robot, a
single 640×480 stream cost about a whole core, and leaving two of them running
for nobody is how the camera stopped publishing altogether — see below. It is
also why streaming moved to the station.

It matters between two machines as well: a stream node subscribes to the raw
topic, so every viewer of `color` pulls 27.6 MB/s from the robot to the station,
and every viewer of `depth` 24.4 MB/s. That needs wired gigabit Ethernet, and
the dashboard takes copies of its own, see [what crosses the link](docker.md#what-crosses-the-link).

## Running it

```sh
scripts/configure-machine.sh && docker compose up -d     # on each machine: the script chooses
docker compose --profile robot up -d camera              # or by hand, on the robot
docker compose --profile station up -d streaming         # and on the station
docker compose --profile robot --profile station up -d   # one machine does everything
```

Starting the service is the switch: `HEXAPOD_WITH_CAMERA` and
`HEXAPOD_WITH_STREAMING` are gone.

Streaming needs the camera. On its own it brings the server up over topics
nobody publishes: the paths exist, and a viewer asking for one gets a command
that finds no images and gives up. That is deliberate — the server is cheap, and
it lets the camera come and go underneath it.

Check it without installing anything:

```sh
ffprobe -rtsp_transport tcp rtsp://<station>:8554/color        # codec, size, rate
ffplay  -rtsp_transport tcp rtsp://<station>:8554/depth        # watch it
```

## Parameters

Environment variables of the `streaming` service, read by the streaming node.

| Variable | Default | Meaning |
|---|---|---|
| `HEXAPOD_STREAM_ENCODER` | `libx264` | ffmpeg encoder; `h264_v4l2m2m` uses the Pi 4 hardware |
| `HEXAPOD_STREAM_DEPTH_MIN_M` | `0.3` | near end of the heatmap window |
| `HEXAPOD_STREAM_DEPTH_MAX_M` | `4.0` | far end of the heatmap window |
| `HEXAPOD_STREAM_BITRATE` | `2M` | fallback only, see below |
| `HEXAPOD_DEPTH_PROFILE`, `HEXAPOD_COLOR_PROFILE` | `848x480x30`, `640x480x30` | the [profiles](vision.md#the-profiles) of the camera; the last number is the rate declared to ffmpeg for that path |
| `HEXAPOD_STREAM_FPS` | none | one rate for both paths instead |

**The rate has to be the camera's**: ffmpeg dates the pictures by it, so with 30 declared and 15
arriving the video runs at twice the speed. One machine sets both with one line of `.env`; on two machines
the station needs the same line. The stream node counts the pictures it takes and **warns, at most once a minute, when that is more than a
quarter off the declared rate**; it changes nothing in the stream. There are two causes to look for: the profiles here and at the camera differ, or
pictures are lost before they are counted, as when ffmpeg cannot keep up and the node, waiting for it, misses them. A profile the camera does not list ends the service. `camera_streaming.launch.py` hands each path its rate through
`HEXAPOD_STREAM_DEPTH_FPS` and `HEXAPOD_STREAM_COLOR_FPS`, which `mediamtx.yml` puts into the commands: they
are not for setting by hand.

`compose.yaml` passes the first three and the profiles into the container. The node reads
`HEXAPOD_STREAM_BITRATE` and `HEXAPOD_STREAM_FPS` as well, but **compose does not forward them**: setting them on the command
line of `docker compose` changes nothing until they are added to the
`environment` of the service.

The two paths and their commands are in
`src/hexapod_perception/config/mediamtx.yml`, and so are the three ports.

`HEXAPOD_STREAM_BITRATE` is the odd one out in a second way: it is only the
default of the `--bitrate` flag, and `mediamtx.yml` passes `--bitrate` explicitly
on both paths, which wins. Setting it changes nothing until that argument is
taken out of the path's command.

A flag the node does not know, a number that is not one, or a far distance not
beyond the near one ends it with exit code 2 and the usage text.

## What it costs

Measured on a Pi 4 Model B, one 640×480 colour stream, software encoder, with
everything in one container and the Python node of the time:

| | Share of one core |
|---|---|
| `realsense2_camera` | 43 % |
| `ffmpeg`, `libx264` | 37 % |
| `stream_topic.py`, the Python node, since removed | 20 % |
| MediaMTX, idle | 2 % |
| **a browser watching it, on the Pi itself** | **73 %** |

The C++ node was never measured on the Pi. It was measured against the Python one
on the LattePanda 3 Delta on 27 December 2026: same camera, same machine, one RTSP
client pulling for 30 s, `libx264`. The processor was held at 400 MHz by a thermal
limit, so **these figures are not comparable with the table above**, only with
each other.

| Stream | `hexapod_stream_node` | `stream_topic.py` | `ffmpeg` |
|---|---|---|---|
| colour, 640×480, 30 Hz | 3.8 % | 10.2 % | 16.5 to 19.7 % |
| depth with the heatmap, 848×480, 30 Hz | 6.2 % | 58.3 % | 16.5 to 19.7 % |

The range of ffmpeg is over all four runs. **The encoder is now the cost, not the
node.** `ffprobe` reported `h264 640x480 30/1` and `h264 848x480 30/1` from both
nodes. The C++ node stopped cleanly when the viewer left, logging
`stopped after 1205 frames`.

Two things followed. Producing one stream cost about a core, so two streams and
the robot together did not fit comfortably in four: the encoder and the stream
node now run on the station. And watching costs more than producing, so open the
stream from another machine — pointing the robot's own browser at it is the most
expensive way to look at the camera.

This is not theoretical. Running two streams while a browser watched one pushed
the load average past twenty, and `/d455/color/image_raw` **stopped publishing
altogether** — not a fault, starvation. It came back at 29.9 Hz on its own once
the load dropped.

## The hardware encoder

The Pi 4 has an H.264 encoder in hardware at `/dev/video11`
(`bcm2835-codec-encode`), and `HEXAPOD_STREAM_ENCODER=h264_v4l2m2m` uses it for
roughly a quarter of the CPU. It is not the default, for two reasons.

There is one of it. Two streams contend, and the second to start can take the
first down.

And it can be left wedged. A process killed mid-encode does not always release
it: the next `ffmpeg` blocks inside `bcm2835_codec_open` and stays there, in a
state `timeout` cannot clear. Recovering it means reloading the `bcm2835_codec`
module or rebooting. `libx264` costs more and has no such failure mode.

The Pi 5 has no hardware H.264 encoder at all.

## Frigate and Home Assistant

Both take an RTSP URL directly. `rtsp://<station>:8554/color` is an ordinary H.264
camera as far as either is concerned.

The depth path is a different matter. Home Assistant will display it, and it is
worth displaying. Frigate will ingest it and find nothing useful: its detectors
are trained on ordinary photographs, and a false-colour distance map is not one.
Point Frigate at `color` and leave `depth` to Home Assistant.

## What this does not do

- **No audio.** The D455 has no microphone.
- **No authentication.** MediaMTX is configured open, on the assumption the
  station is on a home network. Anyone who can reach the port can watch.
- **No recording.** Streams are live only; Frigate or Home Assistant do the
  recording if you want it.
- **No metric depth over the wire.** The heatmap is a picture. Anything that
  needs millimetres subscribes to `/d455/depth/image_rect_raw` inside the ROS
  graph, where they are untouched.
- **No infrared or point cloud.** Only the colour and depth topics are served.
  The infrared picture, when the camera runs with `HEXAPOD_WITH_INFRARED=true`,
  is a tab of [the dashboard](dashboard.md).

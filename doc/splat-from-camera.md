# A splat from the depth camera

`tools/splat` makes a Gaussian splat to test with out of the robot's own camera, the D455: its depth says where,
its colour says which colour. The [viewer](dashboard.md#a-splat-around-the-robot) and [`hexapod_voxelise`](voxel.md) read it.

**It is not trained.** Every Gaussian is one pixel of the depth, seen from one place. The owner saw one drawn in the Windows program on 1 January 2027: it was dark, because the room was (mean colour 21 of 255). A recording with the lights on (mean 100) followed on 2 January and nobody has looked at it yet.

```mermaid
flowchart LR
  C["D455<br/>stands still"] --> R["capture.sh<br/>a second of pictures"] --> F["recording"]
  F --> S["splat_from_recording.py"] --> P[".ply and .json"] --> V["viewer"]
  P --> X["hexapod_voxelise"]
```

The web page shows no splats. For it the same recording becomes [coloured points](points-from-camera.md).

## Making one

On the station, with the camera running and **the robot and the room standing still**:

```sh
tools/splat/capture.sh splats/recording-1
python3 tools/splat/splat_from_recording.py splats/recording-1 splats/room.ply --count 100000
```

Then, on a computer with a graphics card of its own, `hexapod-viewer-splat.sh room.ply`, or drop the file onto the `.bat`. For a mesh:

```sh
hexapod_voxelise room.ply room.glb --seed 0,0,0 --up -y --box -3,-3,-0.5,4.5,1.3,6
```

The seed is the camera itself. Where it has less room around it than the capsule, give a point ahead of it, such as `0,0,0.5`.

**Keep both out of the repository**: they show the room. Git ignores the folder `splats/` at its root, and no other place.

`capture.sh` needs Docker and the `dashboard` container; the converter needs Python 3.10 and numpy, and runs anywhere.
Both end with 1 and the reason when something is missing or not as it should be, and then there is no recording and no splat.

| `capture.sh <new folder>` | Default | |
|---|---|---|
| `--pictures` | 30 | of depth, and as many of colour: one second |
| `--timeout` | 15 | seconds after which it says what is still missing |
| `--camera` | `/d455` | what the topics begin with |
| `--without-gravity` | | for a camera started without its IMU. The converter then needs `--axes camera` |

| `splat_from_recording.py <recording> <file.ply>` | Default | |
|---|---|---|
| `--count` | all | at most so many Gaussians, spread evenly over the picture, the same ones every time |
| `--farthest` | 6 | metres. Intel gives [0.6 to 6 m](https://www.intelrealsense.com/depth-camera-d455/) as the ideal range |
| `--axes` | `level` | `camera` leaves them as the lens looks |
| `--overwrite` | | replaces a `.ply` and a `.json` of that name, which is refused otherwise. Nothing is ever written into the recording |

### What the capture does to the robot

It reads, and offers the ROS graph no topic of its own but `/parameter_events`, which every node of `rclpy` has, and no service; a
test asks the graph. **Reading is not free, though**:

- The camera sends its pictures only while somebody reads them. Both streams raw are [52 MB/s](docker.md#what-crosses-the-link) over the cable and work for the
  Pi, and beside an open dashboard that comes near to what the cable carries. So it stops as soon as it has enough.
- The accelerometer too is sent only while it is read.
- `camera_info` and the extrinsics are read by other nodes all the time.

It reads nothing under `/dashboard`, so it starts no preview.

## The recording

A folder. `recording.json` is written last, so a folder without it was cut short.

| File | Holds |
|---|---|
| `depth.npy` | pictures × rows × columns, `uint16`, as the camera sent them: **millimetres** along the axis of the lens, 0 for no data |
| `colour.npy` | pictures × rows × columns × 3, `uint8`, in the order `encoding` says, `rgb8` or `bgr8` |
| `recording.json` | `format` and `version`; for each stream `encoding`, `frame_id`, `stamps_ns` and the numbers of its `camera_info` in `lens`; `metres_per_unit`; `depth_to_colour`; `accelerometer` with its samples and where it sits, or `null`; `source`, the topics |

`depth_to_colour` is as the camera node sends it, its rotation [written by columns](vision.md): `colour = R · depth + t`, in metres.
Depth and colour are not paired by their stamps. In a still room that does not matter.

The capture refuses another encoding, a picture of another size than its `camera_info`, and a calibration that changes meanwhile.

## The sums

1. **One depth for each pixel**: the median of the pictures, of those with a depth. Of an even number it is the lower one and
   not the mean, because between a thing and the wall behind it there is nothing.
2. **Its place**: back along its ray, with the numbers of the depth lens.
3. **Its colour**: moved to the colour lens, and drawn by it with its distortion, by the sums of
   [`DepthAlignment`](vision.md). The tests have the same numbers as those of the C++. On one picture of the real recording
   the two filled 138,640 pixels and differed in 4.
4. **Its shape**: a disc across the ray. One standard deviation is 0.6 of the distance to its neighbour, `depth / focal length`, and a tenth of that
   along the ray. With `--count` the ones that are left grow to cover the gaps. The opacity is 0.95.

The `.json` also names the recording, its time and its topics. What gives no Gaussian is counted there, and together with the Gaussians it makes up all the pixels:

| `dropped` | |
|---|---|
| `no_depth` | the camera gave none, in any picture |
| `depth_in_under_half_of_the_pictures` | it came and went |
| `farther_than_the_limit` | beyond `--farthest` |
| `outside_the_colour_picture` | the depth lens sees more to the sides |
| `hidden_from_the_colour_lens` | something nearer stands before it there, by more than 2 pixels: the colour would be that of the nearer thing |
| `thinned_out` | `--count` |

**A recording in which over a tenth of the pixels moved is refused.** Less than that, such as a person far away, goes through: `share_of_pixels_that_moved` says how much.

## The file and its axes

The usual `.ply` of 3D Gaussian Splatting, binary, little-endian: `x y z`, `nx ny nz` (zero), `f_dc_0..2` (`(colour - 0.5) / 0.2821`), `opacity` (logit),
`scale_0..2` (natural logarithms) and `rot_0..3` (w first). There is no `f_rest`: a colour is the same from every side.

Metres, **x to the right, y down, z ahead**. The origin is the depth lens, `camera_depth_optical_frame`.

**y points down by gravity.** A camera that looks up or down by some degrees would make the floor lean by as much. So everything is turned by
the shortest way that puts what the accelerometer feels at -y; the matrix is in the `.json`. That accelerometer is not calibrated, and a degree or so may remain.

| Reader | Turns (x, y, z) into | The floor |
|---|---|---|
| the viewer | (-x, -y, z), half a turn around z | below, flat; the camera looks along +z |
| `hexapod_voxelise --up -y` | (x, -y, -z), half a turn around x | below, flat; the camera looks along -z |

**In the viewer the room stands upright beside the robot, but turned by a quarter.** What the camera saw ahead is along +z of the viewer, and that is the
robot's **right** as it stood when the walk began: it looked along +x then, with its left at -z. The splat stays there while the robot walks and turns. That is no fault of the file. It is the alignment that nobody has measured, and nothing in the code makes up for it.

Both are turns, so nothing is mirrored, and the two differ by half a turn about the vertical. In the viewer the depth lens is where the walk began, on the grid: the floor of the splat is below the
grid by the height of the camera.

## What was tried

On 1 January 2027, one recording of the real camera: 30 pictures of each, heard in 1.4 s. Of 407,040 pixels:

| | |
|---|---|
| no depth | 189,516 |
| a depth in under half of the pictures | 22,838 |
| farther than 6 m | 649 |
| outside the colour picture | 20,170 |
| hidden from the colour lens | 178 |
| **Gaussians** | **173,689** |

- So **300,000 cannot be had from one viewpoint of this room**, and nothing makes up the rest: `--count` is a limit, not a promise.
- They are 0.33 to 5.94 m away. The ceiling, 2.57 m above the camera, came out level within 0.9°. That holds the axes and the accelerometer against each other. **Hardly any floor is in it.**
- The reader of the viewer took both files, in 24 s for 100,000 and 41 s for all, the start of Godot included, without a window on the LattePanda.
- `hexapod_voxelise` took the one of 100,000 at 5 cm, in 0.2 s. Nobody looked at the mesh. 97 % of the grid came out free: from one viewpoint
  the walls have gaps, and the capsule goes through them to where nothing was seen.

## Limits

- **Nobody has judged the picture**: the owner saw a dark one drawn, but not whether it looks like the room, nor whether the colours are right or the discs leave gaps.
- **One viewpoint.** Behind what the camera saw there is nothing, and from the side things are shells with gaps. Surfaces seen at a slant, such as a floor far
  ahead, have their Gaussians further apart than they are wide.
- **The noise of the depth is in it, and grows with the distance.** In that recording a pixel varied from picture to picture by 2 mm at about 1 m, 10 mm at 2 m, 20 mm at 3 m and 70 mm beyond 4.5 m
  (standard deviation, the middle pixel). The median cuts that; an error that stays the same from picture to picture it leaves.
- At the edges of things some pixels have a depth between the thing and what is behind it, in every picture, and stay.
- **A thing without a depth hides nothing.** Where the camera measured none, on glass or something dark or shiny, nothing says that it stands before what is behind it, and its colour may land on
  the background.
- **Not aligned to the robot**, and two recordings are not aligned to each other. That needs poses, see `TODO.md`.
- No distance was checked with a tape.

## The tests

`src/hexapod_perception/test/test_splat_from_camera.py` draws a made-up floor with a box on it through both lenses, and holds the Gaussians against the surfaces: within
1 mm, with their colours. `colcon test --packages-select hexapod_perception` runs it in a checkout. Without ROS, Godot or `hexapod_voxelise` the tests
that need them are skipped, and say so. All of them, in the image `scripts/check-viewer.sh` builds:

```sh
docker run --rm --network none -v "$PWD/src:/ws/src:ro" -v "$PWD/tools:/ws/tools:ro" hexapod:viewer-check \
  bash -c 'cp -r /ws /tmp/ws && cd /tmp/ws && python3 -m pytest -rs src/hexapod_perception/test/test_splat_from_camera.py'
```

`test/look_at_splat.gd` of the viewer reads any splat as the viewer does, without a window, and prints how many Gaussians it has and where they would stand.

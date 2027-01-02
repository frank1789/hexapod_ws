# The points of a room

`tools/splat/points_from_recording.py` turns a recording of the robot's own camera, the D455, into a cloud of coloured points. `hexapod_gateway`
serves that one file, and [the viewer](dashboard.md#the-points-of-a-room) draws it around the robot: in the browser, on Linux and on Windows alike.

It is a picture from the past, seen from one place. It is not live, not a map, and nothing measures where it is beside the robot.

```mermaid
flowchart LR
  R["capture.sh<br/>a second of pictures"] --> T["points_from_recording.py"]
  T --> F[".pts, .pts.gz, .json<br/>in points/"] --> G["hexapod_gateway<br/>port 8090"] --> V["the viewer<br/>switch: points"]
```

## Making one

The recording is that of a [splat](splat-from-camera.md#making-one), and the same one will do. Then, on any computer with Python 3.10 and numpy:

```sh
tools/splat/capture.sh splats/recording-1
python3 tools/splat/points_from_recording.py splats/recording-1 points/room.pts
```

| `points_from_recording.py <recording> <file.pts>` | Default | |
|---|---|---|
| `--count` | all | at most so many points, spread evenly over the picture, the same ones every time |
| `--farthest` | 6 | metres, as for a splat |
| `--axes` | `level` | `camera` leaves them as the lens looks |
| `--overwrite` | | replaces the three files of that name, which is refused otherwise. Nothing is ever written into the recording |

**One point for each depth pixel that has a colour, and none in between.** Which pixels those are, and what is refused, is as
for [a splat](splat-from-camera.md): the two tools share that code. One real recording gave 174,172 points: 1.57 MB, and 1.09 MB compressed.

Three files come out, each written whole under another name first:

- `room.pts`, the points.
- `room.pts.gz`, the same compressed. The gateway never compresses anything itself.
- `room.json`, the sheet: when it was recorded (`recorded_utc`), how many `points`, what was left out and why, and, in `not_done`, what it is not. `crc32` says which
  points it belongs to.

**They show the home: keep them out of the repository.** Git and the build of the image ignore `points/`, and every `*.pts` and `*.pts.gz` elsewhere, but for the made-up ones of the tests.

## Showing it

In `.env` on the station, then `docker compose up -d`:

```sh
HEXAPOD_POINTS_FILE=room.pts
```

That is the name of a file in `points/` of the checkout, or in the folder `HEXAPOD_POINTS_DIR`. **Empty, as it is by default, nothing is served.** Without Docker it is the parameter `points_file`, a whole path.
**Whoever reaches port 8090 can then fetch the room**, without a login, see [SECURITY.md](../SECURITY.md).

A new file of the same name is served within a second, without a restart. The gateway looks twice a second whether the files changed, and what it serves and why not is a line in its log.

| The gateway serves no points when | |
|---|---|
| the file does not begin with `PTS1` and a header this page describes | |
| its length is not what its number of points takes | so never half a file |
| it has none, or more than 1,000,000 | more were never tried |
| a number of the box or the gap is none, infinite, or a size below zero | |

Then the address answers `404`, also when it served a good file before. A `.pts.gz` or a sheet whose checksum is not that of the points is left out, and the log says so: an old sheet
would give new points the wrong date.

In the viewer, `points` in the robot panel. Nothing is fetched before it is pressed.

## The format, PTS1

Little-endian, without gaps: a header of 64 bytes, all the places, all the colours. `n` points take `64 + 9 n` bytes.

| At | Type | |
|---|---|---|
| 0 | 4 bytes | `PTS1` |
| 4 | u32 | 64, the length of the header |
| 8 | u32 | `n`, how many points |
| 12 | u32 | 0: every point is a measured pixel. 1: points were added in between. The tool always writes 0; the viewer says it of a file with 1 |
| 16 | 3 × f32 | the lowest corner of the box around them, metres |
| 28 | 3 × f32 | the size of that box |
| 40 | f32 | how far a point is from its neighbour, for each metre it is from the lens: what makes it as large on the screen as its pixel was |
| 44 | 20 bytes | zero |
| 64 | `n` × 3 × u16 | x y z: corner + size × value / 65535. In a box of 6.5 m a step is 0.1 mm, far below the noise of the depth |
| 64 + 6 `n` | `n` × 3 × u8 | red, green, blue, sRGB |

The layout is what the graphics card takes, so the viewer needs no loop over the points.

**Metres, x to the left, y up, z ahead of the camera, and the origin is the depth lens.** Up is by the accelerometer, which is not calibrated. That is the splat of the same recording
after the half turn the viewer gives a splat, so the two lie on each other.

## Limits

- **Nobody has seen the points in the viewer yet.** In the trial page they come from, the owner saw the room and said that it looked right, on 2 January 2027;
  see section 12 of [the research](../docs/research/09b-streaming-godot.md), in Italian.
- **Where they are beside the robot is not measured.** The lens is put where the walk began, on the grid, so the floor of the room is below the grid by the height of the camera, and what the camera saw ahead
  is to the right of where the robot looked then. They stay there while the robot walks and turns.
- **500,000 points were drawn on the iPhone in another way than the viewer uses.** The way of the viewer was measured there with fewer only.
- One viewpoint, and the noise of the depth: as for [a splat](splat-from-camera.md#limits).

## The tests

| Where | What |
|---|---|
| `src/hexapod_perception/test/test_points_from_camera.py` | the tool, on a made-up floor with a box: the places within 1 mm, the colours, the refusals |
| `src/hexapod_gateway/test/test_points_file.cpp` | what is served and what is not, a file replaced while somebody fetches it |
| `src/hexapod_viewer/test/test_points.gd` | the reader, the words, the switch. `test/check.sh` fetches the points through a real gateway |

All three read `src/hexapod_gateway/test/fixtures/points.pts`, five made-up points, and the first holds that file against the tool.

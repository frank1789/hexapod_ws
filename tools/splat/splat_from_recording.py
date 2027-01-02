#!/usr/bin/env python3
"""Make a Gaussian splat of a recording of the depth camera: one Gaussian for each depth pixel.

    splat_from_recording.py <recording> room.ply --count 300000

Nothing is trained and nothing is guessed: a pixel without a depth or without a colour of its own
gives no Gaussian. What was left out, and why, is in room.json beside it. It needs Python 3.10 and
numpy, no ROS. The axes, the sums and the limits are in doc/splat-from-camera.md.
"""

import argparse
import datetime
import json
import pathlib
import sys

import numpy as np
from camera_recording import METRES_IN_DEPTH_UNIT, RecordingError, read

# How Intel sells the D455: good from 0.6 to 6 m. Beyond, the noise of the depth goes on growing.
FARTHEST_M = 6.0
# The size of a Gaussian, one standard deviation, in distances to its neighbour: at the corner
# between four of them, 1.2 deviations from each, they still cover what is behind by nine tenths.
SPREAD = 0.6
# Along the ray, as a share of the size across it.
THICKNESS = 0.1
OPACITY = 0.95
# The constant part of the spherical harmonics, as 3D Gaussian Splatting writes a colour.
SH_C0 = 0.28209479177387814

GRAVITY = 9.81
# That of the D455 reads 4 % low. Further off than this share, the camera was being pushed.
GRAVITY_TOLERANCE = 0.1
# How far the columns of a rotation may be from length one and a right angle.
ROTATION_TOLERANCE = 1e-3

# By how many pixels of the colour picture something nearer has to stand aside before it hides what
# is behind it. Less is the rounding of the pixels, and the colour of a neighbour.
HIDDEN_BY_PIXELS = 2.0

# A pixel moved if the first and the second half of the recording differ by more than this share,
# and the camera did not stand still if more than this share of the pixels moved.
MOVED_BY = 0.1
MOST_MOVED = 0.1

FIELDS = ["x", "y", "z", "nx", "ny", "nz", "f_dc_0", "f_dc_1", "f_dc_2", "opacity"]
FIELDS += ["scale_0", "scale_1", "scale_2", "rot_0", "rot_1", "rot_2", "rot_3"]

NOT_DONE = [
    "not trained: every Gaussian is a depth pixel, with the noise of the depth",
    "one viewpoint: behind what the camera saw there is nothing",
    "not aligned to the robot: the origin is the depth lens, not a place of the robot",
]


class Lens:
    """How a lens draws, out of its camera_info, as ReadIntrinsics of depth_alignment.cc takes it.

    The centre of the first pixel is at 0, 0.
    """

    def __init__(self, sheet):
        self.width, self.height = sheet["width"], sheet["height"]
        k = np.array(sheet["k"], dtype=float)
        d = np.array(sheet["d"], dtype=float)
        if k.shape != (9,) or not np.isfinite(k).all() or k[0] <= 0 or k[4] <= 0:
            raise RecordingError("a lens without a focal length: the camera has no calibration")
        if sheet["distortion_model"] != "plumb_bob":
            raise RecordingError(f"the distortion is '{sheet['distortion_model']}', not plumb_bob")
        if d.size not in (0, 5) or not np.isfinite(d).all():
            raise RecordingError("plumb_bob has five coefficients, all of them numbers")
        self.fx, self.fy, self.ppx, self.ppy = k[0], k[4], k[2], k[5]
        self.distortion = d if d.size else np.zeros(5)


def read_extrinsics(sheet):
    """Give R and t of `other = R * depth + t`, as ReadExtrinsics of depth_alignment.cc does."""
    rotation = np.array(sheet["rotation_by_columns"], dtype=float)
    translation = np.array(sheet["translation_m"], dtype=float)
    if rotation.shape != (9,) or translation.shape != (3,) or not np.isfinite(translation).all():
        raise RecordingError("the extrinsics are not nine numbers and three")
    rotation = rotation.reshape(3, 3).T
    if not np.allclose(rotation.T @ rotation, np.eye(3), rtol=0, atol=ROTATION_TOLERANCE):
        raise RecordingError("the extrinsics between the lenses hold no rotation")
    if np.array_equal(rotation, np.eye(3)) and not translation.any():
        raise RecordingError("the extrinsics are the identity, the placeholder for no calibration")
    return rotation, translation


def lower_median(pictures, no_data=None):
    """Give the middle value of each pixel, and how often it had one.

    Of an even number the lower one and not the mean: between a thing and the wall behind it there
    is nothing, and a pixel on its edge has both.
    """
    ordered = np.sort(pictures, axis=0)
    missing = np.zeros(ordered.shape[1:], dtype=int)
    if no_data is not None:
        missing = (pictures == no_data).sum(axis=0)
        if no_data != 0:
            raise ValueError("only 0 is sorted to the front")
    seen = len(pictures) - missing
    middle = np.minimum(missing + np.maximum(seen - 1, 0) // 2, len(pictures) - 1)
    return np.take_along_axis(ordered, middle[np.newaxis], axis=0)[0], seen


def share_that_moved(depth):
    """Say how much of the picture was elsewhere in the second half of the recording."""
    if len(depth) < 2:
        return 0.0
    half = len(depth) // 2
    first, seen_first = lower_median(depth[:half], no_data=0)
    second, seen_second = lower_median(depth[half:], no_data=0)
    both = (seen_first > 0) & (seen_second > 0)
    if not both.any():
        return 0.0
    first, second = first[both].astype(float), second[both].astype(float)
    return float(np.mean(np.abs(first - second) > MOVED_BY * np.minimum(first, second)))


def directions(lens, columns, rows):
    """Give where a depth pixel looks: the point of its ray that is one metre ahead."""
    across = (columns - lens.ppx) / lens.fx
    down = (rows - lens.ppy) / lens.fy
    return np.stack([across, down, np.ones_like(across)], axis=-1)


def project(lens, points):
    """Give the place in the picture of points before the lens, as DepthAlignment::Project does."""
    with np.errstate(divide="ignore", invalid="ignore"):
        across, down = points[..., 0] / points[..., 2], points[..., 1] / points[..., 2]
        k1, k2, p1, p2, k3 = lens.distortion
        squared = across**2 + down**2
        stretch = 1 + ((k3 * squared + k2) * squared + k1) * squared
        across, down = across * stretch, down * stretch
        x = across + 2 * p1 * across * down + p2 * (squared + 2 * across**2)
        y = down + 2 * p2 * across * down + p1 * (squared + 2 * down**2)
        behind = points[..., 2] <= 0
    return (
        np.where(behind, -np.inf, x * lens.fx + lens.ppx),
        np.where(behind, -np.inf, y * lens.fy + lens.ppy),
    )


def nearest_in_colour(depth_lens, colour_lens, move, columns, rows, metres):
    """Give the nearest distance over each colour pixel, as DepthAlignment::Align fills them."""
    corners = []
    for shift in (-0.5, 0.5):
        points = directions(depth_lens, columns + shift, rows + shift) * metres[:, np.newaxis]
        x, y = project(colour_lens, points @ move[0].T + move[1])
        corners += [x + 0.5, y + 0.5]
    left, top, right, bottom = corners
    inside = (left > -1) & (top > -1) & (right > -1) & (bottom > -1)
    for x, y in ((left, top), (right, bottom)):
        inside &= (x < colour_lens.width) & (y < colour_lens.height)
    left, top, right, bottom = (
        np.maximum(value[inside], 0).astype(int) for value in (left, top, right, bottom)
    )
    metres = metres[inside]
    nearest = np.full((colour_lens.height, colour_lens.width), np.inf)
    for down in range(int((bottom - top).max(initial=-1)) + 1):
        for across in range(int((right - left).max(initial=-1)) + 1):
            there = (top + down <= bottom) & (left + across <= right)
            np.minimum.at(nearest, (top[there] + down, left[there] + across), metres[there])
    return nearest


def levelling(gravity):
    """Give the turn that puts up where it belongs, at -y, by the shortest way.

    At rest the accelerometer feels what holds it up, so what it reports points up.
    """
    if gravity is None:
        raise RecordingError("no gravity was recorded, so which way is down is not known")
    samples = np.array(gravity["samples"], dtype=float)
    if samples.ndim != 2 or samples.shape[1] != 3 or not np.isfinite(samples).all():
        raise RecordingError("the samples of the accelerometer are not three numbers each")
    felt = np.median(samples, axis=0)
    strength = np.linalg.norm(felt)
    if abs(strength / GRAVITY - 1) > GRAVITY_TOLERANCE:
        raise RecordingError(f"the accelerometer felt {strength:.2f} m/s^2, so it was not at rest")
    # The two lenses of the identity without a distance are refused, so the rotation alone is asked.
    turn = np.array(gravity["depth_to_accelerometer"]["rotation_by_columns"], dtype=float)
    turn = turn.reshape(3, 3).T
    if not np.allclose(turn.T @ turn, np.eye(3), rtol=0, atol=ROTATION_TOLERANCE):
        raise RecordingError("the extrinsics to the accelerometer hold no rotation")
    up = turn.T @ felt / strength
    wanted = np.array([0.0, -1.0, 0.0])
    cosine = up @ wanted
    if cosine < -1 + 1e-9:
        # Upside down there is no shortest way. This one goes on looking ahead.
        return np.diag([-1.0, -1.0, 1.0])
    x, y, z = np.cross(up, wanted)
    cross = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + cross + cross @ cross / (1 + cosine)


def evenly(columns, rows, count):
    """Choose so many pixels spread evenly over the picture, the same ones every time.

    By the R2 sequence, whose first members are far from each other wherever one looks.
    """
    order = np.mod(columns * 0.7548776662466927 + rows * 0.5698402909980532, 1.0)
    return np.sort(np.argsort(order, kind="stable")[:count])


def turned_to(rays):
    """Give the quaternions, w first, that turn the z of a Gaussian into each direction."""
    unit = rays / np.linalg.norm(rays, axis=1, keepdims=True)
    turns = np.stack([1 + unit[:, 2], -unit[:, 1], unit[:, 0], np.zeros(len(unit))], axis=1)
    return turns / np.linalg.norm(turns, axis=1, keepdims=True)


def make_splat(sheet, depth, colour, count=None, farthest_m=FARTHEST_M, axes="level"):
    """Give the rows of the splat, in the order of FIELDS, and what is to be said of it."""
    if count is not None and count < 1:
        raise RecordingError("at least one Gaussian has to be asked for")
    if not farthest_m > 0:
        raise RecordingError("the farthest distance has to be more than 0")
    depth_lens = Lens(sheet["depth"]["lens"])
    colour_lens = Lens(sheet["colour"]["lens"])
    if depth_lens.distortion.any():
        raise RecordingError("the depth lens distorts, and only a rectified depth is known here")
    move = read_extrinsics(sheet["depth_to_colour"])
    level = levelling(sheet["accelerometer"]) if axes == "level" else np.eye(3)
    moved = share_that_moved(depth)
    if moved > MOST_MOVED:
        raise RecordingError(f"{moved:.0%} of the picture moved: the camera has to stand still")

    middle, seen = lower_median(depth, no_data=0)
    dropped = {"no_depth": int((seen == 0).sum())}
    steady = 2 * seen >= len(depth)
    dropped["depth_in_under_half_of_the_pictures"] = int(((seen > 0) & ~steady).sum())
    rows, columns = np.nonzero(steady)
    metres = middle[rows, columns] * METRES_IN_DEPTH_UNIT

    # Before anything is left out: what is too far still hides, and what is near hides it.
    nearest = nearest_in_colour(depth_lens, colour_lens, move, columns, rows, metres)

    def keep(which, reason):
        nonlocal rows, columns, metres
        dropped[reason] = int((~which).sum())
        rows, columns, metres = rows[which], columns[which], metres[which]

    keep(metres <= farthest_m, "farther_than_the_limit")
    points = directions(depth_lens, columns, rows) * metres[:, np.newaxis]
    x, y = (np.floor(place + 0.5) for place in project(colour_lens, points @ move[0].T + move[1]))
    inside = (x >= 0) & (y >= 0) & (x < colour_lens.width) & (y < colour_lens.height)
    keep(inside, "outside_the_colour_picture")
    x, y = x[inside].astype(int), y[inside].astype(int)
    aside = np.linalg.norm(move[1]) * colour_lens.fx * (1 / nearest[y, x] - 1 / metres)
    in_sight = aside <= HIDDEN_BY_PIXELS
    keep(in_sight, "hidden_from_the_colour_lens")
    x, y = x[in_sight], y[in_sight]

    usable = len(metres)
    if usable == 0:
        raise RecordingError(f"no pixel has both a depth and a colour: {dropped}")
    chosen = evenly(columns, rows, usable if count is None else count)
    dropped["thinned_out"] = usable - len(chosen)
    rows, columns, metres, x, y = (values[chosen] for values in (rows, columns, metres, x, y))

    rays = directions(depth_lens, columns, rows) @ level.T
    places = rays * metres[:, np.newaxis]
    # Those that are left stand further apart, and have to cover what was between them.
    spacing = metres / depth_lens.fx * np.sqrt(usable / len(chosen))
    across = np.log(SPREAD * spacing)
    splat = np.zeros((len(chosen), len(FIELDS)), dtype="<f4")
    splat[:, 0:3] = places
    splat[:, 6:9] = (lower_median(colour)[0][y, x] / 255.0 - 0.5) / SH_C0
    splat[:, 9] = np.log(OPACITY / (1 - OPACITY))
    splat[:, 10:13] = np.stack([across, across, across + np.log(THICKNESS)], axis=1)
    splat[:, 13:17] = turned_to(rays)
    if not np.isfinite(splat).all():
        raise RecordingError("a Gaussian came out with a value that is no number")

    frame = sheet["depth"]["frame_id"]
    report = {
        "unit": "metre",
        "frame": f"{frame}, turned so that gravity points along +y" if axes == "level" else frame,
        "axes": "x to the right, y down, z ahead of the camera; the origin is the depth lens",
        "turn_from_the_frame_by_rows": level.tolist(),
        "gaussians": len(chosen),
        "pixels": int(middle.size),
        "dropped": dropped,
        "pictures": {"depth": len(depth), "colour": len(colour)},
        "share_of_pixels_that_moved": round(moved, 4),
        "farthest_m": farthest_m,
        "depth_range_m": [round(float(metres.min()), 3), round(float(metres.max()), 3)],
        "box_m": [places.min(axis=0).round(3).tolist(), places.max(axis=0).round(3).tolist()],
        "not_done": NOT_DONE,
    }
    return splat, report


def write_ply(path, splat):
    header = ["ply", "format binary_little_endian 1.0"]
    header += ["comment metres; x to the right, y down, z ahead; not trained"]
    header += [f"element vertex {len(splat)}"]
    header += [f"property float {name}" for name in FIELDS] + ["end_header"]
    with open(path, "wb") as file:
        file.write(("\n".join(header) + "\n").encode("ascii"))
        file.write(splat.astype("<f4").tobytes())


def check_output(recording, output, may_overwrite, *more):
    """Refuse an output that would destroy something, in the recording whatever was asked."""
    paths = (output, output.with_suffix(".json"), *more)
    for path in paths:
        if path.resolve().is_relative_to(recording.resolve()):
            raise RecordingError(f"{path} is inside the recording, which stays as it was heard")
    for path in paths:
        if path.exists() and not may_overwrite:
            raise RecordingError(f"{path} is there already; --overwrite replaces it")


def source_of(sheet, recording):
    """Say which recording it was, when, and what was listened to."""
    began = datetime.datetime.fromtimestamp(
        min(sheet["depth"]["stamps_ns"]) // 10**9, datetime.timezone.utc
    )
    return {
        "recording": recording.resolve().name,
        "recorded_utc": began.strftime("%Y-%m-%dT%H:%M:%SZ"),
        "topics": sheet["source"],
    }


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("recording", type=pathlib.Path, help="the folder of a recording")
    parser.add_argument("output", type=pathlib.Path, help="the .ply; a .json goes beside it")
    parser.add_argument("--count", type=int, help="at most so many Gaussians, spread evenly")
    parser.add_argument("--farthest", type=float, default=FARTHEST_M, help="in metres")
    parser.add_argument(
        "--axes",
        choices=["level", "camera"],
        default="level",
        help="level: y is down by the accelerometer. camera: as the depth lens looks",
    )
    parser.add_argument("--overwrite", action="store_true", help="replace a .ply and its .json")
    options = parser.parse_args(arguments)
    if options.output.suffix != ".ply":
        parser.error("the output has to end in .ply")
    try:
        check_output(options.recording, options.output, options.overwrite)
        sheet, depth, colour = read(options.recording)
        splat, report = make_splat(
            sheet, depth, colour, options.count, options.farthest, options.axes
        )
        source = source_of(sheet, options.recording)
        report = {"file": options.output.name, **source, **report}
        write_ply(options.output, splat)
        text = json.dumps(report, indent=2) + "\n"
        options.output.with_suffix(".json").write_text(text, encoding="utf-8")
    except (RecordingError, OSError) as error:
        print(f"splat_from_recording: {error}", file=sys.stderr)
        return 1
    print(text, end="")
    if options.count is not None and len(splat) < options.count:
        print(f"only {len(splat)} pixels had a depth and a colour", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Make a cloud of coloured points of a recording of the depth camera: one for each depth pixel.

    points_from_recording.py <recording> points/room.pts

The viewer of the dashboard shows it, the web page included, where the gateway serves it. A pixel
without a depth or without a colour of its own gives no point, and nothing is added between them.
Beside the .pts go the same compressed, and a .json that says what it is. It needs Python 3.10 and
numpy, no ROS. The file is described in doc/points-from-camera.md.
"""

import argparse
import gzip
import json
import os
import pathlib
import struct
import sys
import zlib

from camera_recording import RecordingError, read
import numpy as np
from splat_from_recording import FARTHEST_M, SH_C0, check_output, make_splat, source_of

# numpy spells it so. cspell:ignore rint
MAGIC = b"PTS1"
HEADER_BYTES = 64
# What the gateway and the viewer take, see points_file.h and points_file.gd.
MOST_POINTS = 1_000_000
STEPS = 65535
# Out of the frame of the recording, y down, into that of the viewer, y up.
TO_VIEWER = np.array([-1.0, -1.0, 1.0])

NOT_DONE = [
    "one viewpoint: behind what the camera saw there is nothing",
    "not aligned to the robot: the origin is the depth lens, not a place of the robot",
    "not measured against the room: the noise of the depth is in it",
]


def encode(places, colours, gap):
    """Give the bytes of the file. `places` in metres, y up; `colours` as sRGB bytes.

    `gap` is how far a point is from its neighbour for each metre it is from the lens.
    """
    if not 1 <= len(places) <= MOST_POINTS:
        raise RecordingError(f"{len(places)} points, and a file holds 1 to {MOST_POINTS}")
    low = places.min(axis=0).astype("<f4")
    size = np.maximum(places.max(axis=0) - low, 0).astype("<f4")
    # A flat cloud has no size across, and all its points are at step 0 there.
    share = (places - low) / np.where(size > 0, size, 1)
    steps = np.clip(np.rint(share * STEPS), 0, STEPS).astype("<u2")
    header = struct.pack("<4s3I3f3ff", MAGIC, HEADER_BYTES, len(places), 0, *low, *size, gap)
    return header.ljust(HEADER_BYTES, b"\0") + steps.tobytes() + colours.astype("u1").tobytes()


def make_points(sheet, depth, colour, count=None, farthest_m=FARTHEST_M, axes="level"):
    """Give the bytes of the file, and what is to be said of it."""
    splat, told = make_splat(sheet, depth, colour, count, farthest_m, axes)
    places = splat[:, :3].astype(float) * TO_VIEWER
    colours = np.rint((splat[:, 6:9] * SH_C0 + 0.5) * 255)
    usable = len(splat) + told["dropped"]["thinned_out"]
    gap = (usable / len(splat)) ** 0.5 / sheet["depth"]["lens"]["k"][0]
    body = encode(places, colours, gap)
    low, high = places.min(axis=0), places.max(axis=0)
    frame = sheet["depth"]["frame_id"]
    report = {
        # The gateway serves the .pts and this sheet as a pair only while this is so.
        "crc32": f"{zlib.crc32(body):08x}",
        "points": len(splat),
        "unit": "metre",
        "frame": f"{frame}, levelled by the accelerometer" if axes == "level" else frame,
        "axes": "x to the left, y up, z ahead of the camera; the origin is the depth lens",
        "box_m": [low.round(3).tolist(), high.round(3).tolist()],
        "step_mm": ((high - low) * 1000 / STEPS).round(4).tolist(),
    }
    same = ("pixels", "dropped", "pictures", "share_of_pixels_that_moved")
    same += ("farthest_m", "depth_range_m")
    report.update({name: told[name] for name in same})
    report["not_done"] = NOT_DONE
    return body, report


def write_whole(path, content):
    """Write under another name first: the gateway may be looking, and shall not see half of it."""
    unfinished = path.with_name(path.name + ".unfinished")
    try:
        unfinished.write_bytes(content)
        os.replace(unfinished, path)
    finally:
        unfinished.unlink(missing_ok=True)


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("recording", type=pathlib.Path, help="the folder of a recording")
    parser.add_argument("output", type=pathlib.Path, help="the .pts; .pts.gz and .json go beside")
    parser.add_argument("--count", type=int, help="at most so many points, spread evenly")
    parser.add_argument("--farthest", type=float, default=FARTHEST_M, help="in metres")
    parser.add_argument(
        "--axes",
        choices=["level", "camera"],
        default="level",
        help="level: y is up by the accelerometer. camera: as the depth lens looks",
    )
    parser.add_argument("--overwrite", action="store_true", help="replace the files of that name")
    options = parser.parse_args(arguments)
    if options.output.suffix != ".pts":
        parser.error("the output has to end in .pts")
    packed = options.output.with_suffix(".pts.gz")
    try:
        check_output(options.recording, options.output, options.overwrite, packed)
        sheet, depth, colour = read(options.recording)
        body, report = make_points(
            sheet, depth, colour, options.count, options.farthest, options.axes
        )
        report = {"file": options.output.name, **source_of(sheet, options.recording), **report}
        text = json.dumps(report, indent=2) + "\n"
        write_whole(packed, gzip.compress(body, 9, mtime=0))
        write_whole(options.output, body)
        write_whole(options.output.with_suffix(".json"), text.encode("utf-8"))
    except (RecordingError, OSError) as error:
        print(f"points_from_recording: {error}", file=sys.stderr)
        return 1
    print(text, end="")
    if options.count is not None and report["points"] < options.count:
        print(f"only {report['points']} pixels had a depth and a colour", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""The splat made from the depth camera, from a made-up scene whose surfaces are known. No camera.

The tools are in tools/splat, which the image is built without: only src/ is copied. So this file is
here, and looks for them when it runs. Three tests need more than Python and numpy, and are skipped
without it: ROS, the engine of the viewer (GODOT), and hexapod_voxelise. doc/splat-from-camera.md
has the command that runs them all.
"""

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import threading
from types import SimpleNamespace

import numpy as np
import pytest

SOURCES = Path(__file__).resolve().parents[2]
TOOL = SOURCES.parent / "tools" / "splat"
sys.path.insert(0, str(TOOL))

import camera_recording  # noqa: E402
from camera_recording import Collector, RecordingError  # noqa: E402
import splat_from_recording as tool  # noqa: E402

# The scene, in metres, y down, seen from 0, 0, 0: a floor, green to the left and blue to the right,
# and a red box on it. Beyond it is nothing.
FLOOR_Y = 0.5
BOX = np.array([[-0.2, 0.2, 1.2], [0.2, 0.5, 1.6]])
RED, GREEN, BLUE = (200, 30, 20), (20, 180, 40), (30, 50, 210)

# The camera looks 20 degrees down.
PITCH = np.radians(20)
LEVEL = np.array([[1, 0, 0], [0, np.cos(PITCH), np.sin(PITCH)], [0, -np.sin(PITCH), np.cos(PITCH)]])
# The colour lens is 12 cm to the right, twice as far as on the D455, and turned by a degree.
TURN = np.radians(1)
TO_COLOUR = np.array([[np.cos(TURN), 0, np.sin(TURN)], [0, 1, 0], [-np.sin(TURN), 0, np.cos(TURN)]])
COLOUR_MOVE = np.array([-0.12, 0.002, 0.001])
# The accelerometer lies on its side, so that a turn taken the wrong way round shows.
TO_ACCELEROMETER = np.array([[0.0, 1, 0], [0, 0, 1], [1, 0, 0]])

DEPTH_LENS = {
    "width": 212,
    "height": 120,
    "k": [107.0, 0, 106.0, 0, 107.0, 59.0, 0, 0, 1],
    "distortion_model": "plumb_bob",
    "d": [0.0] * 5,
}
COLOUR_LENS = {
    "width": 320,
    "height": 240,
    "k": [191.0, 0, 160.0, 0, 190.0, 121.0, 0, 0, 1],
    "distortion_model": "plumb_bob",
    "d": [-0.0566, 0.0622, -0.0002, 0.0005, -0.0197],
}


def rays_of(lens):
    """Where each pixel looks, one metre ahead, the distortion taken out by trying again."""
    fx, ppx, fy, ppy = (lens["k"][i] for i in (0, 2, 4, 5))
    k1, k2, p1, p2, k3 = lens["d"]
    column, row = np.meshgrid(np.arange(lens["width"]), np.arange(lens["height"]))
    seen_x, seen_y = (column - ppx) / fx, (row - ppy) / fy
    x, y = seen_x, seen_y
    for _ in range(50):
        r2 = x * x + y * y
        stretch = 1 + k1 * r2 + k2 * r2**2 + k3 * r2**3
        u, v = x * stretch, y * stretch
        x = x + seen_x - (u + 2 * p1 * u * v + p2 * (r2 + 2 * u * u))
        y = y + seen_y - (v + 2 * p2 * u * v + p1 * (r2 + 2 * v * v))
    return np.stack([x, y, np.ones_like(x)], axis=-1)


def look(origin, rays):
    """How far along each ray the scene begins, infinite for nothing, and its colour there."""
    with np.errstate(divide="ignore", invalid="ignore"):
        floor = (FLOOR_Y - origin[1]) / rays[..., 1]
        floor = np.where(floor > 0, floor, np.inf)
        sides = np.sort((BOX[:, np.newaxis, np.newaxis] - origin) / rays, axis=0)
    enter, leave = sides[0].max(axis=-1), sides[1].min(axis=-1)
    box = np.where((enter <= leave) & (enter > 0), enter, np.inf)
    left = origin[0] + np.where(np.isfinite(floor), floor, 0) * rays[..., 0] < 0
    ground = np.where(left[..., np.newaxis], GREEN, BLUE)
    colour = np.where((box <= floor)[..., np.newaxis], RED, ground)
    nearest = np.minimum(box, floor)
    colour[~np.isfinite(nearest)] = 255
    return nearest, colour.astype(np.uint8)


def scene():
    """What both lenses see of it: metres ahead of the depth lens, and the colour picture."""
    metres, _ = look(np.zeros(3), rays_of(DEPTH_LENS) @ LEVEL.T)
    at = LEVEL @ (TO_COLOUR.T @ -COLOUR_MOVE)
    _, colour = look(at, rays_of(COLOUR_LENS) @ TO_COLOUR @ LEVEL.T)
    return metres, colour


def millimetres(metres):
    return np.where(metres < 60, np.round(np.minimum(metres, 60) * 1000), 0).astype("<u2")


def recorded(pictures=3):
    """A recording of the scene, as camera_recording.read gives it."""
    metres, colour = scene()
    sheet = {
        "depth": {"frame_id": "depth_frame", "lens": dict(DEPTH_LENS)},
        "colour": {"frame_id": "colour_frame", "lens": dict(COLOUR_LENS)},
        "depth_to_colour": {
            "rotation_by_columns": TO_COLOUR.T.ravel().tolist(),
            "translation_m": COLOUR_MOVE.tolist(),
        },
        "accelerometer": {
            "samples": [(TO_ACCELEROMETER @ LEVEL.T @ [0, -9.4, 0]).tolist()] * 5,
            "depth_to_accelerometer": {
                "rotation_by_columns": TO_ACCELEROMETER.T.ravel().tolist(),
                "translation_m": [0.03, 0.0, 0.0],
            },
        },
    }
    depth = np.stack([millimetres(metres)] * pictures)
    return sheet, depth, np.stack([colour] * pictures)


def off_the_scene(places):
    """How far each place is from the nearest surface."""
    outside = np.maximum(np.maximum(BOX[0] - places, places - BOX[1]), 0)
    within = np.minimum(places - BOX[0], BOX[1] - places).min(axis=1)
    box = np.where(within > 0, within, np.linalg.norm(outside, axis=1))
    return np.minimum(np.abs(places[:, 1] - FLOOR_Y), box)


def colours_of(splat):
    return np.round((splat[:, 6:9] * tool.SH_C0 + 0.5) * 255).astype(int)


def test_the_gaussians_lie_on_the_surfaces_with_y_down():
    splat, report = tool.make_splat(*recorded())
    places = splat[:, :3].astype(float)
    # Half a millimetre of rounding, along a ray up to 1.5 times as long as it is deep.
    assert off_the_scene(places).max() < 0.001
    on_floor = np.abs(places[:, 1] - FLOOR_Y) < 0.001
    on_top = (np.abs(places[:, 1] - BOX[0, 1]) < 0.001) & (places[:, 2] > 1.21)
    assert on_floor.sum() > 5000 and on_top.sum() > 50
    # To the right is +x, ahead is +z, and nothing is above the top of the box.
    assert places[:, 1].min() > BOX[0, 1] - 0.001
    assert places[on_floor, 0].min() < -1 and places[on_floor, 0].max() > 1
    assert places[:, 2].min() > 0
    assert report["frame"].startswith("depth_frame, turned")


def test_as_the_camera_looks_the_floor_leans_by_its_tilt():
    splat, report = tool.make_splat(*recorded(), axes="camera")
    places = splat[:, :3].astype(float)
    assert off_the_scene(places @ LEVEL.T).max() < 0.001
    assert report["frame"] == "depth_frame"


def test_the_colours_are_those_of_the_surfaces():
    splat, _ = tool.make_splat(*recorded())
    places, colours = splat[:, :3].astype(float), colours_of(splat)
    on_floor = np.abs(places[:, 1] - FLOOR_Y) < 0.001
    # Near the line between two colours, and around the box, one pixel may decide.
    beside = on_floor & (np.abs(places[:, 0]) > 0.5) & (places[:, 2] < 2.5)
    for side, colour in ((places[:, 0] < 0, GREEN), (places[:, 0] > 0, BLUE)):
        assert (beside & side).sum() > 500
        assert (colours[beside & side] == colour).all()
    front = (np.abs(places[:, 2] - BOX[0, 2]) < 0.001) & (np.abs(places[:, 0]) < 0.17)
    front &= (places[:, 1] > 0.23) & (places[:, 1] < 0.47)
    assert front.sum() > 200
    assert (colours[front] == RED).all()


def test_the_floor_hidden_behind_the_box_is_left_out_and_not_painted_red():
    splat, report = tool.make_splat(*recorded())
    assert report["dropped"]["hidden_from_the_colour_lens"] > 50
    places, colours = splat[:, :3].astype(float), colours_of(splat)
    on_floor = (np.abs(places[:, 1] - FLOOR_Y) < 0.001) & (off_the_box(places) > 0.02)
    red = on_floor & (colours == RED).all(axis=1)
    # Two pixels of the colour picture around the outline of the box, which is some 130 long.
    assert red.sum() < 60


def off_the_box(places):
    return np.linalg.norm(np.maximum(np.maximum(BOX[0] - places, places - BOX[1]), 0), axis=1)


def test_every_pixel_is_a_gaussian_or_counted_with_its_reason():
    sheet, depth, colour = recorded(4)
    metres, _ = scene()
    _, before = tool.make_splat(sheet, depth, colour)
    hole = (slice(100, 110), slice(60, 70))
    assert np.isfinite(metres[hole]).all()
    depth[(slice(None), *hole)] = 0
    # One picture of four is not enough, two are.
    depth[(slice(1, 4), slice(100, 110), slice(120, 130))] = 0
    depth[(slice(2, 4), slice(100, 110), slice(140, 150))] = 0
    splat, report = tool.make_splat(sheet, depth, colour)
    dropped = report["dropped"]
    assert len(splat) == report["gaussians"] == before["gaussians"] - 200
    assert dropped["no_depth"] == before["dropped"]["no_depth"] + 100
    assert dropped["depth_in_under_half_of_the_pictures"] == 100
    nothing = int((~(metres < 60)).sum())
    assert before["dropped"]["no_depth"] == nothing > 1000
    far = int(((metres < 60) & (np.round(metres * 1000) > 6000)).sum())
    assert dropped["farther_than_the_limit"] == far > 50
    assert dropped["outside_the_colour_picture"] > 1000
    assert report["gaussians"] + sum(dropped.values()) == report["pixels"] == 212 * 120
    # And there is none in the hole: every ray through it is free.
    middle = rays_of(DEPTH_LENS)[104, 64] @ LEVEL.T
    unit = splat[:, :3] / np.linalg.norm(splat[:, :3], axis=1, keepdims=True)
    assert (unit @ (middle / np.linalg.norm(middle))).max() < np.cos(np.radians(1.2))


def test_the_limit_of_the_distance_is_kept():
    _, near = tool.make_splat(*recorded(), farthest_m=1.5)
    assert 1.45 < near["depth_range_m"][1] <= 1.5
    assert near["farthest_m"] == 1.5


def test_what_is_outside_the_colour_picture_takes_no_colour_from_its_edge():
    splat, _ = tool.make_splat(*recorded())
    seen = splat[:, :3].astype(float) @ LEVEL @ TO_COLOUR.T + COLOUR_MOVE
    # The distortion, left out here, moves a place at the edge by three pixels or so.
    column = seen[:, 0] / seen[:, 2] * 191 + 160
    assert column.min() > -4 and column.max() < 324
    assert column.min() < 3 and column.max() > 317


def test_a_count_is_kept_evenly_spread_and_the_same_every_time():
    whole, _ = tool.make_splat(*recorded())
    splat, report = tool.make_splat(*recorded(), count=2000)
    again, _ = tool.make_splat(*recorded(), count=2000)
    assert len(splat) == report["gaussians"] == 2000
    assert report["dropped"]["thinned_out"] == len(whole) - 2000
    assert np.array_equal(splat, again)
    share = 2000 / len(whole)
    for cut in (whole[:, 0] < 0, whole[:, 2] < 1.5, whole[:, 2] > 3):
        part = {tuple(place) for place in whole[cut, :3]}
        kept = sum(tuple(place) in part for place in splat[:, :3])
        assert kept == pytest.approx(share * len(part), rel=0.1)
    # Fewer, so each covers more: the area of all of them together stays.
    area = [np.exp(2 * one[:, 10]).sum() / (one[:, 2] ** 2).mean() for one in (whole, splat)]
    assert area[1] == pytest.approx(area[0], rel=0.05)
    more, report = tool.make_splat(*recorded(), count=10**6)
    assert len(more) == len(whole) and report["dropped"]["thinned_out"] == 0


def test_a_gaussian_is_as_wide_as_its_pixel_and_thin_along_its_ray():
    sheet, depth, colour = recorded()
    splat, _ = tool.make_splat(sheet, depth, colour, axes="camera")
    sizes = np.exp(splat[:, 10:13])
    assert sizes[:, 0] == pytest.approx(0.6 * splat[:, 2] / 107, rel=1e-4)
    assert np.array_equal(splat[:, 10], splat[:, 11])
    assert sizes[:, 2] == pytest.approx(0.1 * sizes[:, 0], rel=1e-4)
    for axes in ("camera", "level"):
        splat, _ = tool.make_splat(sheet, depth, colour, axes=axes)
        w, x, y, z = splat[:, 13:17].T.astype(float)
        assert w**2 + x**2 + y**2 + z**2 == pytest.approx(1, abs=1e-5)
        # The third column of the matrix of a quaternion: where it turns z.
        thin = np.stack([2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x**2 + y**2)], 1)
        ray = splat[:, :3] / np.linalg.norm(splat[:, :3], axis=1, keepdims=True)
        assert np.abs(thin - ray).max() < 1e-5
    assert 1 / (1 + np.exp(-splat[:, 9])) == pytest.approx(0.95, abs=1e-5)


def test_the_noise_of_the_depth_is_cut_and_an_edge_stays_on_one_side():
    sheet, depth, colour = recorded(15)
    noise = np.random.default_rng(1).normal(0, 20, depth.shape)
    noisy = np.where(depth > 0, np.maximum(depth + noise, 1), 0).astype("<u2")
    errors = []
    for pictures in (noisy[:1], noisy):
        splat, _ = tool.make_splat(sheet, pictures, colour, farthest_m=2)
        on_floor = np.abs(splat[:, 0]) > 0.5
        errors.append(off_the_scene(splat[on_floor, :3].astype(float)).std())
    assert errors[1] < errors[0] / 2
    # Two of 1 m, two of 3 m: nothing is at 2 m. Missing ones do not count.
    pixel = np.array([3000, 0, 1000, 3000, 1000, 0], dtype="<u2").reshape(6, 1, 1)
    middle, seen = tool.lower_median(pixel, no_data=0)
    assert (middle.item(), seen.item()) == (1000, 4)
    assert tool.lower_median(np.zeros((3, 1, 1), "<u2"), no_data=0)[1].item() == 0


# The numbers of test_depth_alignment.cpp: the C++ and this have to put a point in the same place.
def lens_of(focal, width, height, ppx, ppy, distortion=(0, 0, 0, 0, 0)):
    k = [focal, 0, ppx, 0, focal, ppy, 0, 0, 1]
    sheet = {"width": width, "height": height, "k": k, "d": list(distortion)}
    return tool.Lens({**sheet, "distortion_model": "plumb_bob"})


@pytest.mark.parametrize(
    "distortion, place",
    [
        ((0, 0, 0, 0, 0), (149.5, 100.0)),
        ((0.2, 0, 0, 0, 0), (151.93, 100.0)),
        ((0, 0.8, 0, 0, 0), (151.88, 100.0)),
        ((0, 0, 0, 0.05, 0), (153.18, 100.0)),
        ((0, 0, 0, 0, 3.2), (151.83, 100.0)),
        ((0, 0, 0.05, 0, 0), (149.5, 101.23)),
    ],
)
def test_the_colour_lens_distorts_as_in_depth_alignment(distortion, place):
    lens = lens_of(100, 200, 200, 100, 100, distortion)
    found = tool.project(lens, np.array([0.495, 0.0, 1.0]))
    assert found == pytest.approx(place, abs=0.01)


def test_the_camera_of_this_robot_sees_what_is_straight_ahead_where_it_should():
    """One metre ahead, by hand: -1.07245 / 429.6 - 0.05909 + 0.00025 = -0.06134 of 383.01 pixels.

    Down it is 0.07574 / 429.6 - 0.00011 + 0.0045 = 0.00457 of 382.15.
    """
    depth = {**DEPTH_LENS, "width": 848, "height": 480}
    depth["k"] = [429.59854, 0, 425.07245, 0, 429.59854, 235.92426, 0, 0, 1]
    colour = {**COLOUR_LENS, "width": 640, "height": 480}
    colour["k"] = [383.01315, 0, 319.73804, 0, 382.14862, 243.25072, 0, 0, 1]
    rotation = [0.99999994, 0.00021782, -0.00025136, -0.00021894, 0.99998987, -0.00450132]
    rotation += [0.00025038, 0.00450137, 0.99998987]
    move = [-0.05909024, -0.00010895, 0.00026961]
    extrinsics = {"rotation_by_columns": rotation, "translation_m": move}
    turn, way = tool.read_extrinsics(extrinsics)
    point = tool.directions(tool.Lens(depth), np.array(424.0), np.array(236.0))
    place = tool.project(tool.Lens(colour), turn @ point + way)
    assert place == pytest.approx((296.25, 245.00), abs=0.02)


@pytest.mark.parametrize("metres, shift", [(0.5, 48), (1.0, 24), (4.0, 6)])
def test_the_nearest_is_filled_in_as_in_depth_alignment(metres, shift):
    lens = lens_of(400, 200, 20, 100, 10)
    row, column = (grid.ravel() for grid in np.mgrid[0:20, 60:200])
    move = (np.eye(3), np.array([-0.06, 0, 0]))
    far = np.full(row.size, metres)
    nearest = tool.nearest_in_colour(lens, lens, move, column, row, far)
    assert nearest[10, 60 - shift - 1] == np.inf and nearest[10, 60 - shift] == metres
    assert nearest[10, 200 - shift] == metres and nearest[10, 201 - shift] == np.inf


def broken(change):
    sheet, depth, colour = recorded()
    change(sheet, depth)
    return sheet, depth, colour


@pytest.mark.parametrize(
    "change, words",
    [
        (lambda s, d: s["depth"]["lens"].update(d=[0.1, 0, 0, 0, 0]), "distorts"),
        (lambda s, d: s["colour"]["lens"].update(distortion_model="fisheye"), "fisheye"),
        (lambda s, d: s["colour"]["lens"].update(d=[0.1]), "five"),
        (lambda s, d: s["depth"]["lens"].update(k=[0] * 9), "focal length"),
        (lambda s, d: s["depth_to_colour"].update(rotation_by_columns=[1] * 9), "no rotation"),
        (
            lambda s, d: s.update(
                depth_to_colour={
                    "rotation_by_columns": np.eye(3).ravel().tolist(),
                    "translation_m": [0, 0, 0],
                }
            ),
            "placeholder",
        ),
        (lambda s, d: s.update(accelerometer=None), "no gravity"),
        (lambda s, d: s["accelerometer"].update(samples=[[0, -12, 0]] * 3), "not at rest"),
        (lambda s, d: d.fill(0), "no pixel"),
        (lambda s, d: d[2].fill(500), "moved"),
    ],
)
def test_what_cannot_be_trusted_is_refused(change, words):
    with pytest.raises(RecordingError, match=words):
        tool.make_splat(*broken(change))


def test_a_camera_that_hangs_upside_down_is_levelled_too():
    gravity = recorded()[0]["accelerometer"]
    gravity["samples"] = [(TO_ACCELEROMETER @ [0, 9.8, 0]).tolist()]
    turn = tool.levelling(gravity)
    assert turn @ [0, 1, 0] == pytest.approx([0, -1, 0])
    assert turn @ [0, 0, 1] == pytest.approx([0, 0, 1])
    assert np.linalg.det(turn) == pytest.approx(1)


def picture(pixels, encoding, frame="lens", padding=0, second=7):
    """A message as rclpy gives it, with so many bytes behind each row."""
    rows = pixels.reshape(len(pixels), -1).view(np.uint8)
    padded = np.pad(rows, ((0, 0), (0, padding)), constant_values=99)
    return SimpleNamespace(
        header=SimpleNamespace(stamp=SimpleNamespace(sec=second, nanosec=5), frame_id=frame),
        height=pixels.shape[0],
        width=pixels.shape[1],
        step=padded.shape[1],
        encoding=encoding,
        is_bigendian=0,
        data=padded.tobytes(),
    )


def lens_message(lens):
    return SimpleNamespace(**lens)


def extrinsics_message(extrinsics):
    return SimpleNamespace(
        rotation=extrinsics["rotation_by_columns"], translation=extrinsics["translation_m"]
    )


def fill(collector, pictures=3, encoding="rgb8", padding=0):
    """Tell a collector what the camera would say of the scene."""
    sheet, depth, colour = recorded(pictures)
    if encoding == "bgr8":
        colour = np.ascontiguousarray(colour[..., ::-1])
    collector.add_depth_info(lens_message(DEPTH_LENS))
    collector.add_colour_info(lens_message(COLOUR_LENS))
    collector.add_depth_to_colour(extrinsics_message(sheet["depth_to_colour"]))
    gravity = sheet["accelerometer"]
    collector.add_depth_to_accelerometer(extrinsics_message(gravity["depth_to_accelerometer"]))
    for x, y, z in gravity["samples"]:
        felt = SimpleNamespace(x=x, y=y, z=z)
        header = SimpleNamespace(frame_id="accelerometer")
        collector.add_acceleration(SimpleNamespace(linear_acceleration=felt, header=header))
    for one, other in zip(depth, colour):
        collector.add_depth(picture(one, "16UC1", "depth_frame", padding))
        collector.add_colour(picture(other, encoding, "colour_frame", padding))


@pytest.mark.parametrize("encoding, padding", [("rgb8", 0), ("bgr8", 0), ("rgb8", 6)])
def test_a_recording_comes_back_as_it_was_heard(tmp_path, encoding, padding):
    collector = Collector(3, 5)
    fill(collector, 3, encoding, padding)
    assert collector.missing() == []
    collector.write(tmp_path / "one", {"depth": "/a/depth"})
    sheet, depth, colour = camera_recording.read(tmp_path / "one")
    _, wanted_depth, wanted_colour = recorded(3)
    assert np.array_equal(depth, wanted_depth) and np.array_equal(colour, wanted_colour)
    assert sheet["depth"]["lens"] == DEPTH_LENS and sheet["colour"]["lens"] == COLOUR_LENS
    assert sheet["depth"]["metres_per_unit"] == 0.001
    assert sheet["depth"]["stamps_ns"] == [7_000_000_005] * 3
    assert sheet["depth"]["frame_id"] == "depth_frame"
    assert sheet["source"] == {"depth": "/a/depth"}
    with pytest.raises(OSError):
        collector.write(tmp_path / "one", {})


def test_the_collector_says_what_is_missing_and_writes_nothing(tmp_path):
    collector = Collector(2, 5)
    assert len(collector.missing()) == 7
    collector.add_depth(picture(np.ones((2, 3), "<u2"), "16UC1"))
    assert "depth pictures: 1 of 2" in collector.missing()
    with pytest.raises(RecordingError, match="colour pictures: 0 of 2"):
        collector.write(tmp_path / "one", {})
    assert not (tmp_path / "one").exists()
    assert not any("accelerometer" in lacking for lacking in Collector(2, 0).missing())


def test_the_collector_refuses_what_it_does_not_know():
    depth = np.ones((120, 212), "<u2")

    def refuses(words, *told):
        collector = Collector(3, 5)
        with pytest.raises(RecordingError, match=words):
            for method, message in told:
                getattr(collector, method)(message)

    refuses("32FC1", ("add_depth", picture(depth.astype("<f4"), "32FC1")))
    refuses("yuv422", ("add_colour", picture(np.ones((2, 2, 2), np.uint8), "yuv422")))
    small = picture(np.ones((2, 3), "<u2"), "16UC1")
    lens = lens_message(DEPTH_LENS)
    refuses("3x2, and its camera_info", ("add_depth", small), ("add_depth_info", lens))
    refuses("3x2, and its camera_info", ("add_depth_info", lens), ("add_depth", small))
    refuses("changed", ("add_depth_info", lens), ("add_depth_info", lens_message(COLOUR_LENS)))
    short = picture(depth, "16UC1")
    short.data = short.data[:-1]
    refuses("bytes", ("add_depth", short))
    big = picture(depth, "16UC1")
    big.is_bigendian = 1
    refuses("big-endian", ("add_depth", big))
    other = picture(depth, "16UC1", frame="another")
    refuses("became", ("add_depth", picture(depth, "16UC1")), ("add_depth", other))


@pytest.fixture
def recording(tmp_path):
    collector = Collector(3, 5)
    fill(collector)
    collector.write(tmp_path / "recording", {"depth": "/a/depth"})
    return tmp_path / "recording"


def test_a_damaged_recording_is_refused(recording):
    sheet = json.loads((recording / "recording.json").read_text())

    def refuses(words, **changes):
        text = json.dumps({**sheet, **changes})
        (recording / "recording.json").write_text(text)
        with pytest.raises(RecordingError, match=words):
            camera_recording.read(recording)

    refuses("version", version=2)
    refuses("lacks", depth=None)
    refuses("when", depth={**sheet["depth"], "stamps_ns": []})
    refuses("millimetres", depth={**sheet["depth"], "metres_per_unit": 1})
    refuses("32FC1", depth={**sheet["depth"], "encoding": "32FC1"})
    refuses("yuv", colour={**sheet["colour"], "encoding": "yuv"})
    refuses("its lens", depth={**sheet["depth"], "lens": COLOUR_LENS})
    np.save(recording / "depth.npy", np.zeros((1, 2)))
    refuses("dimensions")
    (recording / "depth.npy").write_bytes(b"no picture")
    refuses("cannot be read")
    (recording / "recording.json").unlink()
    with pytest.raises(RecordingError, match="cannot be read"):
        camera_recording.read(recording)


def convert(recording, output, *options):
    command = [sys.executable, str(TOOL / "splat_from_recording.py"), str(recording), str(output)]
    return subprocess.run([*command, *options], capture_output=True, text=True, timeout=120)


def read_ply(path):
    """Read it by its own header, and not by the list of the tool."""
    header, body = path.read_bytes().split(b"end_header\n", 1)
    lines = header.decode("ascii").splitlines()
    assert lines[:2] == ["ply", "format binary_little_endian 1.0"]
    (count,) = [int(line.split()[2]) for line in lines if line.startswith("element vertex ")]
    names = [line.split()[2] for line in lines if line.startswith("property float ")]
    assert len(body) == count * len(names) * 4
    values = np.frombuffer(body, "<f4").reshape(count, len(names))
    return {name: values[:, i] for i, name in enumerate(names)}


def test_the_file_is_a_splat_with_a_sheet_beside_it(recording, tmp_path):
    done = convert(recording, tmp_path / "room.ply", "--count", "3000")
    assert done.returncode == 0, done.stderr
    splat = read_ply(tmp_path / "room.ply")
    wanted = "x y z nx ny nz f_dc_0 f_dc_1 f_dc_2 opacity scale_0 scale_1 scale_2 rot_0 rot_1 rot_2"
    assert list(splat) == [*wanted.split(), "rot_3"]
    assert len(splat["x"]) == 3000
    assert off_the_scene(np.stack([splat[i] for i in "xyz"], 1).astype(float)).max() < 0.001
    assert splat["opacity"] == pytest.approx(np.log(19), abs=1e-4)
    # A Gaussian looks ahead, so its turn is less than half a one, and w is large.
    assert splat["rot_0"].min() > 0.7
    sheet = json.loads((tmp_path / "room.json").read_text())
    assert (sheet["file"], sheet["recording"]) == ("room.ply", "recording")
    assert sheet["recorded_utc"] == "1970-01-01T00:00:07Z"
    assert sheet["topics"] == {"depth": "/a/depth"}
    assert sheet["gaussians"] == 3000 and "not trained" in sheet["not_done"][0]


def test_a_failure_ends_with_1_and_writes_no_splat(recording, tmp_path):
    (recording / "depth.npy").unlink()
    done = convert(recording, tmp_path / "room.ply")
    assert done.returncode == 1 and "depth.npy cannot be read" in done.stderr
    assert not (tmp_path / "room.ply").exists()


def contents(folder):
    return {path.name: path.read_bytes() for path in folder.iterdir() if path.is_file()}


@pytest.mark.parametrize("options", [[], ["--overwrite"]])
def test_the_recording_is_never_written_into(recording, tmp_path, options):
    before = contents(recording)
    (tmp_path / "link").symlink_to(recording)
    # The sheet of the first would be recording.json.
    for output in (recording / "recording.ply", recording / "a.ply", tmp_path / "link" / "a.ply"):
        done = convert(recording, output, *options)
        assert done.returncode == 1 and "inside the recording" in done.stderr
    assert contents(recording) == before
    # Beside it, under a name that only begins like it, is fine.
    assert convert(recording, tmp_path / "recording.ply", *options).returncode == 0


@pytest.mark.parametrize("there", ["room.ply", "room.json"])
def test_a_file_that_is_there_is_replaced_only_when_asked(recording, tmp_path, there):
    (tmp_path / there).write_text("somebody's")
    before = contents(tmp_path)
    done = convert(recording, tmp_path / "room.ply")
    assert done.returncode == 1 and f"{there} is there already" in done.stderr
    assert contents(tmp_path) == before
    assert convert(recording, tmp_path / "room.ply", "--overwrite").returncode == 0
    assert len(read_ply(tmp_path / "room.ply")["x"]) > 1000
    assert json.loads((tmp_path / "room.json").read_text())["file"] == "room.ply"


@pytest.mark.skipif("GODOT" not in os.environ, reason="GODOT does not name the engine")
def test_the_viewer_reads_it_and_the_floor_is_below(recording, tmp_path):
    assert convert(recording, tmp_path / "room.ply").returncode == 0
    splat = read_ply(tmp_path / "room.ply")
    # The engine writes into the project it opens.
    project = tmp_path / "hexapod_viewer"
    shutil.copytree(SOURCES / "hexapod_viewer", project, ignore=shutil.ignore_patterns(".godot"))
    environment = {**os.environ, "HOME": str(tmp_path)}
    engine = [os.environ["GODOT"], "--headless", "--path", str(project)]
    subprocess.run([*engine, "--import"], env=environment, capture_output=True, timeout=300)
    script = ["--script", "res://test/look_at_splat.gd", "--", f"--splat={tmp_path / 'room.ply'}"]
    done = subprocess.run(
        [*engine, *script], env=environment, capture_output=True, text=True, timeout=300
    )
    lines = [line for line in done.stdout.splitlines() if line.startswith("SPLAT ")]
    assert done.returncode == 0 and len(lines) == 1, done.stdout + done.stderr
    seen = json.loads(lines[0].removeprefix("SPLAT "))
    assert seen["count"] == len(splat["x"])
    # y is up in the viewer. What is to the right of the camera stays there when one looks along +z.
    wanted = [[-splat["x"].max(), -splat["y"].max(), splat["z"].min()]]
    wanted += [[-splat["x"].min(), -splat["y"].min(), splat["z"].max()]]
    assert seen["low"] == pytest.approx(wanted[0], abs=1e-3)
    assert seen["high"] == pytest.approx(wanted[1], abs=1e-3)
    assert seen["low"][1] == pytest.approx(-FLOOR_Y, abs=2e-3)
    assert seen["opacity"] == pytest.approx([0.95, 0.95], abs=1e-4)


def voxelise():
    """Where hexapod_voxelise is, if it was built."""
    for prefix in os.environ.get("AMENT_PREFIX_PATH", "").split(os.pathsep):
        program = Path(prefix) / "lib" / "hexapod_voxel" / "hexapod_voxelise"
        if prefix and program.is_file():
            return program
    return None


@pytest.mark.skipif(voxelise() is None, reason="hexapod_voxelise was not built here")
def test_hexapod_voxelise_takes_it_with_y_down(recording, tmp_path):
    assert convert(recording, tmp_path / "room.ply").returncode == 0
    command = [str(voxelise()), str(tmp_path / "room.ply"), str(tmp_path / "room.glb")]
    command += ["--up", "-y", "--voxel", "0.05", "--box", "-2,-1,0,2,1,2.5", "--seed"]
    # Beside the box there is room above the floor. In the floor there is none, as it is solid.
    done = subprocess.run([*command, "0.8,0,1"], capture_output=True, text=True, timeout=120)
    assert done.returncode == 0, done.stdout + done.stderr
    assert (tmp_path / "room.glb").read_bytes()[:4] == b"glTF"
    done = subprocess.run([*command, "0.8,0.5,1"], capture_output=True, text=True, timeout=120)
    assert done.returncode == 1 and "seed" in done.stderr, done.stdout + done.stderr


def test_the_capture_reads_the_topics_of_a_camera_and_offers_nothing(tmp_path, monkeypatch):
    """The real node against a made-up camera, on a graph nobody else is on."""
    rclpy = pytest.importorskip("rclpy")
    pytest.importorskip("realsense2_camera_msgs")
    monkeypatch.setenv("ROS_AUTOMATIC_DISCOVERY_RANGE", "OFF")
    monkeypatch.setenv("ROS_DOMAIN_ID", "94")
    monkeypatch.delenv("ROS_STATIC_PEERS", raising=False)
    import capture_recording
    from rclpy.qos import DurabilityPolicy, QoSProfile, ReliabilityPolicy
    from realsense2_camera_msgs.msg import Extrinsics
    from sensor_msgs.msg import CameraInfo, Image, Imu

    sheet, depth, colour = recorded(1)
    gravity = sheet["accelerometer"]
    rclpy.init()
    camera = rclpy.create_node("made_up_camera")
    reliable = QoSProfile(depth=1, reliability=ReliabilityPolicy.RELIABLE)
    reliable.durability = DurabilityPolicy.TRANSIENT_LOCAL
    topics = capture_recording.topics_of("/made_up", True)

    def send(name, kind, message):
        publisher = camera.create_publisher(kind, topics[name], reliable)
        return lambda: publisher.publish(message)

    def image(pixels, encoding):
        source = picture(pixels, encoding)
        fields = ("height", "width", "step", "encoding", "data")
        return Image(**{field: getattr(source, field) for field in fields})

    def lens(numbers):
        return CameraInfo(**{**numbers, "k": [float(value) for value in numbers["k"]]})

    def extrinsics(numbers):
        return Extrinsics(
            rotation=numbers["rotation_by_columns"], translation=numbers["translation_m"]
        )

    felt = Imu()
    x, y, z = (float(value) for value in gravity["samples"][0])
    felt.linear_acceleration.x, felt.linear_acceleration.y, felt.linear_acceleration.z = x, y, z
    senders = [
        send("depth", Image, image(depth[0], "16UC1")),
        send("depth_info", CameraInfo, lens(DEPTH_LENS)),
        send("colour_info", CameraInfo, lens(COLOUR_LENS)),
        send("depth_to_colour", Extrinsics, extrinsics(sheet["depth_to_colour"])),
        send("acceleration", Imu, felt),
        send("depth_to_accelerometer", Extrinsics, extrinsics(gravity["depth_to_accelerometer"])),
    ]
    send_colour = send("colour", Image, image(colour[0], "rgb8"))
    is_over = threading.Event()
    offered = {}

    def stream():
        while not is_over.wait(0.02):
            for sender in senders:
                sender()
            if ("hexapod_splat_capture", "/") in camera.get_node_names_and_namespaces():
                name = ("hexapod_splat_capture", "/")
                offered["topics"] = camera.get_publisher_names_and_types_by_node(*name)
                offered["services"] = camera.get_service_names_and_types_by_node(*name)

    thread = threading.Thread(target=stream)
    thread.start()
    try:
        with pytest.raises(RecordingError, match="after 2 s .* colour pictures: 0 of 3$"):
            capture_recording.listen(Collector(3, 5), topics, 2)
        # Every node of rclpy has this one; it says nothing unless a parameter changes.
        assert [name for name, _ in offered["topics"]] == ["/parameter_events"]
        assert offered["services"] == []
        senders.append(send_colour)
        collector = Collector(3, 5)
        capture_recording.listen(collector, topics, 10)
    finally:
        is_over.set()
        thread.join()
        camera.destroy_node()
        rclpy.shutdown()
    collector.write(tmp_path / "heard", topics)
    splat, _ = tool.make_splat(*camera_recording.read(tmp_path / "heard"))
    assert off_the_scene(splat[:, :3].astype(float)).max() < 0.001

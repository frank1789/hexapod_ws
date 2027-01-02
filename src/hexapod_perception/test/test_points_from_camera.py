"""The point cloud made from the depth camera, from the made-up scene of test_splat_from_camera.

It is read here by the table in doc/points-from-camera.md and not by anything of the tool. The
fixture of the gateway and of the viewer is held against the tool too, so that all three mean the
same file. Python and numpy are enough.
"""

import gzip
import json
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import numpy as np
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parent))

import test_splat_from_camera as made_up  # noqa: E402

sys.path.insert(0, str(made_up.TOOL))

from camera_recording import Collector, RecordingError  # noqa: E402
import points_from_recording as tool  # noqa: E402

FIXTURES = made_up.SOURCES / "hexapod_gateway" / "test" / "fixtures"
# What the fixture holds: two corners of its box, one point a fifth of the way, and two more.
FIXTURE_PLACES = [[-1, -0.5, 0.5], [1, 1.5, 3], [-0.6, -0.1, 1], [1, -0.5, 0.5], [-1, 1.5, 0.5]]
FIXTURE_COLOURS = [[255, 0, 0], [0, 255, 0], [0, 0, 255], [255, 255, 255], [10, 20, 30]]
FIXTURE_GAP = 0.25


def decode(body):
    """Read it by the table of the page."""
    magic, size_of_header, count, is_made_up = struct.unpack_from("<4s3I", body, 0)
    numbers = struct.unpack_from("<7f", body, 16)
    assert (magic, size_of_header, is_made_up) == (b"PTS1", 64, 0)
    assert body[44:64] == bytes(20)
    assert len(body) == 64 + 9 * count
    steps = np.frombuffer(body, "<u2", count * 3, 64).reshape(count, 3)
    colours = np.frombuffer(body, "u1", count * 3, 64 + 6 * count).reshape(count, 3)
    low, size, gap = np.array(numbers[:3]), np.array(numbers[3:6]), numbers[6]
    return low + size * steps / 65535, colours.astype(int), gap


@pytest.fixture
def recording(tmp_path):
    collector = Collector(3, 5)
    made_up.fill(collector)
    collector.write(tmp_path / "recording", {"depth": "/a/depth"})
    return tmp_path / "recording"


def convert(recording, output, *options):
    command = [sys.executable, str(made_up.TOOL / "points_from_recording.py")]
    command += [str(recording), str(output), *options]
    return subprocess.run(command, capture_output=True, text=True, timeout=120)


def test_the_points_lie_on_the_surfaces_with_y_up_and_their_colours():
    body, report = tool.make_points(*made_up.recorded())
    places, colours, gap = decode(body)
    seen = places * [-1, -1, 1]
    assert made_up.off_the_scene(seen).max() < 0.001
    on_floor = np.abs(places[:, 1] + made_up.FLOOR_Y) < 0.001
    assert on_floor.sum() > 5000
    # The left of the camera, which is green, is +x; ahead is +z; the floor is the lowest.
    beside = on_floor & (np.abs(places[:, 0]) > 0.5) & (places[:, 2] < 2.5)
    for side, colour in ((places[:, 0] > 0, made_up.GREEN), (places[:, 0] < 0, made_up.BLUE)):
        assert (beside & side).sum() > 500
        assert (colours[beside & side] == colour).all()
    assert places[:, 2].min() > 0 and places[:, 1].min() == pytest.approx(-0.5, abs=1e-3)
    assert gap == pytest.approx(1 / made_up.DEPTH_LENS["k"][0])
    assert report["points"] == len(places)


def test_every_point_is_a_pixel_and_none_is_made_up():
    scene = made_up.recorded()
    splat, told = made_up.tool.make_splat(*scene)
    body, report = tool.make_points(*scene)
    places, colours, _ = decode(body)
    assert len(places) == len(splat)
    assert np.abs(places * [-1, -1, 1] - splat[:, :3]).max() < 1e-4
    assert (colours == made_up.colours_of(splat)).all()
    assert report["points"] + sum(report["dropped"].values()) == report["pixels"]
    assert report["dropped"] == told["dropped"]


def test_fewer_points_are_wider():
    scene = made_up.recorded()
    whole, _ = tool.make_points(*scene)
    few, report = tool.make_points(*scene, count=1000)
    assert report["points"] == 1000
    wanted = decode(whole)[2] * (len(decode(whole)[0]) / 1000) ** 0.5
    assert decode(few)[2] == pytest.approx(wanted)


def test_a_flat_cloud_and_a_single_point_are_numbers_too():
    flat = np.array([[1.0, 2, 3], [2, 2, 3]])
    places, _, _ = decode(tool.encode(flat, np.zeros((2, 3)), 0.1))
    assert places == pytest.approx(flat)
    places, _, _ = decode(tool.encode(flat[:1], np.zeros((1, 3)), 0.1))
    assert places == pytest.approx(flat[:1])


def test_more_points_than_anybody_reads_are_refused(monkeypatch):
    monkeypatch.setattr(tool, "MOST_POINTS", 2)
    tool.encode(np.zeros((2, 3)), np.zeros((2, 3)), 0.1)
    for count in (0, 3):
        with pytest.raises(RecordingError, match="1 to 2"):
            tool.encode(np.zeros((count, 3)), np.zeros((count, 3)), 0.1)


def test_the_fixture_of_the_gateway_and_the_viewer_is_what_the_tool_writes():
    body = tool.encode(np.array(FIXTURE_PLACES), np.array(FIXTURE_COLOURS), FIXTURE_GAP)
    assert (FIXTURES / "points.pts").read_bytes() == body
    assert gzip.decompress((FIXTURES / "points.pts.gz").read_bytes()) == body
    sheet = json.loads((FIXTURES / "points.json").read_text())
    assert (sheet["crc32"], sheet["points"]) == (f"{zlib.crc32(body):08x}", 5)


def test_the_files_belong_together_and_the_sheet_says_what_they_are_not(recording, tmp_path):
    done = convert(recording, tmp_path / "room.pts", "--count", "3000")
    assert done.returncode == 0, done.stderr
    body = (tmp_path / "room.pts").read_bytes()
    assert len(decode(body)[0]) == 3000
    assert gzip.decompress((tmp_path / "room.pts.gz").read_bytes()) == body
    sheet = json.loads((tmp_path / "room.json").read_text())
    assert (sheet["file"], sheet["recording"]) == ("room.pts", "recording")
    assert sheet["recorded_utc"] == "1970-01-01T00:00:07Z"
    assert (sheet["points"], sheet["crc32"]) == (3000, f"{zlib.crc32(body):08x}")
    assert sheet["frame"] == "depth_frame, levelled by the accelerometer"
    assert "one viewpoint" in sheet["not_done"][0] and "not aligned" in sheet["not_done"][1]
    wanted = {"recording", "room.pts", "room.pts.gz", "room.json"}
    assert {path.name for path in tmp_path.iterdir()} == wanted


def test_a_failure_ends_with_1_and_writes_nothing(recording, tmp_path):
    (recording / "depth.npy").unlink()
    done = convert(recording, tmp_path / "room.pts")
    assert done.returncode == 1 and "depth.npy cannot be read" in done.stderr
    assert [path.name for path in tmp_path.iterdir()] == ["recording"]
    assert convert(recording, tmp_path / "room.ply").returncode == 2


@pytest.mark.parametrize("options", [[], ["--overwrite"]])
def test_the_recording_is_never_written_into(recording, tmp_path, options):
    before = made_up.contents(recording)
    (tmp_path / "link").symlink_to(recording)
    for output in (recording / "recording.pts", recording / "a.pts", tmp_path / "link" / "a.pts"):
        done = convert(recording, output, *options)
        assert done.returncode == 1 and "inside the recording" in done.stderr
    assert made_up.contents(recording) == before


@pytest.mark.parametrize("there", ["room.pts", "room.pts.gz", "room.json"])
def test_a_file_that_is_there_is_replaced_only_when_asked(recording, tmp_path, there):
    (tmp_path / there).write_text("somebody's")
    before = made_up.contents(tmp_path)
    done = convert(recording, tmp_path / "room.pts")
    assert done.returncode == 1 and f"{there} is there already" in done.stderr
    assert made_up.contents(tmp_path) == before
    assert convert(recording, tmp_path / "room.pts", "--overwrite").returncode == 0
    body = (tmp_path / "room.pts").read_bytes()
    assert gzip.decompress((tmp_path / "room.pts.gz").read_bytes()) == body
    assert json.loads((tmp_path / "room.json").read_text())["points"] == len(decode(body)[0])

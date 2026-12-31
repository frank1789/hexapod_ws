"""What robot_log.py says of files whose content is known. No ROS.

The script is in tools/, which the image is built without: only src/ is copied. So this file
is here, and looks for the script when it runs, not when the package is configured.
"""

import json
import math
import pathlib
import subprocess
import sys

import pytest

PACKAGE = pathlib.Path(__file__).resolve().parents[1]
TOOL = PACKAGE.parents[1] / "tools" / "robot_log"
sys.path.insert(0, str(TOOL))

import robot_log  # noqa: E402

EACH_KIND = PACKAGE / "test" / "fixtures" / "each_kind.jsonl"


def stamp(seconds):
    """So many seconds after 14:00 on the day of the tests."""
    minutes, rest = divmod(seconds, 60.0)
    return f"2026-12-30T14:{int(minutes):02d}:{rest:06.3f}Z"


def gait(t, x=0.0, y=0.0, yaw=0.0, walking=True, frozen_by=""):
    data = {"gait": "tripod", "walking": walking, "frozen_by": frozen_by, "base": [x, y, yaw]}
    return {"t": stamp(t), "kind": "data", "topic": "/gait/state", "data": data}


def pose(t, jump=None, **degrees):
    data = {"deg": degrees}
    if jump:
        data["jump"] = {"joint": jump[0], "deg": jump[1], "s": 0.02}
    return {"t": stamp(t), "kind": "data", "topic": "/joint_command", "data": data}


def rates(t, armed, hz=50.0):
    topics = {
        "/gait/state": {"hz": hz, "gap_s": 0.03, "age_s": 0.01, "kb_s": 1.0},
        "/never": {"hz": 0.0, "gap_s": 0.0, "age_s": None, "kb_s": 0.0},
    }
    state = {"armed": armed}
    return {"t": stamp(t), "kind": "rates", "period_s": 10.0, "state": state, "topics": topics}


def event(t, text, level="info"):
    line = {"kind": "event", "level": level, "event": "x", "source": "motion", "text": text}
    return {"t": stamp(t), **line, "data": {}}


def write(folder, lines, name="hexapod-20261230T140000000Z.jsonl"):
    text = "".join(json.dumps(line, separators=(",", ":")) + "\n" for line in lines)
    (folder / name).write_text(text)


def run(*arguments):
    command = [sys.executable, str(TOOL / "robot_log.py"), *map(str, arguments)]
    done = subprocess.run(command, capture_output=True, text=True, timeout=60, check=False)
    return done.returncode, done.stdout, done.stderr


def straight_walk(heading, way_x, way_y):
    """Ten samples that walk so far, seen from a robot that stands turned."""
    lines = [gait(9.9, yaw=heading, walking=False)]
    for i in range(1, 11):
        part = i / 10
        x = (way_x * math.cos(heading) - way_y * math.sin(heading)) * part
        y = (way_x * math.sin(heading) + way_y * math.cos(heading)) * part
        lines.append(gait(9.9 + part, x, y, heading, walking=i < 10))
    return lines


@pytest.mark.parametrize(
    ("way", "direction"),
    [
        ((0.2, 0.0), "ahead"),
        ((-0.2, 0.0), "back"),
        ((0.0, 0.2), "left"),
        ((0.0, -0.2), "right"),
        ((0.2, 0.2), "ahead and left"),
        ((-0.2, -0.2), "back and right"),
        ((0.0, 0.0), "nowhere"),
    ],
)
@pytest.mark.parametrize("heading", [0.0, 2.0, -3.0])
def test_the_direction_is_that_of_the_robot_not_of_the_ground(way, direction, heading):
    (walk,) = robot_log.walks_of(straight_walk(heading, *way))
    assert walk.direction == direction
    assert (walk.ahead, walk.left) == pytest.approx(way, abs=1e-9)
    assert walk.path == pytest.approx(math.hypot(*way))
    assert walk.seconds == pytest.approx(1.0)
    assert walk.is_whole


def test_a_turn_on_the_spot_goes_past_half_a_circle():
    lines = [
        gait(i / 10, yaw=math.remainder(3.0 + i / 10, math.tau), walking=i < 10) for i in range(11)
    ]
    (walk,) = robot_log.walks_of(lines)
    assert walk.direction == "on the spot"
    assert walk.turned == pytest.approx(1.0)
    assert not walk.is_whole, "it walked already when the span began"


def test_two_walks_a_freeze_and_a_count_that_began_again():
    lines = straight_walk(0.0, 0.2, 0.0)
    lines += [gait(20.0, 0.2, walking=False), gait(20.1, 0.2, frozen_by="R_mid")]
    lines += [gait(22.1, 0.2), gait(22.2, 0.25), gait(22.3, 5.0), gait(22.4, 5.05)]
    walks = robot_log.walks_of(lines)
    assert [walk.is_whole for walk in walks] == [True, False, False]
    assert walks[1].frozen == pytest.approx(2.0)
    assert walks[1].legs == ["R_mid"]
    assert walks[1].path == pytest.approx(0.05), "not the 4.75 m of the new count"


def test_the_ranges_and_the_jumps():
    lines = [pose(0.0, a=90.0, b=90.0), pose(0.1, a=93.0, b=88.0), pose(0.2, ("b", 12.0), a=94.0)]
    found = robot_log.Pose(lines)
    assert found.ranges == {"a": (90.0, 94.0), "b": (88.0, 90.0)}
    assert found.between[:2] == (3.0, "a")
    assert found.between[2] == pytest.approx(0.1)
    assert found.jump == (12.0, "b", 0.02, stamp(0.2))


def test_a_span_of_the_log_says_what_happened(tmp_path):
    write(
        tmp_path,
        [
            {"t": stamp(0), "kind": "file", "format": 1, "run": "r", "lost": 0},
            rates(110, True),
            event(119, "too early"),
            event(121, "the robot stopped: battery", "warn"),
            rates(130, False, hz=20.0),
            pose(131, L_coxaA=90.0),
            gait(131, walking=False),
            gait(131.1, 0.02),
            pose(131.1, L_coxaA=95.5),
            gait(131.2, 0.04, walking=False),
            event(181, "too late"),
        ],
    )
    code, said, _ = run("--from", "14:02", "--to", "14:03", tmp_path)
    assert code == 0
    assert "too early" not in said and "too late" not in said
    assert "14:02:01.000  WARN   motion: the robot stopped: battery" in said
    assert "armed: true" in said, "as it was when the span began"
    assert "Walks: 1" in said and "ahead: +0.040 m ahead" in said
    assert "5.50 deg of L_coxaA" in said
    assert "never heard  /never" in said


def test_what_was_missed_of_a_topic_is_added_up(tmp_path):
    lines = [rates(120, True), rates(130, True), rates(140, True)]
    lines[0]["topics"]["/gait/state"]["missed"] = 3
    lines[2]["topics"]["/gait/state"]["missed"] = 4
    write(tmp_path, lines)
    said = run("--last", "1", tmp_path)[1]
    (rate,) = [line.split() for line in said.splitlines() if line.endswith("  /gait/state")]
    assert rate[3] == "7"


def test_a_time_alone_is_on_the_day_of_the_last_line(tmp_path):
    write(tmp_path, [event(125, "here"), event(200, "last")])
    assert "here" in run("--from", "14:02", "--to", "14:03", tmp_path)[1]
    assert (
        "here"
        in run("--from", "2026-12-30T14:02:00", "--to", "2026-12-30T15:03+01:00", tmp_path)[1]
    )
    said = run("--last", "1", tmp_path)[1]
    assert "last" in said and "here" not in said


def test_several_files_and_a_line_that_was_cut(tmp_path):
    write(tmp_path, [event(125, "first file")])
    write(tmp_path, [event(130, "second file")], "hexapod-20261230T140205000Z.jsonl")
    with open(tmp_path / "hexapod-20261230T140205000Z.jsonl", "a", encoding="utf-8") as file:
        file.write('{"t":"2026-12-30T14:02:11.000Z","kind":"ev')
    code, said, _ = run("--from", "14:02", "--to", "14:03", tmp_path)
    assert code == 0
    assert said.index("first file") < said.index("second file")
    assert "1 lines could not be read" in said


def test_it_says_when_nothing_was_logged(tmp_path):
    write(tmp_path, [event(0, "a"), event(100, "b")])
    assert "NOTHING WAS LOGGED from 14:00:00.000 to 14:01:40.000" in (
        run("--from", "14:00", "--to", "14:03", tmp_path)[1]
    )
    assert "No line in this span" in run("--from", "14:00:10", "--to", "14:00:20", tmp_path)[1]


@pytest.mark.parametrize(
    ("arguments", "problem"),
    [
        (["--from", "25:99"], "no time"),
        (["--from", "14:03", "--to", "14:02"], "not before"),
        ([], "--from TIME or --last"),
    ],
)
def test_what_cannot_be_asked(tmp_path, arguments, problem):
    write(tmp_path, [event(125, "here")])
    code, _, error = run(*arguments, tmp_path)
    assert code != 0 and problem in error


def test_a_folder_without_a_log_or_with_another_format(tmp_path):
    code, _, error = run("--last", "1", tmp_path)
    assert code != 0 and "no log files" in error
    write(tmp_path, [{"t": stamp(0), "kind": "file", "format": 99, "run": "r", "lost": 0}])
    code, _, error = run("--last", "1", tmp_path)
    assert code != 0 and "format 99" in error


def test_the_lines_the_logger_writes():
    """One of each kind, held by test_line.cpp too: a field renamed there fails here."""
    code, said, error = run("--last", "5", EACH_KIND)
    assert code == 0, error
    assert "3 lines were LOST" in said
    assert "hexapod_bridge: ARMED: the poses move the robot" in said
    assert "motion: the robot stopped: STOP (playstation) was pressed" in said
    assert "L_coxaA" in said
    assert "never heard  /robot_description" in said
    (rate,) = [line.split() for line in said.splitlines() if line.endswith("  /gait/state")]
    assert rate == [
        "50.0",
        "50.0",
        "0.03",
        "4",
        "/gait/state",
    ], "the last number is what was missed"
    assert "armed: null" in said

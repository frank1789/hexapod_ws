#!/usr/bin/env python3
"""Say what the robot did between two times, from the files of hexapod_logger.

    robot_log.py --from 14:02 --to 14:05
    robot_log.py --last 10                       the ten minutes before the last line
    robot_log.py --from 2026-12-30T14:02 --to 2026-12-30T14:05 /var/log/hexapod

It prints how the robot was at the start, everything that happened, how each topic arrived, and
each walk: how far and which way, what the joints did and their largest jump. The format of the
files is in doc/logging.md. It needs Python 3.10 and nothing else, no ROS and no network.

A time without a date is on the day of the last line that was written. All times are UTC, as in
the files; --local reads and prints those of this machine instead.
"""

import argparse
import datetime
import json
import math
import os
import pathlib
import sys

FORMAT = 1
MOTION = "/motion_enabled"
POSE = "/joint_command"
WALK = "/gait/state"

# The logger repeats every topic after ten seconds: with less in between, nothing was missed.
LONGEST_PAUSE_S = 15.0
# Metres between two samples: further is no walk, its counting was begun again.
LARGEST_STEP_M = 0.25
# Below these a walk went nowhere, and did not turn.
LEAST_WAY_M = 0.01
LEAST_TURN_DEG = 1.0

DIRECTIONS = [
    "ahead",
    "ahead and left",
    "left",
    "back and left",
    "back",
    "back and right",
    "right",
    "ahead and right",
]


def fail(problem):
    sys.exit(f"robot_log: {problem}")


def to_text(moment):
    """As the files have it, so that comparing texts compares times."""
    moment = moment.astimezone(datetime.timezone.utc)
    return f"{moment:%Y-%m-%dT%H:%M:%S}.{moment.microsecond // 1000:03d}Z"


def to_time(text):
    return datetime.datetime.fromisoformat(text.replace("Z", "+00:00"))


def seconds_between(earlier, later):
    return (to_time(later["t"]) - to_time(earlier["t"])).total_seconds()


def read_when(typed, last, zone):
    """A time a person typed: with a date, or on the day of `last`."""
    try:
        if "-" in typed:
            when = datetime.datetime.fromisoformat(typed.replace("Z", "+00:00"))
        else:
            time = datetime.time.fromisoformat(typed)
            when = datetime.datetime.combine(last.astimezone(zone).date(), time)
    except ValueError:
        fail(f"{typed!r} is no time: 14:02, 14:02:30 or 2026-12-30T14:02")
    return when if when.tzinfo else when.replace(tzinfo=zone)


def log_files(paths):
    files = []
    for path in map(pathlib.Path, paths):
        if path.is_dir():
            files += sorted(path.glob("hexapod-*.jsonl"))
        elif path.is_file():
            files.append(path)
        else:
            fail(f"there is no {path}")
    if not files:
        fail(f"no log files in {', '.join(map(str, paths))}")
    return files


def lines_of(path):
    """The lines of one file as (time, text). The rest of a line is only read when it is wanted."""
    with open(path, encoding="utf-8", errors="replace") as file:
        for text in file:
            if text.startswith('{"t":"') and text[29:31] == 'Z"':
                yield text[6:30], text
            elif text.strip():
                yield None, text


def last_time(files):
    """Of the last line that was written, whichever file it is in."""
    last = max((time for path in files for time, _ in lines_of(path) if time), default=None)
    if last is None:
        fail("the log is empty")
    return to_time(last)


class Log:
    """The lines of a time span, and what is known of the time before it."""

    def __init__(self, files, begin, end):
        self.begin, self.end = to_text(begin), to_text(end)
        self.lines = []
        self.unreadable = 0
        self.state_before = None
        for path in files:
            # Written to for the last time before it began. A copy may be younger, never older.
            if path.stat().st_mtime < begin.timestamp() - 60.0:
                continue
            self._read(path)
        self.lines.sort(key=lambda line: line["t"])

    def _read(self, path):
        rates_before = None
        for time, text in lines_of(path):
            if time is None:
                self.unreadable += 1
                continue
            if time > self.end:
                continue
            is_before = time < self.begin
            if is_before and '"kind":"rates"' not in text:
                continue
            try:
                line = json.loads(text)
            except ValueError:
                self.unreadable += 1
                continue
            if line.get("kind") == "file" and line.get("format") != FORMAT:
                fail(f"{path} has format {line.get('format')}, and this script reads {FORMAT}")
            if is_before:
                rates_before = line
            else:
                self.lines.append(line)
        if rates_before and (not self.state_before or rates_before["t"] > self.state_before["t"]):
            self.state_before = rates_before

    def of(self, kind, **fields):
        return [
            line
            for line in self.lines
            if line["kind"] == kind and all(line.get(k) == v for k, v in fields.items())
        ]


class Pose:
    """What was asked of the joints in some lines of joint_command."""

    def __init__(self, lines):
        self.count = len(lines)
        self.ranges = {}
        self.between = None  # (degrees, joint, seconds, when), of two lines
        self.jump = None  # the same, of two messages, as the logger saw every one
        before = {}
        for line in lines:
            for joint, degrees in line["data"].get("deg", {}).items():
                if not isinstance(degrees, (int, float)):
                    continue
                low, high = self.ranges.get(joint, (degrees, degrees))
                self.ranges[joint] = (min(low, degrees), max(high, degrees))
                if joint in before:
                    was, then = before[joint]
                    step = abs(degrees - was)
                    if self.between is None or step > self.between[0]:
                        self.between = (step, joint, seconds_between(then, line), line["t"])
                before[joint] = (degrees, line)
            jump = line["data"].get("jump")
            if jump and (self.jump is None or jump["deg"] > self.jump[0]):
                self.jump = (jump["deg"], jump["joint"], jump["s"], line["t"])


class Walk:
    """One walk: the lines of gait/state from the first that walks to the first that stands."""

    def __init__(self, lines, is_whole):
        self.lines = lines
        self.is_whole = is_whole
        self.begin, self.end = lines[0]["t"], lines[-1]["t"]
        self.seconds = seconds_between(lines[0], lines[-1])
        self.path = self.turned = self.frozen = 0.0
        self.legs = []
        x = y = 0.0
        heading = lines[0]["data"]["base"][2]
        for before, after in zip(lines, lines[1:]):
            old, new = before["data"]["base"], after["data"]["base"]
            dx, dy = new[0] - old[0], new[1] - old[1]
            self.path += math.hypot(dx, dy)
            x += dx
            y += dy
            self.turned += math.remainder(new[2] - old[2], math.tau)
            leg = before["data"]["frozen_by"]
            if leg:
                self.frozen += seconds_between(before, after)
                if leg not in self.legs:
                    self.legs.append(leg)
        self.gaits = list(dict.fromkeys(line["data"]["gait"] for line in lines))
        # As the robot stood when it began: x ahead, y to its left.
        self.ahead = x * math.cos(heading) + y * math.sin(heading)
        self.left = y * math.cos(heading) - x * math.sin(heading)

    @property
    def away(self):
        return math.hypot(self.ahead, self.left)

    @property
    def direction(self):
        if self.away >= LEAST_WAY_M:
            eighth = round(math.atan2(self.left, self.ahead) / (math.tau / 8)) % 8
            return DIRECTIONS[eighth]
        if abs(math.degrees(self.turned)) >= LEAST_TURN_DEG:
            return "on the spot"
        return "nowhere"


def walks_of(lines):
    """The walks among the lines of gait/state."""
    walks = []
    current = []
    begins_whole = False
    before = None

    def end(is_whole):
        nonlocal current
        if len(current) > 1:
            walks.append(Walk(current, is_whole and begins_whole))
        current = []

    for line in lines:
        data = line["data"]
        if current:
            old, new = current[-1]["data"]["base"], data["base"]
            if (
                seconds_between(current[-1], line) > LONGEST_PAUSE_S
                or math.dist(old[:2], new[:2]) > LARGEST_STEP_M
            ):
                end(False)
                before = None
        if current:
            current.append(line)
            if not data["walking"]:
                end(True)
        elif data["walking"]:
            begins_whole = before is not None
            # From where it stood, unless that is long ago.
            is_near = before is not None and seconds_between(before, line) <= 1.0
            current = [before, line] if is_near else [line]
        before = line
    end(False)
    return walks


class Report:
    """Prints it, with the times of one zone."""

    def __init__(self, log, zone, says_info):
        self.log = log
        self.zone = zone
        self.says_info = says_info

    def clock(self, text):
        return f"{to_time(text).astimezone(self.zone):%H:%M:%S.%f}"[:-3]

    def head(self):
        begin = to_time(self.log.begin).astimezone(self.zone)
        end = to_time(self.log.end).astimezone(self.zone)
        print(f"From {begin:%Y-%m-%d %H:%M:%S} to {end:%Y-%m-%d %H:%M:%S} {begin:%Z}")
        if self.log.unreadable:
            print(f"{self.log.unreadable} lines could not be read; the last of a file may be cut")
        for line in self.log.of("file"):
            lost = f", {line['lost']} lines were LOST before it" if line["lost"] else ""
            print(f"A file begins at {self.clock(line['t'])}{lost}")
        previous = None
        for line in self.log.lines:
            if previous and seconds_between(previous, line) > LONGEST_PAUSE_S * 2:
                print(
                    f"NOTHING WAS LOGGED from {self.clock(previous['t'])} "
                    f"to {self.clock(line['t'])}"
                )
            previous = line

    def state(self):
        before = self.log.state_before or next(iter(self.log.of("rates")), None)
        print("\nThe robot at the start")
        if before is None:
            print("  not known: no line says it")
            return
        print(f"  as of {self.clock(before['t'])}, null is not known")
        for name, value in before["state"].items():
            print(f"  {name}: {json.dumps(value)}")

    def happenings(self):
        print("\nWhat happened")
        count = 0
        for line in self.log.lines:
            is_said = line["kind"] == "log"
            if line["kind"] == "event" or (
                is_said and (self.says_info or line["level"] not in ("info", "debug"))
            ):
                count += 1
                mark = "" if line["level"] in ("info", "debug") else line["level"].upper()
                text = line["text"].replace("\n", "\n" + " " * 34)
                print(f"  {self.clock(line['t'])}  {mark:5}  {line['source']}: {text}")
        if count == 0:
            print("  nothing")

    def topics(self):
        rates = self.log.of("rates")
        print(f"\nTopics, from {len(rates)} lines of rates")
        found = {}
        for line in rates:
            for topic, rate in line["topics"].items():
                found.setdefault(topic, []).append(rate)
        if found:
            print(f"  {'mean Hz':>8} {'least':>7} {'pause s':>8} {'missed':>7}")
        for topic, series in sorted(found.items()):
            hertz = [rate["hz"] for rate in series]
            if all(rate["age_s"] is None for rate in series):
                print(f"  {'never heard':>33}  {topic}")
                continue
            pause = max(rate["gap_s"] for rate in series)
            mean = sum(hertz) / len(hertz)
            # Only written when there were any.
            missed = sum(rate.get("missed", 0) for rate in series)
            print(f"  {mean:8.1f} {min(hertz):7.1f} {pause:8.2f} {missed:7}  {topic}")

    def pose(self, lines, indent):
        pose = Pose(lines)
        if not pose.count:
            print(f"{indent}joints: nothing was asked of them, so this moved no servo")
            return
        for words, jump in (
            ("largest jump between two lines", pose.between),
            ("largest jump between two messages", pose.jump),
        ):
            if jump:
                degrees, joint, seconds, when = jump
                print(
                    f"{indent}{words}: {degrees:.2f} deg of {joint} "
                    f"within {seconds:.2f} s, at {self.clock(when)}"
                )
        print(f"{indent}joints, degrees asked for, 90 is the rest pose:")
        for joint, (low, high) in sorted(pose.ranges.items()):
            print(f"{indent}  {joint:9} {low:7.2f} to {high:7.2f}  ({high - low:.2f})")

    def walks(self):
        walks = walks_of(self.log.of("data", topic=WALK))
        print(f"\nWalks: {len(walks)}, their way counted from the steps, not measured")
        poses = self.log.of("data", topic=POSE)
        for number, walk in enumerate(walks, 1):
            cut = "" if walk.is_whole else ", cut off by the span or by a gap"
            print(
                f"  {number}. {self.clock(walk.begin)} to {self.clock(walk.end)}, "
                f"{walk.seconds:.1f} s, {' then '.join(walk.gaits)}{cut}"
            )
            print(
                f"     {walk.direction}: {walk.ahead:+.3f} m ahead, {walk.left:+.3f} m left, "
                f"turned {math.degrees(walk.turned):+.1f} deg to the left"
            )
            speed = walk.path / walk.seconds if walk.seconds else 0.0
            print(f"     way {walk.path:.3f} m, {speed:.3f} m/s on average")
            if walk.legs:
                print(f"     FROZEN for {walk.frozen:.1f} s by {', '.join(walk.legs)}")
            during = [line for line in poses if walk.begin <= line["t"] <= walk.end]
            self.pose(during, "     ")

    def joints(self):
        print("\nJoints in the whole span")
        self.pose(self.log.of("data", topic=POSE), "  ")


def arguments():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "path",
        nargs="*",
        default=[os.environ.get("HEXAPOD_LOG_DIR") or "robot_logs"],
        help="files or folders of the log; HEXAPOD_LOG_DIR or ./robot_logs when none is given",
    )
    parser.add_argument("--from", dest="begin", metavar="TIME", help="14:02, or with a date")
    parser.add_argument("--to", dest="end", metavar="TIME", help="the last line when left out")
    parser.add_argument("--last", type=float, metavar="MINUTES", help="instead of --from")
    parser.add_argument("--local", action="store_true", help="times of this machine, not UTC")
    parser.add_argument("--info", action="store_true", help="also what the nodes say as info")
    return parser.parse_args()


def main():
    given = arguments()
    if (given.begin is None) == (given.last is None):
        fail("say --from TIME or --last MINUTES, one of them")
    files = log_files(given.path)
    zone = datetime.datetime.now().astimezone().tzinfo if given.local else datetime.timezone.utc
    last = last_time(files)
    end = read_when(given.end, last, zone) if given.end else last
    if given.begin:
        begin = read_when(given.begin, last, zone)
    else:
        begin = end - datetime.timedelta(minutes=given.last)
    if begin >= end:
        fail(f"{to_text(begin)} is not before {to_text(end)}")
    log = Log(files, begin, end)
    report = Report(log, zone, given.info)
    report.head()
    if not log.lines:
        print("\nNo line in this span: the logger was not running, or its files are gone")
        return
    report.state()
    report.happenings()
    report.topics()
    report.walks()
    report.joints()


if __name__ == "__main__":
    main()

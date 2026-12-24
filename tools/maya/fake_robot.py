# -*- coding: utf-8 -*-
"""Stand-in for the robot bridge. Binds 127.0.0.1:5556 only, validates poses
with the bridge's rules and prints them. No servo is involved.

    python fake_robot.py                 # print every accepted pose
    python fake_robot.py --changes       # print only the joints that changed
"""

import argparse
import json
import math
import time

import zmq

HOST = "tcp://127.0.0.1"  # loopback only, by construction
MOTORS = tuple(
    "%s_%s%s" % (s, seg, leg)
    for s in ("L", "R")
    for leg in ("A", "B", "C")
    for seg in ("coxa", "femur", "tibia")
)


def validate(payload):
    """Return (joints, None) or (None, reason), as the bridge would."""
    try:
        message = json.loads(payload, parse_constant=lambda name: float("nan"))
    except ValueError:
        return None, "not JSON"
    if not isinstance(message, dict):
        return None, "not a JSON object"
    if message.get("schema") != 1:
        return None, "unknown schema %r" % (message.get("schema"),)
    if message.get("units") != "deg":
        return None, "units are %r, not 'deg'" % (message.get("units"),)
    interval = message.get("write_interval_ms", 1)
    if isinstance(interval, bool) or not isinstance(interval, int) or not 1 <= interval <= 1000:
        return None, "write_interval_ms is %r, not a whole number from 1 to 1000" % (interval,)
    joints = message.get("joints")
    if not isinstance(joints, dict) or not joints:
        return None, "joints missing or empty"
    for name, angle in joints.items():
        if not name:
            return None, "a joint has an empty name"
        if isinstance(angle, bool) or not isinstance(angle, (int, float)):
            return None, "%s is not a number" % name
        if not math.isfinite(angle):
            return None, "%s is not finite" % name
        if not 0.0 <= angle <= 180.0:
            return None, "%s is at %s, outside 0..180" % (name, angle)
    unknown = sorted(set(joints) - set(MOTORS))
    if unknown:
        return None, "unknown motor name(s): %s" % ", ".join(unknown)
    return joints, None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--changes", action="store_true", help="print only joints that changed")
    parser.add_argument("--seconds", type=float, default=0.0, help="0 runs until Ctrl+C")
    parser.add_argument("--port", type=int, default=5556)
    arguments = parser.parse_args()
    endpoint = "%s:%d" % (HOST, arguments.port)

    socket = zmq.Context.instance().socket(zmq.SUB)
    socket.setsockopt(zmq.LINGER, 0)
    socket.setsockopt(zmq.SUBSCRIBE, b"")
    socket.bind(endpoint)
    print("fake robot listening on", endpoint, flush=True)
    start, accepted, rejected, previous = time.monotonic(), 0, 0, {}
    interval = None
    try:
        while not arguments.seconds or time.monotonic() - start < arguments.seconds:
            if not socket.poll(100):
                continue
            payload = socket.recv_string()
            joints, reason = validate(payload)
            if reason:
                rejected += 1
                print("REJECTED:", reason, flush=True)
                continue
            accepted += 1
            asked = json.loads(payload).get("write_interval_ms")
            if asked != interval:
                interval = asked
                print("INTERVAL: %s" % ("the robot's own" if asked is None else asked), flush=True)
            shown = {
                n: round(a, 2)
                for n, a in sorted(joints.items())
                if not arguments.changes or abs(a - previous.get(n, 1e9)) > 0.01
            }
            if shown:
                print(
                    "POSE %d (%d joints): %s" % (accepted, len(joints), json.dumps(shown)),
                    flush=True,
                )
            previous = joints
    except KeyboardInterrupt:
        pass
    finally:
        socket.close(0)
        print("fake robot stopped: %d accepted, %d rejected" % (accepted, rejected), flush=True)


if __name__ == "__main__":
    main()

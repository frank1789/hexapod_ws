# -*- coding: utf-8 -*-
"""Stand-in for the Raspberry Pi joypad publisher. Binds 127.0.0.1:5557 only.

python fake_joypad.py --l3 0 1            # hold the left stick forward
python fake_joypad.py --script demo       # push, centre, push the other way
python fake_joypad.py --r2 1 --seconds 2  # trigger for two seconds, then exit
"""

import argparse
import json
import time

import zmq

HOST = "tcp://127.0.0.1"  # loopback only, by construction
BUTTONS = (
    "Cross",
    "Circle",
    "Triangle",
    "Square",
    "L1",
    "R1",
    "L3",  # the sticks pressed in
    "R3",
    "Select",
    "Start",
    "Playstation",
    "Up",
    "Down",
    "Left",
    "Right",
)


def message(seq, l3=(0.0, 0.0), r3=(0.0, 0.0), l2=0.0, r2=0.0, pressed=()):
    return json.dumps(
        {
            "schema": 1,
            "type": "joypad",
            "seq": seq,
            "sticks": {"L3": list(l3), "R3": list(r3)},
            "triggers": {"L2": l2, "R2": r2},
            "buttons": {name: int(name in pressed) for name in BUTTONS},
        }
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--l3", type=float, nargs=2, default=(0.0, 0.0), metavar=("X", "Y"))
    parser.add_argument("--r3", type=float, nargs=2, default=(0.0, 0.0), metavar=("X", "Y"))
    parser.add_argument("--l2", type=float, default=0.0)
    parser.add_argument("--r2", type=float, default=0.0)
    parser.add_argument("--press", nargs="*", default=(), choices=BUTTONS)
    parser.add_argument("--rate", type=float, default=50.0, help="messages per second")
    parser.add_argument("--seconds", type=float, default=0.0, help="0 runs until Ctrl+C")
    parser.add_argument(
        "--script", choices=("demo",), help="timed sequence instead of a fixed state"
    )
    parser.add_argument("--port", type=int, default=5557)
    arguments = parser.parse_args()
    endpoint = "%s:%d" % (HOST, arguments.port)

    socket = zmq.Context.instance().socket(zmq.PUB)
    socket.setsockopt(zmq.LINGER, 0)
    socket.bind(endpoint)
    print("fake joypad publishing on", endpoint, flush=True)
    start, seq = time.monotonic(), 0
    try:
        while True:
            elapsed = time.monotonic() - start
            if arguments.seconds and elapsed >= arguments.seconds:
                break
            if arguments.script == "demo":
                phase = int(elapsed // 2) % 4
                l3 = ((0.0, 1.0), (0.0, 0.0), (0.0, -1.0), (0.0, 0.0))[phase]
                payload = message(seq, l3=l3)
            else:
                payload = message(
                    seq, arguments.l3, arguments.r3, arguments.l2, arguments.r2, arguments.press
                )
            socket.send_string(payload)
            seq += 1
            time.sleep(1.0 / arguments.rate)
    except KeyboardInterrupt:
        pass
    finally:
        socket.close(0)
        print("fake joypad stopped after %d message(s)" % seq, flush=True)


if __name__ == "__main__":
    main()

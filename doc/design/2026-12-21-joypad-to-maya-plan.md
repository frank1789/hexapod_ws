# Joypad to Maya: implementation plan

**Goal:** publish the complete joypad state on ZeroMQ port 5557. Nothing here moves a
servo, and the existing topics and the pose stream keep behaving as they do.

**Spec:** [the design](2026-12-21-maya-link-pi-side.md), sections 1 and 2 (step 1 of
its order of work). Servo limiter and motion gate have their own plans.

- [x] `JoypadState.msg`, with a test of its defaults
- [x] `makeJoypadState()` in `hexapod_joypad`: one test per button index, releases,
      axes, too few buttons; published on `joypad/state`
- [x] `JoypadWire::Encode()` in `bridge_core`: the brief's example field by field, each
      button, non-finite values refused
- [x] `BridgeNode`: `PUB` socket on `joypad_endpoint`, one message per state
- [x] Launch variable, compose port, Dockerfile and documentation
- [x] Build with clang-tidy, all tests, `pre-commit run --all-files`
- [x] Loopback in a container without hardware: simulated `/joy` in, JSON out; silence
      when `/joy` stops; poses still forwarded
- [ ] With the real controller: buttons 9 and 10 are `start` and `playstation`, and
      `/joy` goes silent on disconnection

**Result, 21 December 2026.** Built with clang-tidy in the dev container: no findings
in the changed code. 103 tests pass, the hooks pass, and the loopback passed 11 checks
with the real nodes. The build also needed a fix that predates this work: without vcpkg
the bridge could not find `zmq.hpp`, because the fetched cppzmq header was never on the
include path. The last item needs the controller.

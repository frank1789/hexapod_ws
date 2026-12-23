# To do

Outstanding work, most important first within each section. Tick an item in the
change that completes it, and remove it once that change is in the
[changelog](CHANGELOG.md). The state at a glance is in [STATUS.md](STATUS.md).

## Maya link

The order of work comes from
[the design](doc/design/2026-12-21-maya-link-pi-side.md). The motion limiter and
the motion gate must be deployed together.

- [x] Publish the joypad state on port 5557
- [ ] Check with the real controller that button 9 is `start`, button 10 is
      `playstation`, and `/joy` goes silent when it disconnects
- [ ] `MotionLimiter`, and one motor per timer tick in the servo node
- [ ] `MotionGate` in the bridge, with its launch, compose and documentation
      changes
- [ ] Loopback test with Maya, servos disabled
- [ ] Try **Joypad → rig** of the Maya panel in the Maya window
- [ ] Measure the sign and the references of the 18 joints for
      `tools/maya/rig_mapping.json`
- [ ] Find out why Maya once paused sending for 453 ms: the design disarms the robot
      after 500 ms
- [ ] Bench test, with the body supported and the power within reach

## Defects and gaps

- [ ] Confirm on the controller whether the L3 and R3 button names are swapped in
      `src/hexapod_joypad/src/joypad.cc`, then fix them with a test
- [ ] Make the `ament_lint` checks of `hexapod_perception` pass, or replace them with
      the checks the git hooks already run: the two disagree on style
- [ ] Give `hexapod_perception` tests of its behaviour. It only declares the
      `ament_lint` checks, so `CLAUDE.md` is wrong to say every package has tests
- [ ] Add `hexapod_model` and `hexapod_perception` to the package lists in
      `README.md` and `CLAUDE.md`, and `JoypadState` to the messages listed in `README.md`
- [ ] Correct the misspelt `vector_magnitute` field in `JoypadThumbstick.msg`. This
      changes the interface, so update every consumer with it

## Tooling

- [ ] Add a CI pipeline that runs the hooks, the build and the tests
- [ ] Stop `cz bump` from discarding the handwritten `Unreleased` section of the
      changelog
- [ ] Align the package versions: `hexapod_bridge` is at 0.3.0, the others and
      `.cz.toml` at 0.1.0
- [ ] Enable private vulnerability reporting on GitHub, then update
      [SECURITY.md](SECURITY.md)

## Clean-up

- [ ] Remove `src/adafruit`, a duplicate of the drivers in `hexapod_servomotor` that
      is never built
- [ ] Use the same section icons across the README and the other documents

## Walking

The inverse kinematics exist in `hexapod_model`, but its node publishes nothing.

- [ ] Check on the robot that the `A`, `B` and `C` motors are the front, middle and back
      legs, as `tools/maya/README.md` records
- [ ] Map the URDF joint names and angles onto the motor names and the 0-180° range
- [ ] Gait engine that publishes onto `joint_command`

# Architecture

Four ROS 2 packages, built with `ament_cmake` and `rclcpp`.

![From the joypad to the joints](images/data-flow.svg)

## Packages

| Package | Role |
|---|---|
| `hexapod_msgs` | Ten messages and one service, generated with `rosidl` |
| `hexapod_joypad` | Remaps `sensor_msgs/msg/Joy` into those messages |
| `hexapod_servomotor` | Drives the eighteen servos through two PCA9685 boards |
| `hexapod_description` | URDF model and meshes |

The I²C and PCA9685 drivers live inside `hexapod_servomotor`, in
`hexapod_servomotor/{include,src}`. `src/adafruit`, an older copy of them that was
never built, has been removed.

This table lists the four packages of the joypad and servo chain, which this page
describes. The others — `hexapod_bridge`, `hexapod_gait`, `hexapod_model`,
`hexapod_convert`, `hexapod_perception`, `hexapod_dashboard`, `hexapod_gateway`,
`hexapod_logger` and `hexapod_voxel` — are in the
[top-level README](../README.md#packages).

## The joypad chain

`joy_node` publishes raw axes and buttons on `/joy`. `controller_node` turns
them into something with names and units:

| Topic | Message | Content |
|---|---|---|
| `joypad/button` | `JoypadButton` | Button name and pressed state |
| `joypad/thumbstick` | `JoypadThumbstick` | Cartesian axes, magnitude, angle |
| `joypad/trigger` | `JoypadTrigger` | Trigger name and travel, 0 to 1 |
| `joypad/state` | `JoypadState` | The whole joypad in one message, releases and [how it is held](gait.md#the-tilt-of-the-joypad) included |

The remap normalises triggers to 0…1 and thumbsticks to −1…1 with the usual
Cartesian sign convention, and adds the magnitude and angle of the stick vector
so consumers do not each recompute them.

All seventeen buttons have a name and are in `joypad/state`, except that L2 and R2 are
there as triggers only. This is the order of the driver of the controller:

| Index | Button | Index | Button | Index | Button |
|---|---|---|---|---|---|
| 0 | Cross | 6 | L2 | 12 | R3 pressed in |
| 1 | Circle | 7 | R2 | 13 | Up |
| 2 | Triangle | 8 | Select | 14 | Down |
| 3 | Square | 9 | Start | 15 | Left |
| 4 | L1 | 10 | Playstation | 16 | Right |
| 5 | R1 | 11 | L3 pressed in | | |

The PS3 axis and button indices live in `buttonsmap_ps3joy.h`, the human names
in `buttonsname.h`. The ROS 1 `ps3joy` driver has no ROS 2 release, so the
generic `joy` node reads the controller from `/dev/input/js<N>` once it is
paired over Bluetooth; the layout is unchanged.

**The accelerometer of the joypad is another device**, `/dev/input/event<N>`, which `joy` does not read: the kernel gives it no
`js<N>`. So `controller_node` reads it itself, and finds it by its name, `motion_sensor_name` in `config/joypad.yaml`,
never by its number. It has to sit in the same controller as the only joystick there is, which sysfs tells and is looked at once a second:
with two joypads [there is no tilt](gait.md#the-tilt-of-the-joypad). `MotionSensor` is the interface, `InputSensor` the device,
`NamedSensor` the search, and `TiltFilter` turns the samples into a roll and a pitch; none of them knows ROS. The parameters are the
same however the node is started, since both launch files include `controller_node.launch.py`.

A `Joy` message carrying fewer axes than the remap indexes is rejected with an
error rather than read out of bounds — a different controller, or one that is
not fully initialised, produces exactly that.

## The servo chain

`servomotors_node` owns two `adafruit::PCA9685` objects. `WriteOnMotor`
dispatches on the first letter of the motor name: `L` to the left board,
anything else to the right one.

```
main.cc
  └── hexapod::ServoController            rclcpp::Node
        ├── DeclareParameters()           validates the configuration
        ├── OpenDrivers()                 adafruit::PCA9685 ×2
        │     └── i2cPeripheral           /dev/i2c-1
        ├── RegisterMotors()              runs motors.lua through sol2
        ├── ReadRestAngles()              runs homing.lua; moves nothing
        ├── MotionHold                    may a motor be written now?
        ├── MotionLimiter                 which motor next, and how far
        └── WriteInterval                 how long between two motors
```

The last three know nothing of ROS or of I²C, so the tests run the rules the robot follows.
One timer writes at most one motor per tick, so a stop is noticed between two motors.

Angles become pulse widths, pulse widths become ticks of the 12-bit counter, and
the conversion uses the frequency the board actually produces — see
[the hardware notes](pca9685.md).

## Who decides that the robot may move

| Topic | Type | From, to | Meaning |
|---|---|---|---|
| `joint_command` | `sensor_msgs/JointState` | bridge → servos | the pose to approach, in radians |
| `gait/joint_angles` | `sensor_msgs/JointState` | `hexapod_model` → bridge | the walk in the angles of `joint_command`; read only with `walk_from_gait` |
| `pose_source` | `std_msgs/String` | bridge → dashboard, `hexapod_gait` | whose poses are followed: `maya`, `walk` or `none`; every 100 ms. The gait reads it for [the tilt of the joypad](gait.md#the-tilt-of-the-joypad) alone |
| `motion_enabled` | `std_msgs/Bool` | bridge → servos, `hexapod_gait` | whether the robot may move; every 100 ms |
| `hexapod_bridge/arm_ticket` | `hexapod_msgs/ArmTicket` | bridge → gateway, and on to the viewers | what a request to arm over the network has to carry; every 100 ms |
| `gait/defaults` | `hexapod_msgs/GaitSettings` | `hexapod_gait` → gateway | what the walk began with, for whoever wants to go back to it; every second |
| `servo_ready` | `std_msgs/Bool` | servos → bridge | whether that order would be obeyed; every 100 ms |
| `write_interval` | `std_msgs/UInt32` | bridge, gateway → servos | milliseconds between two motors a sender asks for; 0 for none. The last one wins |

The bridge is asked to arm and to stop by the joypad and through its services `~/arm` and
`~/stop`. For a [client of the dashboard](gateway-protocol.md#commands) `hexapod_gateway` calls `~/stop` and
`~/arm_with_ticket`, which refuses a request that was [overtaken by a
stop](zeromq-bridge.md#arming-and-stopping); it publishes neither `joint_command` nor `motion_enabled`.

`PoseSources` in the bridge decides *whose* poses count, those of Maya or of the walk
([the rules](zeromq-bridge.md#two-sources-of-poses)). `MotionGate` decides *whether* the robot moves: it knows the joypad and
whether poses arrive. `MotionLimiter` in the servo node decides *how fast*: it knows the last angles.
Each one watches the other, and a silence of 300 ms on either side stops the robot.

The stop latches. After a silence, or a restart, the servo node reports `servo_ready` false
until it has seen `motion_enabled` false once. That closes the gate in the bridge, so a
fault that clears cannot set the robot moving again.

**Without the bridge the servos never move**, because nobody publishes `motion_enabled`.
The walk passes the same gate, and so does any future source of poses.

## Failure behaviour

The node is meant to stop loudly rather than move a joint on a guess:

| Situation | Behaviour |
|---|---|
| I²C bus missing or unreadable | `std::system_error`, node exits with 1 |
| Bad parameter | `std::invalid_argument`, node exits with 1 |
| Lua script missing, broken, or silent about a motor | `std::runtime_error`, node exits with 1 |
| Transient bus error | retried three times, then thrown |
| `motion_enabled` false, or silent for 300 ms | the joints hold their last angles, powered |
| Process ends, for any reason | boards park every output and sleep |

The last row is the important one: a crash leaves the servos unpowered rather
than holding their last command.

## Related

- [The PCA9685 servo board](pca9685.md)
- [Configuring the robot](configuration.md)

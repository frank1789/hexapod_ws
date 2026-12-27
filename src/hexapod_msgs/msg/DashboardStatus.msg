# What the dashboard node heard, and how long ago.
#
# The ages are how stale the view of the dashboard is: the seconds since the
# node last received each topic. They are not the latency of the network, and
# nothing here measures one. An age of -1 is a topic that was never heard.
# The ages are counted on the machine of the dashboard node, by a clock that
# does not jump.

float32 joint_command_age_s    # joint_command, the poses asked of the servos
float32 motion_enabled_age_s   # motion_enabled, the gate of the bridge
float32 servo_ready_age_s      # servo_ready, the servo node
float32 gait_state_age_s       # gait/state, the walk
float32 joypad_state_age_s     # joypad/state, the joypad
float32 camera_age_s           # the camera_info of the camera

# Messages a second, counted over the last second or so; 0 when silent.
# joint_command_rate_hz is what the servos are being sent, not what they do:
# they report nothing.
float32 joint_command_rate_hz
float32 camera_rate_hz

# Size of the picture in pixels, 0 while the camera is silent.
uint32 camera_width
uint32 camera_height

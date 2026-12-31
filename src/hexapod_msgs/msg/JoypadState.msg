# Complete state of the joypad, published for every accepted /joy message.
#
# joypad/button only reports a button while it is held, so a consumer that also
# needs the release, or that may lose a message, reads this one instead.

# Thumbsticks, -1 to 1: x is positive to the right.
float64 left_x
float64 left_y
float64 right_x
float64 right_y

# Triggers, 0 released to 1 fully pressed.
float64 l2
float64 r2

# Buttons, true while held.
bool cross
bool circle
bool triangle
bool square
bool l1
bool r1
bool select
bool start
bool playstation
bool l3  # the left stick pressed in
bool r3  # the right stick pressed in
bool up
bool down
bool left
bool right

# How the joypad is held, from its accelerometer: the way gravity pulls, in radians, smoothed.
# The signs are those of the body in GaitState: a positive roll has the left side of the joypad
# up, a positive pitch the side away from the person down, and both are 0 when it is level.
# Gravity says nothing of a turn about itself, so there is no yaw.
bool tilt_known  # false without a sensor that moves, and the two below then say nothing
float64 tilt_roll
float64 tilt_pitch

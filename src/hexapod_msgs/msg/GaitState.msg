# The walking cycle: where the base is, and where each foot is around it.
#
# Metres and radians, x ahead, y to the left, z up, yaw positive to the left.
# The legs are in the order L_front, L_mid, L_back, R_front, R_mid, R_back,
# ahead being the direction the robot walks in with the left stick forward.

string gait       # being walked
string selected   # asked for: it begins once the feet in the air are down
float64 speed     # of the steps, 1 is the speed in gait.yaml
bool walking      # false when every foot stands at rest

# The step the next foot is lifted for. A foot in the air finishes the one it began, so the
# legs may differ for one round after a change.
float64 step_length
float64 step_height

# What the node accepts in GaitSettings, ends included. Anything else is refused.
float64 step_length_min
float64 step_length_max
float64 step_height_min
float64 step_height_max

# Counted from the steps since the node started: a robot that slips is somewhere else.
float64 base_x
float64 base_y
float64 base_yaw

# Seen from the base. z is the height above the ground. The moves of the body below leave the
# feet where they are.
float64[6] foot_x
float64[6] foot_y
float64[6] foot_z

# How far the joypad has moved the body from its rest over the base, all 0 there. The body
# turns about the point the Maya rig turns it about, first by body_roll about x, then by
# body_yaw about z, then by body_pitch about y. Turned, it is moved by body_x, body_y and
# body_z, so a turn does not change where they lead: the axes are those of the base throughout.
# A positive body_x is ahead, where the robot walks to with the left stick forward, a positive
# body_y to the left. As right-handed turns go, a positive roll lifts the left side and a
# positive pitch lowers the front.
float64 body_x
float64 body_y
float64 body_z
float64 body_roll
float64 body_pitch
float64 body_yaw

# Whether body_roll and body_pitch follow the tilt of the joypad, which Select switches on and off.
bool tilt_from_joypad

# The leg that would not reach the next moment of the walk with the body where it is, such as
# L_front; empty while the walk goes on. Until then the walk is frozen: the base and the feet
# above stay as they are, and one of them may be in the air.
string frozen_by

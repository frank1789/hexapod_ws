# The walking cycle: where the base is, and where each foot is around it.
#
# Metres and radians, x ahead, y to the left, z up, yaw positive to the left.
# The legs are in the order L_front, L_mid, L_back, R_front, R_mid, R_back,
# ahead being the direction the robot walks in with the left stick forward.

string gait       # being walked
string selected   # asked for: it begins once the feet in the air are down
float64 speed     # of the steps, 1 is the speed in gait.yaml
bool walking      # false when every foot stands at rest

# The step being walked with, not the one asked for: a new length begins once the feet in
# the air are down, a new height with the next foot that lifts.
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

# Seen from the base. z is the height above the ground.
float64[6] foot_x
float64[6] foot_y
float64[6] foot_z

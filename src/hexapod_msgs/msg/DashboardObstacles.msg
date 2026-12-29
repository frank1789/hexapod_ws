# The parts of the depth preview with something near in them.
#
# One entry in each of the five arrays is one cell, and entry i of every array
# is the same cell: the arrays always have the same length. Nothing near is five
# empty arrays, which is still published: that is what clears a viewer.
#
# The cells lie over the depth preview. That is laid over the colour picture
# unless the preview node runs with depth_alignment off, and then so are they.
# It is not a map, and nothing in the robot acts on it.

builtin_interfaces/Time stamp   # of the depth picture the cells were found in

# Size in pixels of the depth preview the cells refer to.
uint32 image_width
uint32 image_height

# Each cell in pixels, from the top left corner of the preview.
uint32[] x        # its left edge
uint32[] y        # its top edge
uint32[] width
uint32[] height

float32[] distance_m   # how near, in metres

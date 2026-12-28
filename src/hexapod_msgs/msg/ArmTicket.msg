# What a request to arm over the network has to carry.
#
# The bridge replaces it whenever the robot stops, for any reason, and every so
# often besides. A request that was on its way through a stop, or for too long,
# therefore shows an old ticket and is refused. No two clocks are compared.

uint64 ticket     # never 0
uint32 valid_ms   # the longest a ticket is worth anything, from when it was made

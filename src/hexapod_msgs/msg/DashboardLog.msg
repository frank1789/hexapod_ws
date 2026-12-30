# The last lines of the log of the robot, oldest first, for a viewer.
#
# One entry in each of the four arrays is one line, and entry i of every array is the same line:
# the arrays always have the same length. Every message carries all of the last lines, so one that
# was missed costs nothing until more lines went by than a message holds. The numbers tell.

string run      # when the logger started, UTC. With another run the numbers begin at 0 again.
uint64 first    # the number of the first line below; each line after it is one more

builtin_interfaces/Time[] stamp   # when the logger heard of it, by the clock of its machine
uint8[] level                     # as in rcl_interfaces/msg/Log: 20 info, 30 warn, 40 error, 50 fatal
string[] source                   # the node that said it, or what the logger saw: motion, walk, joypad...
string[] text

string file      # the name of the file the lines are written to, empty when there is none
string problem   # why lines are not written to a file, empty while they are

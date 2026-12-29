extends RefCounted
## Every word the window shows, so that a translation is a change of this file.

const NAME := "Hexy"
const NOT_AVAILABLE := "n/a"
const NO_DATA := "NO DATA"

const CONNECTED := "CONNECTED"
const CONNECTING := "CONNECTING"
const NO_ANSWER := "no answer"
const NO_ANSWER_OR_REFUSED := "no answer, or refused"
const CONNECTION_LOST := "connection lost"
const NOT_AN_ADDRESS := "not an address"
const OTHER_PROTOCOL := "the gateway speaks another protocol: update this viewer"
const NO_GATEWAY := "what answers there is no gateway"
const FELL_SILENT := "the gateway fell silent"
const NO_HELLO := "connected, but no hello came"
const CONNECT := "Connect"
const ADDRESS_HINT := "robot:8090"
const ADDRESS_TOOLTIP := "Address of the gateway"
const GATEWAY := "gateway %s · "
const ROS_TIME := "ros_time %s"
const UTC := "%s UTC"
const OK := "OK"
const OFF := "off"
const INFRARED_OFF_TOOLTIP := "The layer IR of the video switches it on"
const NOT_LIVE := "NOT LIVE"
const UNREADABLE := "UNREADABLE"
const CAMERA := "camera %s"
const INFRARED := "IR %s"
const IMU := "IMU %s"
const SERVO_NO_FEEDBACK := "servo: no feedback"
const SERVO_TOOLTIP := "The servos report no position: what is shown is what was commanded"

const LAYOUT := "layout"
const LAYOUT_TOOLTIP := "Where the panels are. This viewer remembers it."
const LAYOUT_NAMES := {
	"robot": "Robot 3D", "side_by_side": "Side by side", "video": "Video", "piloting": "Piloting",
}

const VIDEO := "Video"
const VIDEO_CAPTION := "%s · %s · %s · age %s"
const NOTE_OVER_COLOUR := "Obstacles come from the depth lens beside the colour one: their place on this picture is approximate."
const NOTE_DEPTH_OVER_COLOUR := "The two lenses are not aligned: neither the depth nor the obstacles lie exactly on what the colour picture shows."
const NOTE_INFRARED := "The infrared picture is shown instead of the colour one, and is not aligned with it. Depth and obstacles come from the same lens: here they lie pixel on pixel."
const NOTE_HORIZON := "The horizon, from the tilt of the camera, is approximate; its directions are unconfirmed."
const NOTE := "%s %s"
## The same in one line, where the picture is small; the whole is under the pointer.
const NOTE_SHORT := "Obstacles and horizon: only roughly in place"
const NOTE_SHORT_DEPTH := "Depth, obstacles, horizon: roughly in place"
const NOTE_SHORT_INFRARED := "IR, not colour. Horizon: roughly in place"
const DEPTH_LEGEND := "depth"
const DEPTH_NO_DATA := "black: no data"
const DEPTH_OPACITY := "opacity"
const DEPTH_OPACITY_TOOLTIP := "Of the depth over the picture"
const PICTURE_SIZE := "%d×%d"
const HERTZ := "%.0f Hz"
const SECONDS := "%.2f s"
const METRES := "%.2f m"
const DEGREES := "%+.1f°"
const DEGREES_PER_SECOND := "%+.1f °/s"
const PERCENT := "%.0f %%"

const LAYER_DEPTH := "Depth"
const LAYER_INFRARED := "IR"
const LAYER_TELEMETRY := "Telemetry"
const LAYER_GYROSCOPE := "Gyroscope"
const LAYER_PATH := "Path"
const LAYER_FOOTHOLDS := "Footholds"
const LAYER_OBSTACLES := "Obstacles"
const LAYER_NOT_AVAILABLE := "not available"
const LAYER_NOT_IN_LAYOUT := "drawn in the walk from above, which this layout leaves out"

const ROBOT := "Robot 3D"
const ROBOT_NOTE := "commanded angles, not measured"
const ROBOT_TOOLTIP := "The pose asked of the servos, which report none. The body stands still: nothing measures its height or tilt.\nDrag to turn, wheel or two fingers to zoom."
const RESET_VIEW := "reset view"
const RESET_VIEW_TOOLTIP := "Look at the robot from where the window opened"
const MODEL_UNREADABLE := "no model: the file cannot be read"
const MODEL_WITHOUT_SKELETON := "no model: the file does not have one skeleton"
const MODEL_WITHOUT_BONE := "no model: no bone where\n%s belongs"
const MODEL_WITH_LOOSE_MESH := "no model: no bone carries\n%s"
const WALK := "Walk from above"
const WALK_NOTE := "ahead is up · grid %s"
const WALK_TOOLTIP := "Counted from the steps: neither a plan nor a measurement"
const WALK_IN_THE_AIR := "blue = foot in the air"

const GYROSCOPE := "Gyroscope"
const ROLL := "camera roll"
const PITCH := "camera pitch"
const GYRO_Z := "gyro z · ahead"
const GYROSCOPE_NOTE := "Of the camera, not the body: x right, y down, z ahead. Turning around z is roll, not yaw. Signs unconfirmed."
const GYROSCOPE_NOTE_SHORT := "Of the camera, not the body. Signs unconfirmed."
const AXES: Array[String] = ["x", "y", "z"]
const LEGEND_LINE := "— %s"
const LEGEND_DASHED := "- - %s"
const LAST_SECONDS := "last %d s · ±%d °/s"

const SERVO := "Servo activation"
const SERVO_CAPTION := "commanded angle, 0–100 % of the way from rest"
const SERVO_NOTE := "The servos are PWM without feedback: the bars show the commanded angle, not the effort. Orange = above 85 %."
const OTHER_LEG := "other"

const TELEMETRY := "Telemetry"
const STATE := "state"
const ARMED := "armed"
const STOPPED := "stopped"
const NETWORK := "network"
const BATTERY := "battery"
const SERVO_CYCLE := "servo cycle"
const CAMERA_RATE := "camera"
const FRAMES_PER_SECOND := "%.1f fps"
const COMMANDS_PER_SECOND := "%.1f Hz"
const BOARD_CPU := "on-board CPU"
const BATTERY_GRAPH := "battery · last 10 min"
const NO_SOURCE := "Nothing on the robot measures this"
const SERVO_CYCLE_TOOLTIP := "Poses sent to the servos a second, not what they do"

const STOP := "STOP"
const STOP_TOOLTIP := "Hold the last angles. The space bar does the same, while this window or page has the keyboard."
const STOP_KEY := "space bar"
const ARM := "Arm"
const ARM_TOOLTIP := "Let the poses of the rig reach the servos, as START of the joypad does"
const ROBOT_IS := "robot %s"
const GAIT := "gait"
const GAIT_TOOLTIP := "The gait the robot says it was told to walk. The joypad changes it too: the last one wins."
const WALK_SPEED := "speed"
const WALK_SPEED_TOOLTIP := "Of the walking cycle, as the robot says it; 1 is the speed it was made for"
const TIMES := "×%.2f"
const STEP_LENGTH := "step"
const STEP_LENGTH_TOOLTIP := "How far the robot goes on one step, as it says it. A new length begins once the feet in the air are down, so the walk pauses for a moment. The longest one was worked out and not tried on the robot."
const STEP_HEIGHT := "lift"
const STEP_HEIGHT_TOOLTIP := "How high a foot is lifted, as the robot says it. A new height counts from the next foot that lifts."
const MILLIMETRES := "%.0f mm"
const CANNOT_STEP := "cannot set the step: %s"
const STEP_NOT_OFFERED := "this gateway is from before the step, and passes none on"
const STEP_RANGE_UNKNOWN := "the robot does not say which steps it takes"
const SERVO_SPEED := "servos"
const SERVO_SPEED_CHOOSE := "set…"
const SERVO_SPEED_OWN := "own speed"
const SERVO_SPEED_STEP := "one every %d ms"
const SERVO_SPEED_TOOLTIP := "Time between two motor writes. The robot keeps it within its limits, and does not say which it uses."
const COMMANDS_NEED_A_CONNECTION := "not connected: nothing can be sent"
const COMMANDS_UNKNOWN_TO_GATEWAY := "this gateway takes no commands"
const COMMANDS_REFUSED := "watching only: %s"
const COMMAND_NAMES := {
	"stop": "stop", "arm": "arm", "gait_settings": "walk", "servo_speed": "servo speed",
}
const ASKED := "%s: asked…"
const ACCEPTED := "%s: accepted"
const REFUSED := "%s: REFUSED, %s"
const NOT_SENT := "%s: NOT SENT"
const NOT_SENT_BECAUSE := "%s: NOT SENT, %s"
const NO_TICKET := "the robot has given no ticket to arm with"
const CANNOT_ARM := "cannot arm: %s"
const STILL_NO_ANSWER := "%s: no answer yet"
const STOP_NOT_CONFIRMED := "STOP NOT CONFIRMED: use the joypad or the power switch"
const NEVER_ANSWERED := "%s: NO ANSWER, the connection was lost"
## The reasons of doc/gateway-protocol.md. The gateway may add words of the robot.
const REFUSALS := {
	"malformed": "the gateway could not read it",
	"unknown_command": "the gateway does not know it",
	"not_implemented": "not built yet",
	"out_of_range": "out of range",
	"commands_off": "commands are switched off at the gateway",
	"address_not_allowed": "this address is neither on a private network nor on Tailscale",
	"rate_limited": "too many at once",
	"robot_unreachable": "that part of the robot is not running",
	"no_answer": "the robot did not confirm it",
	"robot_refused": "the robot said no",
	"stopped": "a stop came first",
}
const REFUSAL_WITH_DETAIL := "%s (%s)"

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

const HELP := "?"
const HELP_TOOLTIP := "What the buttons of the joypad do"
const CLOSE := "×"
const CLOSE_TOOLTIP := "Close the guide"
const JOYPAD := "The joypad of the robot"
const JOYPAD_NOTE := "Only the joypad that the robot itself reads commands it. One that is connected to this device does nothing."
const JOYPAD_OF_ROBOT := "joypad of the robot: %s"
const JOYPAD_HEARD := "heard"
const JOYPAD_BUTTONS := "what is pressed: %s"
const JOYPAD_LIVE := "live"
const JOYPAD_POSES := "poses: %s"
## The tilt, and whether Select made the body follow it.
const JOYPAD_TILT := "tilt of the joypad: %s; the body follows it: %s"
const JOYPAD_TILT_ANGLES := "roll %+.1f°, pitch %+.1f°"
const JOYPAD_NO_SENSOR := "not measured (no sensor, or its values stand still)"
const YES := "yes"
const NO := "no"
## What the bridge says on pose_source -> what that means for the joypad.
const JOYPAD_SOURCES := {
	"walk": "from the walk, which the joypad steers",
	"maya": "from Maya. The joypad moves the robot only as far as the Maya panel follows it",
	"none": "from nobody. What walks or moves the body below moves nothing now",
}
const JOYPAD_POSES_NOTE := "Walking and moving the body need somebody who sends poses: Maya, or the walk itself on a robot started with HEXAPOD_WALK_FROM_GAIT=true, which is off unless somebody set it."
## Control of joypad_controls.gd -> its name, and what the robot does with it: as MotionGate of
## hexapod_bridge, JoypadDrive and BodyMoves of hexapod_gait have it.
const JOYPAD_CONTROLS := {
	"start": ["Start", "Arms the robot: from now on the poses move it. Refused while no poses arrive, while PlayStation is held, and when the servo node fell silent or is not ready."],
	"playstation": ["PlayStation", "Stops the robot. It holds its last angles until somebody arms it again."],
	"left_stick": ["Left stick", "Up and down walk ahead and back, left and right turn. The further it leans, the faster."],
	"l3": ["L3, the left stick pressed in", "The next gait: ripple, wave, tripod, and round again."],
	"square": ["Square", "Walks sideways to the left while it is held."],
	"circle": ["Circle", "Walks sideways to the right while it is held."],
	"triangle": ["Triangle", "Ends the walk, puts the feet back to where they rest, and recentres the body."],
	"r2": ["R2", "Raises the body, faster the further it is pulled."],
	"l2": ["L2", "Lowers the body, faster the further it is pulled."],
	"l1": ["L1", "Turns the body to the left over the feet."],
	"r1": ["R1", "Turns the body to the right over the feet."],
	"right_stick": ["Right stick", "Tilts the body: up lifts the front, down the back, right the right side, left the left side."],
	"select": ["Select", "The body follows the tilt of the joypad, while the robot is armed and its poses come from the walk. Press it again before you put the joypad down: one that lies still may stay followed. A stop, Triangle, or Maya taking over ends it too. In the Maya panel it does the same to the rig."],
	"tilt": ["Tilt of the joypad", "How it is held, from its motion sensor. It counts only after Select: the body then leans the same way, up to the limits of the right stick, which tilts nothing meanwhile."],
	"arrows": ["Arrows", "Push the body over the feet while they are held: up ahead, to where the robot walks, down back, left and right to the sides. In the Maya panel they do the same to the rig."],
	"cross": ["Cross", "Nothing."],
	"r3": ["R3, the right stick pressed in", "Nothing."],
}
const JOYPAD_BODY_NOTE := "The body moves over the feet, which stay where they stand, and stays as it was put until it is moved back. When the joypad falls silent the walk ends, and the robot stays armed."

const LOG := "Log"
const LOG_TOOLTIP := "What the robot said and did: warnings, arms and stops, buttons, topics that fell silent"
const LOG_CLOSE_TOOLTIP := "Close the log"
const LOG_PAUSE := "Pause"
const LOG_PAUSE_TOOLTIP := "Hold the lines still to read them. The robot goes on writing."
const LOG_RESUME := "Go on (%d held)"
const LOG_LEVEL_TOOLTIP := "Leave out what is less serious"
const LOG_LEVELS := {"debug": "every line", "warn": "warnings and errors", "error": "errors only"}
const LOG_LEVEL_NAMES := {"debug": "debug", "info": "info", "warn": "WARN", "error": "ERROR", "fatal": "FATAL"}
const LOG_SOURCE_TOOLTIP := "Only what one part of the robot said or did"
const LOG_ANY_SOURCE := "every source"
## The time of day, UTC like the clock of the bar and the files, and who said it.
const LOG_TIME := "%s  %s  "
const LOG_LINE := "%s  %s"
const LOG_MISSING := "... %d lines went by unseen; the file has them"
const LOG_EMPTY := "The log is empty: no line has arrived."
const LOG_NONE_CHOSEN := "None of the %d lines here is of this kind."
const LOG_NO_DATA := "NO DATA: no log arrives. What stands below is old, if anything does."
const LOG_WRITTEN := "times in UTC · written to %s"
const LOG_NOT_WRITTEN := "NOT WRITTEN TO ANY FILE: %s"
const LOG_NO_FILE := "the logger names no file"

const VIDEO := "Video"
const VIDEO_CAPTION := "%s · %s · %s · age %s"
const NOTE_OVER_COLOUR := "Obstacles come from the depth lens beside the colour one: their place on this picture is approximate."
const NOTE_DEPTH_OVER_COLOUR := "The two lenses are not aligned: neither the depth nor the obstacles lie exactly on what the colour picture shows."
const NOTE_INFRARED := "The infrared picture is shown instead of the colour one, and is not aligned with it. Depth and obstacles come from the same lens: here they lie pixel on pixel."
const NOTE_ALIGNED := "Depth and obstacles are laid over this picture by the calibration of the camera."
const NOTE_INFRARED_ALIGNED := "The infrared picture is shown instead of the colour one and laid over its place by the calibration of the camera, and so are depth and obstacles. Violet: no depth there, so the place of the infrared is not known."
const NOTE_INFRARED_APART := "The infrared picture is shown instead of the colour one. Depth and obstacles are not laid over it: here their place is approximate."
const NOTE_HORIZON := "The horizon, from the tilt of the camera, is approximate; its directions are unconfirmed."
const NOTE := "%s %s"
## The same in one line, where the picture is small; the whole is under the pointer.
const NOTE_SHORT := "Obstacles and horizon: only roughly in place"
const NOTE_SHORT_DEPTH := "Depth, obstacles, horizon: roughly in place"
const NOTE_SHORT_INFRARED := "IR, not colour. Horizon: roughly in place"
const NOTE_SHORT_ALIGNED := "Horizon: only roughly in place"
const NOTE_SHORT_INFRARED_ALIGNED := "IR. Violet: no depth. Horizon: roughly"
const NOTE_SHORT_INFRARED_APART := "IR. Depth, obstacles, horizon: rough"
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
const ROBOT_TOOLTIP := "The pose asked of the servos, which report none. Where the robot stands, and how its body is moved over the feet, is counted from the steps of its walk: neither a plan nor a measurement. With poses of Maya the body is placed so that the standing feet stay, worked out from the angles.\nDrag to turn, wheel or two fingers to zoom."
## Below the robot, where it is on the ground.
const PLACE := "place: %s"
const PLACE_COUNTED := "counted from the steps, neither a plan nor a measurement"
const PLACE_WITH_MAYA := "counted from the steps of the walk, but the legs are posed by Maya: the feet can slide"
const PLACE_WORKED_OUT := "the body is placed so that %d of its 6 feet stay; worked out from the angles, not measured"
const PLACE_HELD := "the legs of the pose stand still; the walk goes on without them"
const PLACE_APART := "where the robot stopped; the walk goes on without it"
const ROBOT_LIGHT := "%s · studio %.2f · %s"
const STUDIO_THERE := "reflected"
const STUDIO_MISSING := "missing, plain light instead"
const FOLLOW := "follow"
const FOLLOW_TOOLTIP := "Let the view go along with the robot"
const RESET_VIEW := "reset view"
const RESET_VIEW_TOOLTIP := "Look at the robot again, wherever it is, as when the window opened"
## The switch and the line of the Gaussian splat, which only the programs have.
const SPLAT := "splat"
const SPLAT_TOOLTIP := "Show the Gaussian splat this program was started with"
const SPLAT_LINE := "splat: %s"
const SPLAT_NOT_ASKED := "none, no file was given: start with --rendering-method forward_plus -- --splat=<file.ply>"
const SPLAT_READING := "reading %s, %d Gaussians. A large file takes minutes"
const SPLAT_SHOWN := "%s, %d Gaussians; where it is beside the robot is not measured: nothing aligns the two"
const SPLAT_HIDDEN := "%s, %d Gaussians, switched off"
## The name of the file, and why nothing of it is shown.
const SPLAT_NONE := "none, %s: %s"
## The renderer, and the command.
const SPLAT_OTHER_RENDERER := "this window is drawn with %s. For a splat start it with\n%s\nIf that was done, this computer has no Vulkan"
const SPLAT_COMMAND := "%s --rendering-method %s -- \"--splat=%s\""
const SPLAT_OTHER_DRIVER := "this window is drawn through %s, and a splat was only ever tried through %s"
const SPLAT_NO_CARD := "a splat needs a graphics card of its own, and this window is drawn by the processor or its graphics"
const SPLAT_NO_BACKEND := "the plugin that draws splats does not start here"
## By the names of Problem in splat_state.gd.
const SPLAT_PROBLEMS := {
	"NOT_FOUND": "there is no such file. Give the whole path",
	"UNREADABLE": "the file cannot be opened",
	"NOT_A_SPLAT": "not a splat this viewer reads, which is a binary .ply with 3D Gaussians",
	"CUT_SHORT": "the file ends before its last Gaussian",
	"EMPTY": "there is no Gaussian in it",
	"TOO_MANY": "%d Gaussians, and more than %d were never tried",
	"BAD_VALUES": "some of its values are not numbers, or too large to draw",
}
## The switch and the line of the points of the room, which every viewer has.
const POINTS := "points"
const POINTS_TOOLTIP := "Show the room as the camera saw it once, from one place: coloured points, up to some megabytes, fetched from the gateway when this is pressed. They begin where the walk began, and stay there while the robot moves: drag the view to find them. Where they are beside the robot is not measured."
const POINTS_LINE := "points: %s"
const POINTS_OFF := "off"
const POINTS_HIDDEN := "%d, switched off"
const POINTS_ASKING := "asking the gateway"
const POINTS_LOADING := "fetching them"
## What they are and when they were recorded.
const POINTS_SHOWN := "%s, %s, not live. One viewpoint. They begin where the walk began: drag the view to find them. Where they are beside the robot is not measured: nothing aligns the two"
const POINTS_MEASURED := "%d"
const POINTS_MADE_UP := "%d, most of them made up between the measured ones"
const POINTS_RECORDED := "recorded %s UTC, %s"
const POINTS_NO_DATE := "recorded n/a"
const POINTS_NO_AGE := "age n/a"
const POINTS_AGE := {"min": "%d min ago", "h": "%d h ago", "d": "%d days ago"}
## Why there are none.
const POINTS_NONE := "n/a, %s"
const POINTS_NO_FILE := "this gateway has none"
const POINTS_NO_ANSWER := "the gateway did not answer, or not to the end"
const POINTS_UNKNOWN_NAME := "the gateway does not know itself by this name: use its IP address, or add the name to HEXAPOD_GATEWAY_HOSTS"
const POINTS_OTHER_ANSWER := "the gateway answered %d"
const POINTS_TOO_LONG := "the file is longer than %d points"
## By the names of Problem in points_file.gd.
const POINTS_PROBLEMS := {
	"NOT_POINTS": "what came is no file of points this viewer reads",
	"CUT_SHORT": "the file has not as many points as it says",
	"EMPTY": "there is no point in the file",
	"TOO_MANY": "%d points, and more than %d were never tried",
	"BAD_VALUES": "the size of the room in the file is no number",
}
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
const STOP_TOOLTIP := "Hold the last angles. The space bar does the same, while this window or page has the keyboard. Once the robot has been stopped for a second, this button arms it."
const STOP_KEY := "space bar"
const ARM := "START"
const ARM_TOOLTIP := "Arm the robot: let the poses reach the servos, as START of the joypad does. Then this button stops the robot; the space bar always does."
const ROBOT_IS := "robot %s"
const GAIT := "gait"
const GAIT_TOOLTIP := "The gait the robot says it was told to walk. The joypad changes it too: the last one wins."
const WALK_SPEED := "speed"
const WALK_SPEED_TOOLTIP := "Of the walking cycle, as the robot says it; 1 is the speed it was made for. It follows while you drag."
const TIMES := "×%.2f"
const STEP_LENGTH := "step"
const STEP_LENGTH_TOOLTIP := "How far the robot goes on one step, as it says it. A new length counts from the next foot that lifts, and the walk follows while you drag. The longest one was worked out and not tried on the robot."
const STEP_HEIGHT := "lift"
const STEP_HEIGHT_TOOLTIP := "How high a foot is lifted, as the robot says it. A new height counts from the next foot that lifts."
const MILLIMETRES := "%.0f mm"
const CANNOT_STEP := "cannot set the step: %s"
const STEP_NOT_OFFERED := "this gateway is from before the step, and passes none on"
const STEP_RANGE_UNKNOWN := "the robot does not say which steps it takes"
## What was asked for, after the number of the robot.
const ASKED_NUMBER := "→ %s"
const RESET_WALK := "reset step and speed"
const RESET_WALK_TOOLTIP := "Step, lift and speed as the robot had them when it started. The gait stays as it is."
const CANNOT_RESET := "cannot reset the step: %s"
const DEFAULTS_UNKNOWN := "the robot does not say what it started with"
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
const STATE_UNKNOWN := "the robot does not say whether it is armed"
const OVERTAKEN := "the robot was armed or stopped in the meantime"
const BROKEN_OFF := "the press was interrupted"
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

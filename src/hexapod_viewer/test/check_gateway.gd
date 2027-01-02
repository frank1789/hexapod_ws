extends SceneTree
## Runs the real window without a display and quits with 0 once it has
##   1. found no gateway, and tried again until there was one,
##   2. shown in every panel what came through it, the depth over the picture included, and then
##      the infrared picture in the place of the colour one,
##   3. fetched the points of the room over HTTP when their switch was pressed, and not before,
##   4. put its panels where each layout has them, the right ones hidden, with STOP on top, and the
##      guide of the joypad and the log open below STOP in all of them,
##   5. taken all of it back after the topics stopped,
##   6. stayed CONNECTED for longer than the link endures silence: the topics are quiet, the
##      gateway is not.
## Started by check.sh, which also starts the gateway and sends the recorded messages.
##
##   godot --headless --path <project> --script res://test/check_gateway.gd -- --server=127.0.0.1:8090

const GatewayLink := preload("res://gateway_link.gd")
const Labels := preload("res://labels.gd")
const Layout := preload("res://layout.gd")

const ARRIVAL_LIMIT_MS := 45000
const SILENCE_LIMIT_MS := 30000
const QUIET_MS := GatewayLink.SILENCE_LIMIT_MS + 3000
## Wide enough for the guide and the log beside each other.
const WINDOW := Vector2i(1760, 900)
const SMALLER_WINDOW := Vector2i(1440, 900)
const EXPECTED_SIZE := Vector2i(64, 48)
const LAYER_SIZE := Vector2i(32, 24)
const EXPECTED_COLOUR := Color("338ced")
const TOLERANCE := 0.03
const NOTHING := Labels.NOT_AVAILABLE

## What the panels say of the recorded messages, as far as it stands still.
const EXPECTED := {
	"bar": {"link": Labels.CONNECTED, "camera": "camera OK", "infrared": "IR off", "imu": "IMU OK"},
	"video": {
		"depth": true,
		"legend": ["0.30 m", "4.00 m", ""],
		"hud": "ARMED\nSERVOS READY\n640x480 · 30 Hz\nTRIPOD",
		"obstacles": ["0.53 m", "0.52 m"],
		"horizon": true,
	},
	"commands": {"robot": "robot armed", "button": "STOP · space bar", "can_arm": false, "why_not": ""},
	"robot": {
		"caption": "Walk from above · ripple", "model": "",
		"place": {"at": Vector3(0.25, 0.0, 0.1), "said": Labels.PLACE_COUNTED},
		"points": {"said": Labels.POINTS_OFF, "on": false, "drawn": false},
	},
	"guide": {
		"open": true, "joypad": Labels.JOYPAD_OF_ROBOT % Labels.JOYPAD_HEARD, "buttons": Labels.JOYPAD_BUTTONS % Labels.JOYPAD_LIVE,
		"tilt": Labels.JOYPAD_TILT % [Labels.JOYPAD_TILT_ANGLES % [8.6, -5.7], Labels.YES],
		"poses": Labels.JOYPAD_POSES % Labels.JOYPAD_SOURCES["walk"],
		"lit": ["start", "left_x", "left_y", "triangle", "r2", "l1", "right_x", "right_y", "tilt_roll", "tilt_pitch", "r3"],
	},
	"log": {
		"open": true, "count": 2, "pause": Labels.LOG_PAUSE, "sources": [Labels.LOG_ANY_SOURCE, "joypad", "motion"],
		"state": Labels.LOG_WRITTEN % "hexapod-20261227T212000000Z.jsonl",
		"lines": "21:21:53  motion  WARN  the robot stopped: STOP (playstation) was pressed\n21:21:52  joypad  info  playstation pressed",
	},
	"gyro": {"roll": "+10.0°", "pitch": "+5.0°", "gyro_z": "+20.1 °/s", "no_data": false},
	"servo": {
		"L_front": {"coxa": "10 %", "femur": "90 %", "tibia": "50 %"},
		"R_back": {"coxa": "0 %", "femur": "0 %", "tibia": "100 %"},
	},
	"telemetry": {
		"state": Labels.ARMED, "servo_cycle": "20.0 Hz", "camera": "30.0 fps",
		"network": NOTHING, "battery": NOTHING, "cpu": NOTHING,
	},
}
const EXPECTED_INFRARED := {
	"bar": {"camera": "camera OK", "infrared": "IR OK"},
	"video": {
		"depth": true, "state": Labels.OK,
		# The layouts were looked at before, and left the window small.
		"note": Labels.NOTE_SHORT_INFRARED_ALIGNED,
	},
}
const EXPECTED_POINTS := "5, recorded 2026-12-31 18:02 UTC, "
const EXPECTED_SILENT := {
	"bar": {
		"link": Labels.CONNECTED, "camera": "camera NO DATA", "infrared": "IR NO DATA", "imu": "IMU NO DATA",
	},
	"video": {
		"state": Labels.NO_DATA, "hud": "", "obstacles": [], "horizon": false, "depth": false,
		"legend": ["0.30 m", "4.00 m", Labels.NO_DATA],
		# These two can be asked for whether or not anything comes.
		"layers": [Labels.LAYER_DEPTH, Labels.LAYER_INFRARED],
	},
	"commands": {"can_arm": false, "why_not": Labels.CANNOT_ARM % Labels.STATE_UNKNOWN},
	"robot": {
		"caption": "Walk from above · n/a", "pose": {}, "model": Labels.NOT_LIVE,
		"place": {"at": Vector3(0.25, 0.0, 0.1), "said": Labels.NO_DATA},
	},
	"guide": {
		"open": false, "joypad": Labels.JOYPAD_OF_ROBOT % Labels.NO_DATA, "buttons": Labels.JOYPAD_BUTTONS % Labels.NO_DATA,
		"tilt": Labels.JOYPAD_TILT % [Labels.NO_DATA, Labels.NO_DATA],
		"poses": Labels.JOYPAD_POSES % Labels.NO_DATA, "lit": [],
	},
	"log": {"open": true, "count": 2, "state": Labels.LOG_NO_DATA},
	"gyro": {"roll": NOTHING, "pitch": NOTHING, "gyro_z": NOTHING, "no_data": true},
	"servo": {"L_front": {"coxa": NOTHING, "femur": NOTHING, "tibia": NOTHING}},
	"telemetry": {"state": NOTHING, "servo_cycle": NOTHING, "camera": NOTHING},
}

var _retried := false
var _arrived := false
var _saw_infrared := false
var _saw_points := false
var _has_pressed := false
var _quiet_until_ms := 0
var _deadline_ms := 0
var _main: Node


func _initialize() -> void:
	_main = load("res://main.tscn").instantiate()
	root.add_child(_main)
	_deadline_ms = Time.get_ticks_msec() + ARRIVAL_LIMIT_MS


func _process(_delta: float) -> bool:
	if _main == null:
		return false
	if not _has_pressed:
		# Before there is a gateway: it has to be asked for as soon as there is one. Not from
		# _initialize(): the window has no buttons before it is ready.
		_has_pressed = true
		# The first frame gave the window the size of the project.
		root.size = WINDOW
		_press(Labels.LAYER_DEPTH)
		_press_in_bar(Labels.HELP)
		_press_in_bar(Labels.LOG)
	var said: Dictionary = _main.shown()
	var link: String = said["bar"]["link"]
	var late := Time.get_ticks_msec() > _deadline_ms
	_retried = _retried or link.contains(Labels.NO_ANSWER)
	if not _arrived:
		var missing := _difference(said, EXPECTED)
		if missing.is_empty() and _main.pictures_shown > 0:
			_arrived = true
			_deadline_ms = Time.get_ticks_msec() + SILENCE_LIMIT_MS
			_check_picture()
			_check_walk(said["robot"])
			_check_place("guide", _main._guide)
			if _main != null:
				_check_place("log", _main._log)
			if _main != null and _main._guide.get_global_rect().intersects(_main._log.get_global_rect()):
				_finish("the guide and the log lie over each other")
			_check_layouts()
			if _main != null:
				_check_one_takes_the_place_of_the_other()
			if not _retried and _main != null:
				_finish("the gateway was there from the start, so no second attempt was seen")
			print("check_gateway: every panel shows what was sent; %s" % said["video"]["caption"])
			if _main != null:
				_press(Labels.LAYER_INFRARED)
				_main._robot._view._points_switch.button_pressed = true
		elif late:
			_finish("%d pictures shown; %s" % [_main.pictures_shown, missing])
	elif not _saw_infrared:
		var texture: ImageTexture = _main._video.picture_texture
		if _difference(said, EXPECTED_INFRARED).is_empty() and texture != null and Vector2i(texture.get_size()) == LAYER_SIZE:
			_saw_infrared = true
			print("check_gateway: the infrared picture is in the place of the colour one; %s" % said["video"]["caption"])
		elif late:
			_finish("no infrared picture; %s; %s" % [said["video"]["caption"], _difference(said, EXPECTED_INFRARED)])
	elif not _saw_points:
		var points: Dictionary = said["robot"]["points"]
		if points["drawn"] and points["said"].begins_with(EXPECTED_POINTS) and points["said"].contains(" ago, "):
			_saw_points = true
			print("check_gateway: the points of the room came over HTTP; %s" % points["said"])
		elif late or not points["on"]:
			_finish("no points of the room: %s" % points)
	elif link != Labels.CONNECTED:
		_finish("the viewer left a gateway whose topics were quiet: %s" % link)
	elif _quiet_until_ms > 0:
		if Time.get_ticks_msec() > _quiet_until_ms:
			print("check_gateway: still %s after %d s of quiet topics" % [link, QUIET_MS / 1000])
			_finish(_difference(said, EXPECTED_SILENT))
	elif _difference(said, EXPECTED_SILENT).is_empty():
		print("check_gateway: silent, and every panel says so")
		_quiet_until_ms = Time.get_ticks_msec() + QUIET_MS
	elif late:
		_finish("the topics went silent; %s" % _difference(said, EXPECTED_SILENT))
	return false


func _press(layer: String) -> void:
	_main._video._buttons[layer].button_pressed = true


func _press_in_bar(words: String) -> void:
	for button: Button in _main._top_bar.find_children("*", "Button", true, false):
		if button.text == words:
			button.pressed.emit()


## Over the panels, inside the window, and clear of the strip with STOP.
func _check_place(what: String, panel: Control) -> void:
	var place := panel.get_global_rect()
	if not place.has_area() or not Rect2(Vector2.ZERO, _main.size).encloses(place):
		_finish("the %s is at %s" % [what, place])
	elif place.intersects(_main._commands.get_global_rect()):
		_finish("the %s lies over the commands" % what)


## Where the guide and the log do not fit beside each other. It leaves the log open and the guide closed.
func _check_one_takes_the_place_of_the_other() -> void:
	for step: Array in [
		["a smaller window", func() -> void: root.size = SMALLER_WINDOW, false, true],
		["a larger one again", func() -> void: root.size = WINDOW, true, true],
		["and a smaller one", func() -> void: root.size = SMALLER_WINDOW, false, true],
		["the log closed", _press_in_bar.bind(Labels.LOG), true, false],
		["the log opened", _press_in_bar.bind(Labels.LOG), false, true],
		["the guide asked for", _press_in_bar.bind(Labels.HELP), true, false],
		["the guide closed with its own button", _main._guide.hide, false, true],
		["a larger window after that", func() -> void: root.size = WINDOW, false, true],
	]:
		step[1].call()
		var is_open := [_main._guide.visible, _main._log.visible]
		if is_open != [step[2], step[3]]:
			_finish("%s: the guide and the log are open: %s" % [step[0], is_open])
			return
	print("check_gateway: the guide and the log take each other's place where only one fits")


## The first thing a panel says that is not as expected; empty when all is.
func _difference(said: Dictionary, expected: Dictionary) -> String:
	for panel: String in expected:
		for what: String in expected[panel]:
			var got: Variant = said[panel].get(what)
			if got != expected[panel][what]:
				return "%s.%s says %s, expected %s" % [panel, what, got, expected[panel][what]]
	return ""


func _check_picture() -> void:
	var image: Image = _main._video.picture_texture.get_image()
	if image == null or image.get_size() != EXPECTED_SIZE:
		_finish("the picture is not the one that was sent")
		return
	if Vector2i(_main._video.depth_texture.get_size()) != LAYER_SIZE:
		_finish("the depth is not the one that was sent")
		return
	var colour := image.get_pixel(32, 24)
	if absf(colour.r - EXPECTED_COLOUR.r) + absf(colour.g - EXPECTED_COLOUR.g) + absf(colour.b - EXPECTED_COLOUR.b) > TOLERANCE:
		_finish("the picture has the colour %s" % colour.to_html(false))


func _check_walk(robot: Dictionary) -> void:
	if robot["track"].size() != 3 or robot["pose"].get("lifted", []).count(true) != 1:
		_finish("the walk is not the one that was sent: %s" % robot)
	if robot["degrees"].get("L_front_femur_jnt") != 171.0:
		_finish("the pose is not the one that was sent: %s" % robot["degrees"])


func _check_layouts() -> void:
	var list: OptionButton = _main._top_bar.layouts()
	# The default comes last, so that the rest of the check sees what a user sees first.
	for preset: String in Layout.PRESETS.keys().slice(1) + [Layout.DEFAULT]:
		var index := Layout.PRESETS.keys().find(preset)
		list.select(index)
		list.item_selected.emit(index)
		var places := Layout.places(preset, _main.size.x < _main.NARROW_WIDTH)
		var containers := {"main": "%MainRow", "right": "%RightColumn", "bottom": "%BottomRow"}
		for place: String in containers:
			var there := _main.get_node(containers[place]).get_children().filter(func(panel: Control) -> bool: return panel.visible)
			var expected: Array = places[place].map(func(panel: String) -> Control: return _main._panels[panel])
			if there != expected:
				_finish("the layout %s has %s in %s" % [preset, there, place])
		if not _main._commands.is_visible_in_tree():
			_finish("the layout %s hides the commands" % preset)
		if not _main._guide.is_visible_in_tree():
			_finish("the layout %s hides the guide" % preset)
		if _main.Settings.read("window", "layout", "") != preset:
			_finish("the layout %s is not remembered" % preset)
	print("check_gateway: every layout has its panels in place, and the guide of the joypad over them")


func _finish(problem: String) -> void:
	_main = null
	if problem.is_empty():
		print("check_gateway: PASSED")
	else:
		printerr("check_gateway: FAILED: %s" % problem)
	quit(0 if problem.is_empty() else 1)

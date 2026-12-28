extends Control
## The window. It hands what arrives to the panels, tells them ten times a second what time
## it is, and lays them out for its size.

const Capture := preload("res://capture.gd")
const GatewayAddress := preload("res://gateway_address.gd")
const GatewayLink := preload("res://gateway_link.gd")
const NewestFrame := preload("res://newest_frame.gd")
const PictureDecoder := preload("res://picture_decoder.gd")
const PictureState := preload("res://picture_state.gd")
const Labels := preload("res://labels.gd")

const SETTINGS := "user://viewer.cfg"
const SMALLEST_WINDOW := Vector2i(1100, 700)
## Below this the right column goes under the video.
const NARROW_WIDTH := 1100.0
## Below this the panels save height.
const LOW_HEIGHT := 900.0
const RIGHT_COLUMN_WIDTH := 380.0
const MARGIN := 16.0
const REFRESH_MS := 100
const RATE_EVERY_MS := 1000
const NEVER := -1

var pictures_arrived := 0
var pictures_shown := 0

var _link := GatewayLink.new()
var _frames := NewestFrame.new()
var _picture_stamp_ns := 0
var _picture_at_ms := NEVER
var _is_unreadable := false
var _picture_rate := 0.0
var _rate_from_ms := 0
var _shown_before := 0
var _refresh_at_ms := 0
# One time for all that happens in a frame, so that nothing seems to come from the future.
var _now_ms := 0

@onready var _top_bar: Control = %TopBar
@onready var _commands: Control = %Commands
@onready var _video: Control = %Video
@onready var _robot: Control = %Robot
@onready var _gyro: Control = %Gyro
@onready var _servo: Control = %Servo
@onready var _telemetry: Control = %Telemetry


func _ready() -> void:
	_link.message_arrived.connect(_on_message)
	_link.picture_arrived.connect(_on_picture)
	_link.answer_arrived.connect(_commands.take_answer)
	_commands.asked.connect(_on_asked)
	_top_bar.address_typed.connect(_on_address_typed)
	_video.layer_toggled.connect(_robot.toggle)
	_let_touches_through(self)
	# A phone packs two or three of its pixels into one of a page, a sharp screen likewise.
	get_window().content_scale_factor = maxf(1.0, DisplayServer.screen_get_scale())
	resized.connect(_arrange)
	_arrange()
	var arguments := _arguments()
	if OS.has_feature("web"):
		# A page may only read the gateway it came from, so there is nothing to choose.
		var location := JavaScriptBridge.get_interface("location")
		_top_bar.name_page(location.host)
		_link.open(GatewayAddress.url_of_page(location.protocol, location.host))
	else:
		get_window().min_size = SMALLEST_WINDOW
		_top_bar.set_address(arguments.get("server", _saved_address()))
		_link.open(GatewayAddress.url_of(_top_bar.address()))
	if arguments.has("capture"):
		var capture := Capture.new()
		capture.path = arguments["capture"]
		capture.seconds = int(arguments.get("seconds", "10"))
		add_child(capture)


func _process(_delta: float) -> void:
	_now_ms = Time.get_ticks_msec()
	_link.poll(_now_ms)
	_show_newest_picture()
	if _now_ms >= _refresh_at_ms:
		_refresh_at_ms = _now_ms + REFRESH_MS
		_measure_rate(_now_ms)
		_refresh(_now_ms)


func _on_picture(topic: String, jpeg: PackedByteArray, stamp_ns: int) -> void:
	if topic == "colour":
		_frames.offer([jpeg, stamp_ns])
		_picture_at_ms = _now_ms
		pictures_arrived += 1


func _on_message(topic: String, data: Dictionary, age_ms: float) -> void:
	match topic:
		"hud":
			_video.take_hud(data, _now_ms)
		"status":
			_servo.take_status(data, _now_ms)
			_telemetry.take_status(data, _now_ms)
		"motion":
			_telemetry.take_motion(data, _now_ms)
			_commands.take_motion(data, _now_ms, age_ms)
		"arm_ticket":
			_commands.take_ticket(data, _now_ms)
		"joints":
			_servo.take_joints(data, _now_ms)
		"gait":
			_robot.take_gait(data, _now_ms)
			_commands.take_gait(data, _now_ms)
		"track":
			_robot.take_track(data, _now_ms)
		"obstacles":
			_video.take_obstacles(data, _now_ms)
		"gyro":
			_gyro.take_gyro(data, _now_ms)
		"accel":
			_gyro.take_accel(data, _now_ms)


func _on_asked(command: String, fields: Dictionary) -> void:
	_commands.note_asked(command, _link.ask(command, fields), _now_ms)


func _on_address_typed(typed: String) -> void:
	var url := GatewayAddress.url_of(typed)
	if url.is_empty():
		_top_bar.ask_again()
		return
	var settings := ConfigFile.new()
	settings.set_value("gateway", "address", typed.strip_edges())
	if settings.save(SETTINGS) != OK:
		push_warning("the address could not be saved")
	_top_bar.leave_address()
	_link.open(url)


func _show_newest_picture() -> void:
	var newest: Variant = _frames.take()
	if newest == null:
		return
	var image := PictureDecoder.decode(newest[0])
	_is_unreadable = image == null
	if _is_unreadable:
		return
	_picture_stamp_ns = newest[1]
	_video.show_picture(image)
	pictures_shown += 1


func _measure_rate(now_ms: int) -> void:
	var elapsed := now_ms - _rate_from_ms
	if elapsed >= RATE_EVERY_MS:
		_picture_rate = (pictures_shown - _shown_before) * 1000.0 / elapsed
		_shown_before = pictures_shown
		_rate_from_ms = now_ms


func _refresh(now_ms: int) -> void:
	var age_ms := _link.clock.age_ms(_picture_stamp_ns, now_ms) if pictures_shown > 0 else NAN
	var silent_ms := NEVER if _picture_at_ms == NEVER else now_ms - _picture_at_ms
	var state := PictureState.of(age_ms, silent_ms, _is_unreadable)
	var tilt: Variant = _gyro.tilt(now_ms)
	_video.set_available(Labels.LAYER_PATH, _robot.has_path(now_ms))
	_video.set_available(Labels.LAYER_FOOTHOLDS, _robot.has_feet(now_ms))
	_video.refresh(now_ms, _link.source_of("colour"), state, age_ms, _picture_rate, tilt)
	_commands.refresh(now_ms, _link.state == GatewayLink.State.CONNECTED, _link.commands)
	_robot.refresh(now_ms)
	_gyro.refresh(now_ms, _link.source_of("gyro"))
	_servo.refresh(now_ms)
	_telemetry.refresh(now_ms)
	_top_bar.show_state(
			_link.clock.clock_ms(now_ms), _link.problem, _link.state == GatewayLink.State.CONNECTED,
			_video.state_text(state, "").trim_suffix(" · "), state == PictureState.LIVE, _gyro.is_live(now_ms))


## Lay the panels out for the size of the window.
func _arrange() -> void:
	var is_narrow := size.x < NARROW_WIDTH
	var is_low := size.y < LOW_HEIGHT and not is_narrow
	%Upper.vertical = is_narrow
	%Lower.vertical = is_narrow
	for column: Control in [%RightColumn, _telemetry]:
		column.custom_minimum_size.x = 0.0 if is_narrow else RIGHT_COLUMN_WIDTH
		column.size_flags_horizontal = Control.SIZE_EXPAND_FILL if is_narrow else Control.SIZE_FILL
	var width := size.x - 2 * MARGIN
	_video.arrange(is_narrow, is_low, width)
	_robot.arrange(is_narrow)
	_servo.arrange(width if is_narrow else width - RIGHT_COLUMN_WIDTH - 2 * MARGIN)
	_telemetry.arrange(is_low)


## A finger that moves over a panel scrolls the page: only what can be pressed keeps it.
func _let_touches_through(node: Node) -> void:
	for child in node.get_children():
		_let_touches_through(child)
	if node is Control and node.mouse_filter == MOUSE_FILTER_STOP and not (
			node is BaseButton or node is LineEdit or node is Slider or node is ScrollContainer or node is ScrollBar):
		node.mouse_filter = MOUSE_FILTER_PASS


func _saved_address() -> String:
	var settings := ConfigFile.new()
	settings.load(SETTINGS)
	return settings.get_value("gateway", "address", GatewayAddress.LOCAL)


## What every panel says, for a test: the words on the screen and not the data behind them.
func shown() -> Dictionary:
	return {
		"bar": _top_bar.shown(), "video": _video.shown(), "robot": _robot.shown(), "gyro": _gyro.shown(),
		"servo": _servo.shown(), "telemetry": _telemetry.shown(), "commands": _commands.shown(),
	}


## What stands after `--` on the command line, as name -> value.
static func _arguments() -> Dictionary:
	var arguments := {}
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("--"):
			arguments[argument.get_slice("=", 0).trim_prefix("--")] = argument.substr(argument.find("=") + 1)
	return arguments

extends Control
## The window. It hands what arrives to the panels, tells them ten times a second what time
## it is, and lays them out for its size.

const Capture := preload("res://capture.gd")
const GatewayAddress := preload("res://gateway_address.gd")
const GatewayLink := preload("res://gateway_link.gd")
const PictureFeed := preload("res://picture_feed.gd")
const PictureState := preload("res://picture_state.gd")
const PointsLayer := preload("res://points_layer.gd")
const Labels := preload("res://labels.gd")
const Layout := preload("res://layout.gd")
const RobotView := preload("res://robot_view.gd")
const Settings := preload("res://settings.gd")

# The engine only knows the name for everybody, "WebKit WebGL".
const NAME_OF_GPU := """(() => {
	const gl = document.createElement("canvas").getContext("webgl2");
	const names = gl && gl.getExtension("WEBGL_debug_renderer_info");
	return gl ? gl.getParameter(names ? names.UNMASKED_RENDERER_WEBGL : gl.RENDERER) : "no WebGL 2";
})()"""
## Not in the web viewer, which leaves it out with the plugin: see export_presets.cfg.
const SPLAT_LAYER := "res://splat_layer.gd"
const SMALLEST_WINDOW := Vector2i(1100, 700)
## Below this all panels stand under each other.
const NARROW_WIDTH := 1100.0
## Below this the panels save height.
const LOW_HEIGHT := 900.0
const RIGHT_COLUMN_WIDTH := 380.0
const MARGIN := 16.0
const REFRESH_MS := 100
## The pictures that cost nothing until their layer is switched on: layer -> feed.
const LAYER_FEEDS := {Labels.LAYER_DEPTH: "depth", Labels.LAYER_INFRARED: "infrared"}

## Of the colour picture, for a test and for a measurement.
var pictures_arrived: int:
	get:
		return _pictures["colour"].arrived
var pictures_shown: int:
	get:
		return _pictures["colour"].shown

var _link := GatewayLink.new()
var _pictures := {"colour": PictureFeed.new(), "depth": PictureFeed.new(), "infrared": PictureFeed.new()}
var _points := PointsLayer.new()
var _refresh_at_ms := 0
var _layout := Layout.DEFAULT
# The guide and the log, the one opened last at the end. One that gave way to the other is still in it.
var _opened: Array[Control] = []
var _is_making_room := false
# One time for all that happens in a frame, so that nothing seems to come from the future.
var _now_ms := 0

@onready var _top_bar: Control = %TopBar
@onready var _commands: Control = %Commands
@onready var _video: Control = %Video
@onready var _robot: Control = %Robot
@onready var _gyro: Control = %Gyro
@onready var _servo: Control = %Servo
@onready var _telemetry: Control = %Telemetry
@onready var _guide: Control = %Guide
@onready var _log: Control = %Log
@onready var _panels := {
	Layout.ROBOT: _robot, Layout.VIDEO: _video, Layout.GYRO: _gyro, Layout.SERVO: _servo, Layout.TELEMETRY: _telemetry,
}


func _ready() -> void:
	_link.message_arrived.connect(_on_message)
	_link.picture_arrived.connect(_on_picture)
	_link.answer_arrived.connect(_commands.take_answer)
	_commands.asked.connect(_on_asked)
	_top_bar.address_typed.connect(_on_address_typed)
	_video.layer_toggled.connect(_robot.toggle)
	_video.layer_toggled.connect(func(_layer: String, _is_on: bool) -> void: _follow_layers())
	_top_bar.layout_chosen.connect(_on_layout_chosen)
	_top_bar.help_asked.connect(_guide.toggle)
	_top_bar.log_asked.connect(_log.toggle)
	for panel: Control in [_guide, _log]:
		panel.visibility_changed.connect(_on_opened_or_closed.bind(panel))
	_robot.take_points(_points)
	_let_touches_through(self)
	_layout = Layout.known(Settings.read("window", "layout", Layout.DEFAULT))
	_top_bar.show_layout(_layout)
	# A phone packs two or three of its pixels into one of a page, a sharp screen likewise.
	get_window().content_scale_factor = maxf(1.0, DisplayServer.screen_get_scale())
	resized.connect(_arrange)
	_arrange()
	var arguments := _arguments()
	if OS.has_feature("web"):
		# A page may only read the gateway it came from, so there is nothing to choose.
		var location := JavaScriptBridge.get_interface("location")
		_top_bar.name_page(location.host)
		if RobotView.asks_for_light(location.search):
			_robot.tell_light(str(JavaScriptBridge.eval(NAME_OF_GPU)))
		_open(GatewayAddress.url_of_page(location.protocol, location.host))
	else:
		get_window().min_size = SMALLEST_WINDOW
		_top_bar.set_address(arguments.get("server", _saved_address()))
		_open(GatewayAddress.url_of(_top_bar.address()))
		if _asks_for_splat():
			var splat: Node3D = load(SPLAT_LAYER).new()
			_robot.take_splat(splat)
			splat.open(arguments.get("splat", ""))
	if arguments.has("capture"):
		var capture := Capture.new()
		capture.path = arguments["capture"]
		capture.seconds = int(arguments.get("seconds", "10"))
		add_child(capture)


func _process(delta: float) -> void:
	_now_ms = Time.get_ticks_msec()
	_link.poll(_now_ms)
	_commands.take_commands(_link.commands)
	_commands.send_due(_now_ms)
	_show_newest_pictures()
	if _now_ms >= _refresh_at_ms:
		_refresh_at_ms = _now_ms + REFRESH_MS
		_follow_layers()
		_refresh(_now_ms)
	_robot.move(_now_ms, delta)


func _on_picture(topic: String, jpeg: PackedByteArray, stamp_ns: int) -> void:
	# One of a layer that was just switched off can still be on its way.
	if _pictures.has(topic) and (not LAYER_FEEDS.values().has(topic) or _link.is_watching(topic)):
		_pictures[topic].offer(jpeg, stamp_ns, _now_ms)


func _on_message(topic: String, data: Dictionary, age_ms: float) -> void:
	match topic:
		"hud":
			_video.take_hud(data, _now_ms)
		"status":
			_servo.take_status(data, _now_ms)
			_robot.take_status(data, _now_ms)
			_telemetry.take_status(data, _now_ms)
			_guide.take_status(data, _now_ms)
		"motion":
			_telemetry.take_motion(data, _now_ms)
			_robot.take_motion(data, _now_ms)
			_commands.take_motion(data, _now_ms, age_ms)
		"arm_ticket":
			_commands.take_ticket(data, _now_ms)
		"joints":
			_servo.take_joints(data, _now_ms)
			_robot.take_joints(data, _now_ms)
		"gait":
			_robot.take_gait(data, _now_ms)
			_commands.take_gait(data, _now_ms)
			_guide.take_gait(data, _now_ms)
		"gait_defaults":
			_commands.take_defaults(data, _now_ms)
		"pose_source":
			_robot.take_source(data, _now_ms)
			_guide.take_source(data, _now_ms)
		"joypad":
			_guide.take_joypad(data, _now_ms)
		"log":
			_log.take_log(data, _now_ms)
		"track":
			_robot.take_track(data, _now_ms)
		"obstacles":
			_video.take_obstacles(data, _now_ms)
		"gyro":
			_gyro.take_gyro(data, _now_ms)
		"accel":
			_gyro.take_accel(data, _now_ms)


func _on_asked(command: String, fields: Dictionary) -> void:
	_commands.note_asked(command, _link.ask(command, fields), _now_ms, fields)


func _on_address_typed(typed: String) -> void:
	var url := GatewayAddress.url_of(typed)
	if url.is_empty():
		_top_bar.ask_again()
		return
	Settings.write("gateway", "address", typed.strip_edges())
	_top_bar.leave_address()
	_open(url)


func _open(url: String) -> void:
	_commands.forget()
	_points.come_from(url)
	_link.open(url)


func _on_layout_chosen(preset: String) -> void:
	_layout = Layout.known(preset)
	Settings.write("window", "layout", _layout)
	_arrange()


## The infrared picture takes the place of the colour one, which is then not decoded.
func _show_newest_pictures() -> void:
	var is_infrared: bool = _video.is_shown(Labels.LAYER_INFRARED)
	if is_infrared:
		_pictures["colour"].skip()
	var image: Image = _pictures["infrared" if is_infrared else "colour"].take()
	if image != null:
		_video.show_picture(image)
	# Nothing waits here while the layer is off, see _on_picture().
	image = _pictures["depth"].take()
	if image != null:
		_video.show_depth(image)


## Ask the gateway for the pictures of the layers that are on, and for no others. A new
## connection is asked again, whatever was asked of the one before.
func _follow_layers() -> void:
	for layer: String in LAYER_FEEDS:
		var feed: String = LAYER_FEEDS[layer]
		_video.set_available(layer, _link.offers(feed))
		_link.watch(feed, _video.is_shown(layer))
		if not _link.is_watching(feed):
			_pictures[feed].forget()


func _refresh(now_ms: int) -> void:
	for picture: PictureFeed in _pictures.values():
		picture.measure(now_ms)
	var base := "infrared" if _video.is_shown(Labels.LAYER_INFRARED) else "colour"
	var colour_state: int = _pictures["colour"].state(now_ms, _link.clock)
	var infrared := Labels.NOT_AVAILABLE
	if _link.is_watching("infrared"):
		infrared = _video.state_text(_pictures["infrared"].state(now_ms, _link.clock), "").trim_suffix(" · ")
	elif _link.offers("infrared"):
		infrared = Labels.OFF
	var tilt: Variant = _gyro.tilt(now_ms)
	_video.set_available(Labels.LAYER_PATH, _robot.has_path(now_ms))
	_video.set_available(Labels.LAYER_FOOTHOLDS, _robot.has_feet(now_ms))
	_video.refresh_depth(_pictures["depth"].state(now_ms, _link.clock), _pictures["depth"].age_ms(now_ms, _link.clock),
			_link.about("depth"))
	_video.refresh_infrared(_link.about("infrared"))
	_video.refresh(now_ms, _link.source_of(base), _pictures[base].state(now_ms, _link.clock),
			_pictures[base].age_ms(now_ms, _link.clock), _pictures[base].rate_hz, tilt)
	_commands.refresh(now_ms, _link.state == GatewayLink.State.CONNECTED, _link.commands)
	_robot.refresh(now_ms)
	_points.refresh(_link.clock.clock_ms(now_ms))
	_guide.refresh(now_ms)
	_log.refresh(now_ms)
	_gyro.refresh(now_ms, _link.source_of("gyro"))
	_servo.refresh(now_ms)
	_telemetry.refresh(now_ms)
	_top_bar.show_state(
			_link.clock.clock_ms(now_ms), _link.problem, _link.state == GatewayLink.State.CONNECTED,
			_video.state_text(colour_state, "").trim_suffix(" · "), colour_state == PictureState.LIVE, infrared,
			_gyro.is_live(now_ms))


## Lay the panels out as chosen, for the size of the window.
func _arrange() -> void:
	var is_narrow := size.x < NARROW_WIDTH
	var is_low := size.y < LOW_HEIGHT and not is_narrow
	var places := Layout.places(_layout, is_narrow)
	%MainRow.vertical = is_narrow
	_put(places["main"], %MainRow)
	_put(places["right"], %RightColumn)
	_put(places["bottom"], %BottomRow)
	%RightColumn.visible = not places["right"].is_empty()
	%BottomRow.visible = not places["bottom"].is_empty()
	for panel: String in Layout.PANELS:
		_panels[panel].visible = Layout.is_shown(_layout, panel)
	# Beside the servos it is as wide as the column it stands in otherwise.
	var is_beside_servos: bool = places["bottom"].has(Layout.TELEMETRY)
	_telemetry.custom_minimum_size.x = RIGHT_COLUMN_WIDTH if is_beside_servos else 0.0
	_telemetry.size_flags_horizontal = Control.SIZE_FILL if is_beside_servos else Control.SIZE_EXPAND_FILL
	var width := size.x - 2 * MARGIN
	var has_small_video: bool = places["right"].has(Layout.VIDEO)
	_video.arrange(is_narrow, is_low, has_small_video, width)
	_guide.arrange(is_narrow)
	_log.arrange(is_narrow)
	_make_room()
	_robot.arrange(is_narrow, Layout.is_large(_layout, Layout.ROBOT))
	_servo.arrange(width if is_narrow else width - RIGHT_COLUMN_WIDTH - 2 * MARGIN)
	_gyro.arrange(is_low or has_small_video)
	_telemetry.arrange(is_low or has_small_video, _layout == Layout.PILOTING)
	_video.set_in_layout([Labels.LAYER_PATH, Labels.LAYER_FOOTHOLDS], _panels[Layout.ROBOT].visible)


func _on_opened_or_closed(panel: Control) -> void:
	if _is_making_room:
		return
	_opened.erase(panel)
	if panel.visible:
		_opened.append(panel)
	_make_room()


## Where the guide and the log do not fit beside each other, the one opened last is shown. The other
## comes back when that one is closed, or when there is room again.
func _make_room() -> void:
	var has_room: bool = size.x >= _guide.WIDTH + _log.WIDTH
	_is_making_room = true
	for panel in _opened:
		panel.visible = has_room or panel == _opened.back()
	_is_making_room = false


func _put(panels: Array, place: Container) -> void:
	for i in panels.size():
		var panel: Control = _panels[panels[i]]
		if panel.get_parent() != place:
			panel.reparent(place, false)
		place.move_child(panel, i)
		panel.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		# In a column the first one takes the height that is left.
		panel.size_flags_vertical = Control.SIZE_EXPAND_FILL if i == 0 else Control.SIZE_FILL


## A finger that moves over a panel scrolls the page: only what can be pressed keeps it.
func _let_touches_through(node: Node) -> void:
	for child in node.get_children():
		_let_touches_through(child)
	if node is Control and node.mouse_filter == MOUSE_FILTER_STOP and not (
			node is BaseButton or node is LineEdit or node is Slider or node is ScrollContainer or node is ScrollBar):
		node.mouse_filter = MOUSE_FILTER_PASS


func _saved_address() -> String:
	return str(Settings.read("gateway", "address", GatewayAddress.LOCAL))


## What every panel says, for a test: the words on the screen and not the data behind them.
func shown() -> Dictionary:
	return {
		"bar": _top_bar.shown(), "video": _video.shown(), "robot": _robot.shown(), "gyro": _gyro.shown(),
		"servo": _servo.shown(), "telemetry": _telemetry.shown(), "commands": _commands.shown(),
		"guide": _guide.shown(), "log": _log.shown(),
	}


## Whether the program was started for a splat, if only with a slip: then the view says what is missing. Otherwise it
## is as if there were none.
static func _asks_for_splat(given := OS.get_cmdline_user_args()) -> bool:
	for argument in given:
		if argument.get_slice("=", 0) == "--splat":
			return true
	return false


## What stands after `--` on the command line, as name -> value. A name without a value is left out.
static func _arguments(given := OS.get_cmdline_user_args()) -> Dictionary:
	var arguments := {}
	for argument in given:
		if argument.begins_with("--") and argument.contains("="):
			arguments[argument.get_slice("=", 0).trim_prefix("--")] = argument.substr(argument.find("=") + 1)
	return arguments

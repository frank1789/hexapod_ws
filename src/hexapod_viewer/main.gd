extends Control
## The window: the colour picture, the lines of text of the robot, and a status line.

const Capture := preload("res://capture.gd")
const GatewayAddress := preload("res://gateway_address.gd")
const GatewayLink := preload("res://gateway_link.gd")
const HudText := preload("res://hud_text.gd")
const NewestFrame := preload("res://newest_frame.gd")
const PictureDecoder := preload("res://picture_decoder.gd")
const SilenceDetector := preload("res://silence_detector.gd")

const SETTINGS := "user://viewer.cfg"
const SILENCE_MS := 2000
const RATE_EVERY_MS := 1000
const NO_DATA := "NO DATA"
# What is on the screen after its topic went silent is old: it must not look live.
const STALE := Color(1, 1, 1, 0.3)

var pictures_arrived := 0
var pictures_shown := 0

var _link := GatewayLink.new()
var _frames := NewestFrame.new()
var _silence := {
	"colour": SilenceDetector.new(SILENCE_MS),
	"hud": SilenceDetector.new(SILENCE_MS),
	"status": SilenceDetector.new(SILENCE_MS),
}
var _colour_unreadable := false
var _texture: ImageTexture
var _picture_rate := 0.0
var _rate_from_ms := 0
var _shown_before := 0

@onready var _picture: TextureRect = %Picture
@onready var _hud_text: Label = %HudText
@onready var _status_text: Label = %StatusText
@onready var _address_row: Control = %AddressRow
@onready var _address: LineEdit = %Address


func _ready() -> void:
	_link.message_arrived.connect(_on_message)
	_link.picture_arrived.connect(_on_picture)
	_address.text_submitted.connect(_on_address_typed)
	%Connect.pressed.connect(func() -> void: _on_address_typed(_address.text))
	var arguments := _arguments()
	if OS.has_feature("web"):
		# A page may only read the gateway it came from, so there is nothing to choose.
		_address_row.hide()
		var location := JavaScriptBridge.get_interface("location")
		_link.open(GatewayAddress.url_of_page(location.protocol, location.host))
	else:
		_address.text = arguments.get("server", _saved_address())
		_link.open(GatewayAddress.url_of(_address.text))
	if arguments.has("capture"):
		var capture := Capture.new()
		capture.path = arguments["capture"]
		capture.seconds = int(arguments.get("seconds", "10"))
		add_child(capture)


func _process(_delta: float) -> void:
	var now := Time.get_ticks_msec()
	_link.poll(now)
	_show_newest_picture()
	_measure_rate(now)
	_show_status(now)


func _on_picture(topic: String, jpeg: PackedByteArray) -> void:
	if topic == "colour":
		_silence[topic].heard(Time.get_ticks_msec())
		_frames.offer(jpeg)
		pictures_arrived += 1


func _on_message(topic: String, data: Dictionary) -> void:
	if _silence.has(topic):
		_silence[topic].heard(Time.get_ticks_msec())
	if topic == "hud":
		_hud_text.text = "\n".join(HudText.lines_of(data.get("text")))


func _on_address_typed(typed: String) -> void:
	var url := GatewayAddress.url_of(typed)
	if url.is_empty():
		_address.grab_focus()
		return
	var settings := ConfigFile.new()
	settings.set_value("gateway", "address", typed.strip_edges())
	if settings.save(SETTINGS) != OK:
		push_warning("the address could not be saved")
	_address.release_focus()
	_link.open(url)


func _show_newest_picture() -> void:
	var jpeg: Variant = _frames.take()
	if jpeg == null:
		return
	var image := PictureDecoder.decode(jpeg)
	_colour_unreadable = image == null
	if _colour_unreadable:
		return
	if (
		_texture != null
		and Vector2i(_texture.get_size()) == image.get_size()
		and _texture.get_format() == image.get_format()
	):
		_texture.update(image)
	else:
		_texture = ImageTexture.create_from_image(image)
		_picture.texture = _texture
	pictures_shown += 1


func _measure_rate(now_ms: int) -> void:
	var elapsed := now_ms - _rate_from_ms
	if elapsed >= RATE_EVERY_MS:
		_picture_rate = (pictures_shown - _shown_before) * 1000.0 / elapsed
		_shown_before = pictures_shown
		_rate_from_ms = now_ms


func _show_status(now_ms: int) -> void:
	var colour_silent: bool = _silence["colour"].is_silent(now_ms)
	var hud_silent: bool = _silence["hud"].is_silent(now_ms)
	var colour_state := "%.0f Hz" % _picture_rate
	if colour_silent:
		colour_state = NO_DATA
	elif _colour_unreadable:
		colour_state = "UNREADABLE"
	_status_text.text = "   ".join([
		_link_state(),
		"CAMERA %s" % colour_state,
		"ROBOT TEXT %s" % (NO_DATA if hud_silent else "live"),
		"STATUS %s" % (NO_DATA if _silence["status"].is_silent(now_ms) else "live"),
		"%d fps" % Engine.get_frames_per_second(),
	])
	_picture.modulate = STALE if colour_silent or _colour_unreadable else Color.WHITE
	_hud_text.modulate = STALE if hud_silent else Color.WHITE


func _link_state() -> String:
	if _link.state == GatewayLink.State.CONNECTED:
		return "CONNECTED"
	return "CONNECTING" if _link.problem.is_empty() else "CONNECTING (%s)" % _link.problem


func _saved_address() -> String:
	var settings := ConfigFile.new()
	settings.load(SETTINGS)
	return settings.get_value("gateway", "address", GatewayAddress.LOCAL)


## What stands after `--` on the command line, as name -> value.
static func _arguments() -> Dictionary:
	var arguments := {}
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("--"):
			arguments[argument.get_slice("=", 0).trim_prefix("--")] = argument.substr(argument.find("=") + 1)
	return arguments

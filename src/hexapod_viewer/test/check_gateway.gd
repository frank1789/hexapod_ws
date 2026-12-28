extends SceneTree
## Runs the real window without a display and quits with 0 once it has
##   1. found no gateway, and tried again until there was one,
##   2. shown the picture and the text that came through it,
##   3. said NO DATA after they stopped,
##   4. stayed CONNECTED for longer than the link endures silence: the topics are quiet, the
##      gateway is not.
## Started by check.sh, which also starts the gateway and sends the sample.
##
##   godot --headless --path <project> --script res://test/check_gateway.gd -- --server=127.0.0.1:8090

const GatewayLink := preload("res://gateway_link.gd")

const ARRIVAL_LIMIT_MS := 45000
const SILENCE_LIMIT_MS := 30000
const QUIET_MS := GatewayLink.SILENCE_LIMIT_MS + 3000
const EXPECTED_TEXT := "ARMED\nTRIPOD"
const EXPECTED_SIZE := Vector2i(64, 48)
const EXPECTED_COLOUR := Color("338ced")
const TOLERANCE := 0.03

var _retried := false
var _arrived := false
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
	var status: String = _main._status_text.text
	var late := Time.get_ticks_msec() > _deadline_ms
	_retried = _retried or status.contains("no answer")
	if not _arrived:
		if (
			_main.pictures_shown > 0
			and _main._hud_text.text == EXPECTED_TEXT
			and status.begins_with("CONNECTED")
			and not status.contains("NO DATA")
		):
			_arrived = true
			_deadline_ms = Time.get_ticks_msec() + SILENCE_LIMIT_MS
			_check_picture()
			if not _retried and _main != null:
				_finish("the gateway was there from the start, so no second attempt was seen")
			print("check_gateway: arrived: %s" % status)
		elif late:
			_finish("%d pictures shown, text %s, status %s"
					% [_main.pictures_shown, JSON.stringify(_main._hud_text.text), status])
	elif not status.begins_with("CONNECTED"):
		_finish("the viewer left a gateway whose topics were quiet: %s" % status)
	elif _quiet_until_ms > 0:
		if Time.get_ticks_msec() > _quiet_until_ms:
			print("check_gateway: still there after %d s: %s" % [QUIET_MS / 1000, status])
			_finish("")
	elif status.count("NO DATA") == 3:
		print("check_gateway: silent: %s" % status)
		_quiet_until_ms = Time.get_ticks_msec() + QUIET_MS
	elif late:
		_finish("the topics went silent and the status still says %s" % status)
	return false


func _check_picture() -> void:
	var image: Image = _main._texture.get_image()
	if image == null or image.get_size() != EXPECTED_SIZE:
		_finish("the picture is not the one that was sent")
		return
	var colour := image.get_pixel(32, 24)
	if absf(colour.r - EXPECTED_COLOUR.r) + absf(colour.g - EXPECTED_COLOUR.g) + absf(colour.b - EXPECTED_COLOUR.b) > TOLERANCE:
		_finish("the picture has the colour %s" % colour.to_html(false))


func _finish(problem: String) -> void:
	_main = null
	if problem.is_empty():
		print("check_gateway: PASSED")
	else:
		printerr("check_gateway: FAILED: %s" % problem)
	quit(0 if problem.is_empty() else 1)

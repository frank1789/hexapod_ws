extends PanelContainer
## What the robot says about itself in numbers. Nothing measures the battery, the network or
## the load of its computer yet: those say so.

const AgedValue := preload("res://aged_value.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const PanelHeading := preload("res://panel_heading.gd")
const Tile := preload("res://tile.gd")

const GRAPH_HEIGHT := 34.0
# Whether the robot is armed is not shown from memory: the bridge says it ten times a second.
const STATE_LIMIT_MS := 1000

var _grid := GridContainer.new()
var _state := Tile.new(Labels.STATE)
var _network := Tile.new(Labels.NETWORK, Labels.NO_SOURCE)
var _battery := Tile.new(Labels.BATTERY, Labels.NO_SOURCE)
var _servo_cycle := Tile.new(Labels.SERVO_CYCLE, Labels.SERVO_CYCLE_TOOLTIP)
var _camera := Tile.new(Labels.CAMERA_RATE)
var _cpu := Tile.new(Labels.BOARD_CPU, Labels.NO_SOURCE)
var _battery_graph := Tile.new(Labels.BATTERY_GRAPH, Labels.NO_SOURCE)
var _armed := AgedValue.new()
var _status := AgedValue.new()


func _init() -> void:
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(PanelHeading.new(Labels.TELEMETRY))
	_grid.add_theme_constant_override("h_separation", 6)
	_grid.add_theme_constant_override("v_separation", 6)
	for tile: Control in [_state, _network, _battery, _servo_cycle, _camera, _cpu]:
		_grid.add_child(tile)
	column.add_child(_grid)
	_battery_graph.custom_minimum_size.y = GRAPH_HEIGHT
	_battery_graph.size_flags_vertical = Control.SIZE_EXPAND_FILL
	column.add_child(_battery_graph)
	add_child(column)


## The essential is what something measures.
func arrange(is_crowded: bool, is_essential: bool) -> void:
	_grid.columns = 3 if is_crowded or is_essential else 2
	for tile: Control in [_network, _battery, _cpu, _battery_graph]:
		tile.visible = not is_essential


func take_motion(data: Dictionary, now_ms: int) -> void:
	_armed.take(data.get("enabled"), now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_status.take(data, now_ms)


func refresh(now_ms: int) -> void:
	var armed: Variant = _armed.fresh(now_ms, STATE_LIMIT_MS)
	_state.say((Labels.ARMED if armed else Labels.STOPPED) if typeof(armed) == TYPE_BOOL else "")
	var status: Variant = _status.fresh(now_ms)
	var data: Dictionary = {} if status == null else status
	_servo_cycle.say(rate_text(data, "joint_command_rate_hz", "joint_command_age_s", Labels.COMMANDS_PER_SECOND))
	_camera.say(rate_text(data, "camera_rate_hz", "camera_age_s", Labels.FRAMES_PER_SECOND))


## A rate, unless its topic was never heard, or not for too long: then an empty text.
static func rate_text(status: Dictionary, rate_key: String, age_key: String, form: String) -> String:
	var rate := JsonValues.number(status, rate_key)
	var age_s := JsonValues.number(status, age_key)
	var is_recent := age_s >= 0.0 and age_s * 1000.0 < AgedValue.LIMIT_MS
	return form % rate if is_finite(rate) and is_recent else ""


## What the panel says, for a test.
func shown() -> Dictionary:
	return {
		"state": _state.text(), "network": _network.text(), "battery": _battery.text(),
		"servo_cycle": _servo_cycle.text(), "camera": _camera.text(), "cpu": _cpu.text(),
	}

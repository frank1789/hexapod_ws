extends PanelContainer
## Roll, pitch and the angular velocity, from the IMU inside the camera. It is off unless the
## camera was started with it, and then this panel says NO DATA.

const AgedValue := preload("res://aged_value.gd")
const Attitude := preload("res://attitude.gd")
const GyroGraph := preload("res://gyro_graph.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const PanelHeading := preload("res://panel_heading.gd")
const Tile := preload("res://tile.gd")

const GRAPH_HEIGHT := 56.0

var _heading := PanelHeading.new(Labels.GYROSCOPE)
var _note := Label.new()
var _roll := Tile.new(Labels.ROLL)
var _pitch := Tile.new(Labels.PITCH)
var _gyro_z := Tile.new(Labels.GYRO_Z)
var _graph := GyroGraph.new()
var _no_data := Label.new()
var _scale := Label.new()
var _rates := AgedValue.new()
var _acceleration := AgedValue.new()


func _init() -> void:
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(_heading)
	var tiles := HBoxContainer.new()
	tiles.add_theme_constant_override("separation", 6)
	for tile: Control in [_roll, _pitch, _gyro_z]:
		tiles.add_child(tile)
	column.add_child(tiles)
	_graph.custom_minimum_size.y = GRAPH_HEIGHT
	_no_data.theme_type_variation = &"Alarm"
	_no_data.text = Labels.NO_DATA
	_no_data.set_anchors_preset(Control.PRESET_FULL_RECT)
	_no_data.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_no_data.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_graph.add_child(_no_data)
	column.add_child(_graph)
	column.add_child(_legend())
	# Takes the height the panel is given beyond what it needs.
	_graph.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_note.theme_type_variation = &"Note"
	_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_note.mouse_filter = MOUSE_FILTER_PASS
	column.add_child(_note)
	add_child(column)
	arrange(false)


## A crowded column gets one line, and the whole under the pointer.
func arrange(is_crowded: bool) -> void:
	_note.text = Labels.GYROSCOPE_NOTE_SHORT if is_crowded else Labels.GYROSCOPE_NOTE
	_note.tooltip_text = Labels.GYROSCOPE_NOTE if is_crowded else ""


func _legend() -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	for axis in Labels.AXES.size():
		var name_label := Label.new()
		name_label.theme_type_variation = &"Small"
		name_label.add_theme_color_override("font_color", GyroGraph.COLOURS[axis])
		name_label.text = (Labels.LEGEND_DASHED if axis == GyroGraph.DASHED_AXIS else Labels.LEGEND_LINE) % Labels.AXES[axis]
		row.add_child(name_label)
	_scale.theme_type_variation = &"Small"
	row.add_child(_scale)
	return row


func take_gyro(data: Dictionary, now_ms: int) -> void:
	var radians: Variant = JsonValues.axes(data)
	if radians == null:
		return
	var degrees: Vector3 = radians * rad_to_deg(1.0)
	_rates.take(degrees, now_ms)
	_graph.add(degrees, now_ms)


func take_accel(data: Dictionary, now_ms: int) -> void:
	_acceleration.take(JsonValues.axes(data), now_ms)


## Whether the gyroscope is delivering.
func is_live(now_ms: int) -> bool:
	return _rates.fresh(now_ms) != null


## Roll and pitch in degrees, or null.
func tilt(now_ms: int) -> Variant:
	var acceleration: Variant = _acceleration.fresh(now_ms)
	return null if acceleration == null else Attitude.tilt(acceleration)


func refresh(now_ms: int, source: String) -> void:
	_heading.say(source)
	var angles: Variant = tilt(now_ms)
	_roll.say("" if angles == null else Labels.DEGREES % angles.x)
	_pitch.say("" if angles == null else Labels.DEGREES % angles.y)
	var rates: Variant = _rates.fresh(now_ms)
	_gyro_z.say("" if rates == null else Labels.DEGREES_PER_SECOND % rates.z)
	_graph.refresh(now_ms)
	_no_data.visible = rates == null
	_scale.text = Labels.LAST_SECONDS % [GyroGraph.WINDOW_MS / 1000, _graph.scale_dps]


## What the panel says, for a test.
func shown() -> Dictionary:
	return {
		"roll": _roll.text(), "pitch": _pitch.text(), "gyro_z": _gyro_z.text(),
		"no_data": _no_data.visible, "samples": _graph.size_of_window(),
	}

extends PanelContainer
## Eighteen bars in six groups: how far each servo is asked to go from rest.
##
## dashboard/joint_degrees repeats the last pose for ever, and says "at rest" before there
## was one. So the bars are shown only while the poses themselves are recent, which
## dashboard/status tells.

const AgedValue := preload("res://aged_value.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const LegBars := preload("res://leg_bars.gd")
const PanelHeading := preload("res://panel_heading.gd")
const ServoActivation := preload("res://servo_activation.gd")

const GAP := 10

var _grid := GridContainer.new()
var _legs := {}
var _pose := AgedValue.new()
var _command_age_s := AgedValue.new()


func _init() -> void:
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(PanelHeading.new(Labels.SERVO, Labels.SERVO_CAPTION))
	_grid.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_grid.add_theme_constant_override("h_separation", GAP)
	_grid.add_theme_constant_override("v_separation", GAP)
	column.add_child(_grid)
	var note := Label.new()
	note.theme_type_variation = &"Note"
	note.text = Labels.SERVO_NOTE
	note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	column.add_child(note)
	add_child(column)
	_show(ServoActivation.by_leg(PackedStringArray(), PackedFloat64Array()))


## As many legs beside each other as have room, in whole rows of the two sides.
func arrange(width: float) -> void:
	var fitting := floori((width + GAP) / (LegBars.SMALLEST.x + GAP))
	_grid.columns = 6 if fitting >= 6 else (3 if fitting >= 3 else maxi(fitting, 1))


func take_joints(data: Dictionary, now_ms: int) -> void:
	_pose.take(ServoActivation.by_leg(JsonValues.texts(data, "name"), JsonValues.numbers(data, "position")), now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_command_age_s.take(JsonValues.number(data, "joint_command_age_s"), now_ms)


func refresh(now_ms: int) -> void:
	var pose: Variant = _pose.fresh(now_ms)
	var age_s: Variant = _command_age_s.fresh(now_ms)
	if pose == null or age_s == null or not is_recent(age_s):
		pose = ServoActivation.by_leg(PackedStringArray(), PackedFloat64Array())
	_show(pose)


## -1 is a topic never heard, and NAN one that nobody can say it of.
static func is_recent(age_s: float) -> bool:
	return age_s >= 0.0 and age_s * 1000.0 < AgedValue.LIMIT_MS


func _show(pose: Dictionary) -> void:
	for leg: String in pose:
		if not _legs.has(leg):
			_legs[leg] = LegBars.new(Labels.OTHER_LEG if leg == ServoActivation.OTHER else leg)
			_grid.add_child(_legs[leg])
		_legs[leg].show_bars(pose[leg])
	if _legs.has(ServoActivation.OTHER):
		_legs[ServoActivation.OTHER].visible = pose.has(ServoActivation.OTHER)


## What stands above the bars, leg -> joint -> text, for a test.
func shown() -> Dictionary:
	var said := {}
	for leg: String in _legs:
		if _legs[leg].visible:
			said[leg] = _legs[leg].texts()
	return said

extends PanelContainer
## The model in the pose it was asked for, and beside it the walk from above.

const CommandedPose := preload("res://commanded_pose.gd")
const Labels := preload("res://labels.gd")
const PanelHeading := preload("res://panel_heading.gd")
const RobotView := preload("res://robot_view.gd")
const WalkPlot := preload("res://walk_plot.gd")

const MIN_HEIGHT := 130.0
const NARROW_HEIGHT := 200.0
const NARROW_VIEW_HEIGHT := 300.0
# How much of the panel the model gets, the walk being 1.
const LARGE_SHARE := 3.0
const SMALL_SHARE := 1.0

var _heading := PanelHeading.new(Labels.ROBOT)
var _row := BoxContainer.new()
var _view := RobotView.new()
var _plot := WalkPlot.new()
var _pose := CommandedPose.new()
var _is_narrow := false


func _init() -> void:
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(_heading)
	_row.size_flags_vertical = Control.SIZE_EXPAND_FILL
	# Not while the row is being laid out: its container would not hear of it.
	_row.resized.connect(_turn_row, CONNECT_DEFERRED)
	_row.add_theme_constant_override("separation", 8)
	for part: Control in [_view, _plot]:
		part.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		part.size_flags_vertical = Control.SIZE_EXPAND_FILL
		part.custom_minimum_size.y = MIN_HEIGHT
		_row.add_child(part)
	column.add_child(_row)
	add_child(column)


func arrange(is_narrow: bool, is_large: bool) -> void:
	_is_narrow = is_narrow
	_view.size_flags_stretch_ratio = LARGE_SHARE if is_large else SMALL_SHARE
	_view.custom_minimum_size.y = NARROW_VIEW_HEIGHT if is_narrow else MIN_HEIGHT
	_plot.custom_minimum_size.y = NARROW_HEIGHT if is_narrow else MIN_HEIGHT
	_turn_row()


## Beside each other in a low panel, one above the other in a high one.
func _turn_row() -> void:
	_row.vertical = _is_narrow or _row.size.y > _row.size.x


func tell_light(device: String) -> void:
	_view.tell_light(device)


func take_joints(data: Dictionary, now_ms: int) -> void:
	_pose.take_joints(data, now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_pose.take_status(data, now_ms)


func take_gait(data: Dictionary, now_ms: int) -> void:
	_plot.take_gait(data, now_ms)


func take_track(data: Dictionary, now_ms: int) -> void:
	_plot.take_track(data, now_ms)


func has_feet(now_ms: int) -> bool:
	return _plot.has_feet(now_ms)


func has_path(now_ms: int) -> bool:
	return _plot.has_path(now_ms)


func toggle(layer: String, is_on: bool) -> void:
	match layer:
		Labels.LAYER_PATH:
			_plot.shows_path = is_on
		Labels.LAYER_FOOTHOLDS:
			_plot.shows_feet = is_on
	_plot.visible = _plot.shows_path or _plot.shows_feet
	_plot.queue_redraw()


func refresh(now_ms: int) -> void:
	_pose.refresh(now_ms)
	_view.show_pose(_pose.state(), _pose.degrees())
	_plot.refresh(now_ms)
	var gait := _plot.gait(now_ms)
	_heading.say("%s · %s" % [Labels.WALK, Labels.NOT_AVAILABLE if gait.is_empty() else gait])


## What the panel says, for a test.
func shown() -> Dictionary:
	return {
		"caption": _heading.caption(), "track": _plot._drawn_track, "pose": _plot._drawn_pose,
		"model": _view.shown(), "degrees": _view._shown_degrees,
	}

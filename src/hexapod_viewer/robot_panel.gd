extends PanelContainer
## The model in the pose it was asked for, going over the ground as the steps are counted, and beside
## it the walk from above.

const CommandedPose := preload("res://commanded_pose.gd")
const Labels := preload("res://labels.gd")
const PanelHeading := preload("res://panel_heading.gd")
const RobotMotion := preload("res://robot_motion.gd")
const RobotView := preload("res://robot_view.gd")
const WalkPlot := preload("res://walk_plot.gd")

const MIN_HEIGHT := 130.0
const NARROW_HEIGHT := 200.0
const NARROW_VIEW_HEIGHT := 300.0
# How much of the panel the model gets, the walk being 1.
const LARGE_SHARE := 3.0
const SMALL_SHARE := 1.0
## For how long NOT LIVE stays over the model at least, also when the messages are back: shorter, nobody could read it.
const WORDS_STAY_MS := 1000

var _heading := PanelHeading.new(Labels.ROBOT)
var _row := BoxContainer.new()
var _view := RobotView.new()
var _plot := WalkPlot.new()
var _pose := CommandedPose.new()
var _motion := RobotMotion.new()
var _is_narrow := false
# When the walk said something that no step was made for yet, or -1.
var _walked_ms := -1
# Since when NOT LIVE is over the model, or -1.
var _not_live_ms := -1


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


func take_splat(layer: Node3D) -> void:
	_view.take_splat(layer)


func take_points(layer: Node3D) -> void:
	_view.take_points(layer)


func take_joints(data: Dictionary, now_ms: int) -> void:
	_pose.take_joints(data, now_ms)
	_motion.hear_angles(now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_pose.take_status(data, now_ms)


func take_gait(data: Dictionary, now_ms: int) -> void:
	_plot.take_gait(data, now_ms)
	if now_ms != _walked_ms:
		_step()
	_motion.take_gait(data, now_ms)
	_walked_ms = now_ms


## Once for all that came since the last picture: in a burst the first messages are of another moment than the
## newest angles.
func _step() -> void:
	if _walked_ms < 0:
		return
	_pose.refresh(_walked_ms)
	_motion.step(_pose.degrees(), _walked_ms)
	_walked_ms = -1


func take_motion(data: Dictionary, now_ms: int) -> void:
	_motion.take_motion(data, now_ms)


func take_source(data: Dictionary, now_ms: int) -> void:
	_motion.take_source(data, now_ms)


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
	_view.show_layers(_plot.shows_path, _plot.shows_feet)
	_plot.visible = _plot.shows_path or _plot.shows_feet
	_plot.queue_redraw()


func refresh(now_ms: int) -> void:
	_step()
	_pose.refresh(now_ms)
	if _motion.is_walk_silent(now_ms):
		_motion.step(_pose.degrees(), now_ms)
	_plot.refresh(now_ms)
	_view.show_track(_plot._drawn_track)
	_view.say_place(_place_text(now_ms))
	move(now_ms, 0.0)
	var gait := _plot.gait(now_ms)
	_heading.say("%s · %s" % [Labels.WALK, Labels.NOT_AVAILABLE if gait.is_empty() else gait])


func _place_text(now_ms: int) -> String:
	if not _plot.has_feet(now_ms) or _motion.is_waiting(now_ms):
		return Labels.NO_DATA
	if _motion.is_held():
		return Labels.PLACE_HELD
	if _motion.is_apart():
		return Labels.PLACE_APART
	if _motion.is_body_worked_out():
		return Labels.PLACE_WORKED_OUT % _motion.placed_by()
	return Labels.PLACE_WITH_MAYA if _motion.is_from_maya(now_ms) else Labels.PLACE_COUNTED


## Once for every picture on the screen: `seconds` have passed since the last.
func move(now_ms: int, seconds: float) -> void:
	_step()
	var frame := _motion.frame(now_ms)
	if frame.is_empty():
		return
	if _motion.is_waiting(now_ms):
		# With the words over the model, and not at the next refresh.
		_view.say_place(Labels.NO_DATA)
	_view.show_pose(_state_to_say(now_ms), frame["degrees"])
	_view.show_place(frame["place"], frame["jumps"], seconds)
	_view.show_feet(_motion.walk(now_ms) if _motion.is_apart() else frame["place"], _motion.is_walk_silent(now_ms))


## The state of the pose, and NOT_LIVE for as long as messages are missing or somebody has to read it.
func _state_to_say(now_ms: int) -> int:
	var state := _pose.state()
	if state == CommandedPose.NO_DATA:
		_not_live_ms = -1
		return state
	if state == CommandedPose.NOT_LIVE or _motion.is_behind(now_ms):
		_not_live_ms = now_ms if _not_live_ms < 0 else _not_live_ms
	elif _not_live_ms >= 0 and now_ms - _not_live_ms >= WORDS_STAY_MS:
		_not_live_ms = -1
	return state if _not_live_ms < 0 else CommandedPose.NOT_LIVE


## What the panel says, for a test.
func shown() -> Dictionary:
	return {
		"caption": _heading.caption(), "track": _plot._drawn_track, "pose": _plot._drawn_pose,
		"model": _view.shown(), "degrees": _view._shown_degrees,
		"place": _view.shown_place(), "points": _view.shown_points(),
	}

extends PanelContainer
## The place of the model, which is not built yet, and beside it the walk from above.

const Labels := preload("res://labels.gd")
const PanelHeading := preload("res://panel_heading.gd")
const WalkPlot := preload("res://walk_plot.gd")

const MIN_HEIGHT := 130.0
const NARROW_HEIGHT := 200.0

var _heading := PanelHeading.new(Labels.ROBOT)
var _empty := PanelContainer.new()
var _plot := WalkPlot.new()


func _init() -> void:
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(_heading)
	var row := BoxContainer.new()
	row.size_flags_vertical = Control.SIZE_EXPAND_FILL
	# Beside each other in a low panel, one above the other in a high one.
	row.resized.connect(func() -> void: row.vertical = row.size.y > row.size.x)
	row.add_theme_constant_override("separation", 8)
	_empty.theme_type_variation = &"Tile"
	_empty.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_empty.size_flags_vertical = Control.SIZE_EXPAND_FILL
	var words := Label.new()
	words.theme_type_variation = &"Note"
	words.text = Labels.ROBOT_EMPTY
	words.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	words.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	words.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_empty.add_child(words)
	_plot.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_plot.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_plot.custom_minimum_size.y = MIN_HEIGHT
	row.add_child(_empty)
	row.add_child(_plot)
	column.add_child(row)
	add_child(column)


func arrange(is_narrow: bool) -> void:
	_plot.custom_minimum_size.y = NARROW_HEIGHT if is_narrow else MIN_HEIGHT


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
	_plot.refresh(now_ms)
	var gait := _plot.gait(now_ms)
	_heading.say("%s · %s" % [Labels.WALK, Labels.NOT_AVAILABLE if gait.is_empty() else gait])


## What the panel says, for a test.
func shown() -> Dictionary:
	return {"caption": _heading.caption(), "track": _plot._drawn_track, "pose": _plot._drawn_pose}

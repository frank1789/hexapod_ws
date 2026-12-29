extends HSlider
## One number of the walk that a person may change, and beside it what the robot says it is.
##
## It never shows a wish as a fact: moved, it goes back until the robot says the same. It asks
## once a drag, when that ends, and once for each key.

signal chosen(value: float)

const Labels := preload("res://labels.gd")

const SLIDER_WIDTH := 150.0

## What the number is, in words. It stands beside the slider.
var said := Label.new()

var _words: String
var _shown_per_unit: float
var _by: float
var _is_dragging := false


## `words` says the number after it was multiplied by `shown_per_unit`; `by` is one step of the slider.
func _init(words: String, by: float, shown_per_unit := 1.0) -> void:
	_words = words
	_by = by
	_shown_per_unit = shown_per_unit
	custom_minimum_size.x = SLIDER_WIDTH
	size_flags_vertical = Control.SIZE_SHRINK_CENTER
	editable = false
	# The wheel scrolls the page, and must not change the walk on the way.
	scrollable = false
	said.theme_type_variation = &"Small"
	drag_started.connect(func() -> void: _is_dragging = true)
	drag_ended.connect(_on_drag_ended)
	value_changed.connect(_on_value_changed)


## What may be chosen; nothing, when the two are no range.
func take_range(least: float, most: float) -> void:
	if not (is_finite(least) and is_finite(most) and least < most):
		_is_dragging = false
		editable = false
		return
	editable = true
	if [least, most, _by] == [min_value, max_value, step]:
		return
	_is_dragging = false
	set_block_signals(true)
	min_value = least
	max_value = most
	step = _by
	set_block_signals(false)


## What the robot says; NAN when it does not, and then `without` is written.
func show_robot(number: float, without := Labels.NOT_AVAILABLE) -> void:
	if _is_dragging:
		return
	said.text = _in_words(number) if is_finite(number) else without
	if is_finite(number):
		set_value_no_signal(number)


func _in_words(number: float) -> String:
	return _words % (number * _shown_per_unit)


func _on_drag_ended(is_changed: bool) -> void:
	_is_dragging = false
	if is_changed:
		chosen.emit(value)


# From the keyboard; a drag asks once, when it ends.
func _on_value_changed(number: float) -> void:
	said.text = _in_words(number)
	if not _is_dragging:
		chosen.emit(number)

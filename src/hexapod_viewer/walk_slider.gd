extends HSlider
## One number of the walk that a person may change, what the robot says it is, and what it was
## asked to be.
##
## The slider goes with the hand, and the number asked for stands beside it with an arrow. The
## number of the robot stands before that and changes only when the robot says so. Once it says
## the same, or has not for WISH_LIMIT_MS, the slider is where the robot is.

signal chosen(value: float)
## The hand is off the slider: there is no newer value to wait for.
signal let_go

const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")

## High enough for a finger, with another slider right below.
const SLIDER_SIZE := Vector2(150, 36)
## A new length waits for the feet in the air, 0.7 s at speed 1: this is enough down to a quarter of it.
const WISH_LIMIT_MS := 3000

## What the robot says the number is, in words. It stands beside the slider.
var said := Label.new()
## What was asked for, as long as the robot does not say the same.
var asked := Label.new()

var _words: String
var _shown_per_unit: float
var _by: float
var _is_dragging := false
var _robot := NAN
# NAN for none.
var _wish := NAN
var _wished_at_ms := 0


## `words` says the number after it was multiplied by `shown_per_unit`; `by` is one step of the slider.
func _init(words: String, by: float, shown_per_unit := 1.0) -> void:
	_words = words
	_by = by
	_shown_per_unit = shown_per_unit
	custom_minimum_size = SLIDER_SIZE
	size_flags_vertical = Control.SIZE_SHRINK_CENTER
	editable = false
	# The wheel scrolls the page, and must not change the walk on the way.
	scrollable = false
	said.theme_type_variation = &"Small"
	asked.theme_type_variation = &"Small"
	asked.add_theme_color_override("font_color", Palette.WARNING)
	drag_started.connect(func() -> void: _is_dragging = true)
	drag_ended.connect(_on_drag_ended)
	value_changed.connect(func(number: float) -> void: chosen.emit(number))


## What may be chosen; nothing, when the two are no range.
func take_range(least: float, most: float) -> void:
	if not (is_finite(least) and is_finite(most) and least < most):
		_is_dragging = false
		editable = false
		forget_wish()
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


## The robot was, or is about to be, asked for this.
func wish(number: float, now_ms: int) -> void:
	_wish = number
	_wished_at_ms = now_ms
	if not _is_dragging:
		set_value_no_signal(number)
	_show_wish()


## Counted from when the hand let go, not from when it last moved.
func keep_wish(now_ms: int) -> void:
	_wished_at_ms = now_ms


func is_dragged() -> bool:
	return _is_dragging


## It will not come true.
func forget_wish() -> void:
	_wish = NAN
	_show_wish()


## What the robot says; NAN when it does not, and then `without` is written. `is_settled` when it
## was told everything that was asked for: before that the same number may be one from the past.
func show_robot(number: float, now_ms: int, is_settled: bool, without := Labels.NOT_AVAILABLE) -> void:
	_robot = number
	said.text = _in_words(number) if is_finite(number) else without
	if not _is_dragging and (now_ms - _wished_at_ms >= WISH_LIMIT_MS or is_settled and absf(number - _wish) < _by / 2):
		_wish = NAN
	if not _is_dragging and is_nan(_wish) and is_finite(number):
		set_value_no_signal(number)
	_show_wish()


func _show_wish() -> void:
	# Empty and not hidden: nothing beside a slider may move while a finger is on it.
	asked.text = "" if is_nan(_wish) or _in_words(_wish) == _in_words(_robot) else Labels.ASKED_NUMBER % _in_words(_wish)


func _in_words(number: float) -> String:
	return _words % (number * _shown_per_unit)


func _on_drag_ended(_is_changed: bool) -> void:
	_is_dragging = false
	let_go.emit()

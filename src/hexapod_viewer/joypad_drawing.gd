extends Control
## The joypad seen from above, each control in its place and lit while the robot hears it pressed.
## Beside it stands what each does, joined by a line, or its number where the words do not fit.
## joypad_layout.gd works out where everything goes.

# The engine spells it so. cspell:ignore colored
const Controls := preload("res://joypad_controls.gd")
const JoypadIcon := preload("res://joypad_icon.gd")
const JoypadLayout := preload("res://joypad_layout.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const VIEWER_THEME := preload("res://viewer_theme.tres")

const NAME_SIZE := 14
const WORDS_SIZE := 12
const NUMBER_SIZE := 12
## A space at the end of a line would push it away from the edge it stands at.
const BREAKS := TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_TRIM_EDGE_SPACES
const BALANCE_STEP := 8.0
const LINE_WIDTH := 1.0
const LIT_LINE_WIDTH := 1.5

## Each time it was laid out: whether the words stand beside it.
signal arranged(has_words: bool)

var _icons := {}
var _layout := {}
var _lit := []


func _init() -> void:
	mouse_filter = MOUSE_FILTER_IGNORE
	for control: String in Controls.CONTROLS:
		var icon := JoypadIcon.new(control)
		icon.custom_minimum_size = Vector2.ZERO
		_icons[control] = icon
		add_child(icon)
	resized.connect(_arrange)


## `values` of JoypadState, and whether the body of the robot follows the tilt.
func show_values(values: Dictionary, is_tilt_followed: bool) -> void:
	for icon: JoypadIcon in _icons.values():
		icon.show_values(values)
		icon.show_followed(is_tilt_followed)
	var now_lit := lit()
	if now_lit != _lit:
		_lit = now_lit
		queue_redraw()


## The fields that are drawn as pressed or leaning.
func lit() -> Array:
	var found := []
	for icon: JoypadIcon in _icons.values():
		found.append_array(icon.lit())
	return found


## How large a label is: the name and the words below it, or a number.
static func measure(control: String, width: float, has_words: bool) -> Vector2:
	if not has_words:
		return Vector2(minf(width, JoypadLayout.NUMBERS["column"]), _font(false).get_height(NUMBER_SIZE))
	var said: Array = Labels.JOYPAD_CONTROLS[control]
	var height := _size_of(said, width).y
	# As narrow as it can be without another line, so that no single word is left on the last one.
	var trial := _size_of(said, width - BALANCE_STEP)
	while trial.y <= height and trial.x <= width - BALANCE_STEP:
		width -= BALANCE_STEP
		trial = _size_of(said, width - BALANCE_STEP)
	return Vector2(width, height)


static func _size_of(said: Array, width: float) -> Vector2:
	var name_size := _font(true).get_multiline_string_size(said[0], HORIZONTAL_ALIGNMENT_LEFT, width, NAME_SIZE, -1, BREAKS)
	var words_size := _font(false).get_multiline_string_size(said[1], HORIZONTAL_ALIGNMENT_LEFT, width, WORDS_SIZE, -1, BREAKS)
	return Vector2(maxf(name_size.x, words_size.x), name_size.y + words_size.y).ceil()


## How far below the top of a label its line meets it: the middle of its first line.
static func joint(has_words: bool) -> float:
	return (_font(true).get_height(NAME_SIZE) if has_words else _font(false).get_height(NUMBER_SIZE)) / 2


static func layout_for(width: float) -> Dictionary:
	var has_words := JoypadLayout.has_words(width)
	return JoypadLayout.arrange(width, measure.bind(has_words), joint(has_words))


static func _font(is_name: bool) -> Font:
	return VIEWER_THEME.get_font("font", "Heading") if is_name else VIEWER_THEME.default_font


func _arrange() -> void:
	if size.x <= 0.0 or (not _layout.is_empty() and is_equal_approx(_layout["size"].x, size.x)):
		return
	_layout = layout_for(size.x)
	custom_minimum_size.y = _layout["size"].y
	for control: String in _icons:
		# An icon is a square, and what is drawn of it stands in its middle.
		var place: Rect2 = _layout["places"][control]
		var shape: int = Controls.CONTROLS[control]["shape"]
		var side := place.size.x * Controls.SIDE / Controls.extent(shape).size.x
		_icons[control].size = Vector2(side, side)
		_icons[control].position = place.get_center() - Vector2(side, side) / 2
	queue_redraw()
	arranged.emit(JoypadLayout.has_words(size.x))


func _draw() -> void:
	if _layout.is_empty():
		return
	var outline := JoypadLayout.outline(_layout["pad"])
	draw_colored_polygon(outline, Palette.GRID)
	outline.append(outline[0])
	draw_polyline(outline, Palette.GROUND_LINE, 1.5, true)
	var lit_controls := _icons.keys().filter(func(control: String) -> bool: return not _icons[control].lit().is_empty())
	for control: String in _icons:
		var is_lit := lit_controls.has(control)
		draw_polyline(_layout["leaders"][control], Palette.BLUE if is_lit else Palette.GROUND_LINE,
				LIT_LINE_WIDTH if is_lit else LINE_WIDTH, true)
	for control: String in _icons:
		_write(control, Palette.BRIGHT if lit_controls.has(control) else Palette.TEXT)


func _write(control: String, colour: Color) -> void:
	var place: Rect2 = _layout["labels"][control]
	var side: int = JoypadLayout.PLACES[control]["side"]
	if not JoypadLayout.has_words(size.x):
		var baseline := place.position + Vector2(0, _font(false).get_ascent(NUMBER_SIZE))
		draw_string(_font(false), baseline, str(JoypadLayout.number(control)), HORIZONTAL_ALIGNMENT_CENTER, place.size.x, NUMBER_SIZE, colour)
		return
	# Towards the pad, so that a line ends at its words.
	var alignment := HORIZONTAL_ALIGNMENT_CENTER
	if side == JoypadLayout.Side.LEFT:
		alignment = HORIZONTAL_ALIGNMENT_RIGHT
	elif side == JoypadLayout.Side.RIGHT:
		alignment = HORIZONTAL_ALIGNMENT_LEFT
	var said: Array = Labels.JOYPAD_CONTROLS[control]
	var width := measure(control, place.size.x, true).x
	var at := place.position
	if side == JoypadLayout.Side.LEFT:
		at.x = place.end.x - width
	var name_height := _font(true).get_multiline_string_size(said[0], alignment, width, NAME_SIZE, -1, BREAKS).y
	draw_multiline_string(_font(true), at + Vector2(0, _font(true).get_ascent(NAME_SIZE)), said[0],
			alignment, width, NAME_SIZE, -1, colour, BREAKS)
	draw_multiline_string(_font(false), at + Vector2(0, name_height + _font(false).get_ascent(WORDS_SIZE)), said[1],
			alignment, width, WORDS_SIZE, -1, Palette.MUTED, BREAKS)

extends Control
## The bars of one leg: a percentage, the bar, the name of the joint, and the leg below.
## Drawn in one piece, and only when a number on it changes.

const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const ServoActivation := preload("res://servo_activation.gd")

const SMALLEST := Vector2(104, 100)
const FONT_SIZE := 11
const LEG_FONT_SIZE := 12
const MARGIN := 5.0
const GAP := 8.0
const LINE := 16.0

var _leg: String
var _bars := {}


func _init(leg: String) -> void:
	_leg = leg
	custom_minimum_size = SMALLEST
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	resized.connect(queue_redraw)


## Joint -> percent, NAN for one that is not known. Whole percent are drawn, so a change of
## less is none.
func show_bars(bars: Dictionary) -> void:
	var rounded := {}
	for joint: String in bars:
		rounded[joint] = Labels.PERCENT % bars[joint] if is_finite(bars[joint]) else Labels.NOT_AVAILABLE
	if rounded != texts():
		_bars = bars
		queue_redraw()


## Joint -> what stands above its bar.
func texts() -> Dictionary:
	var said := {}
	for joint: String in _bars:
		said[joint] = Labels.PERCENT % _bars[joint] if is_finite(_bars[joint]) else Labels.NOT_AVAILABLE
	return said


func _draw() -> void:
	draw_style_box(get_theme_stylebox("panel", "Tile"), Rect2(Vector2.ZERO, size))
	var font := get_theme_font("font", "Reading")
	draw_string(font, Vector2(MARGIN, size.y - MARGIN), _leg, HORIZONTAL_ALIGNMENT_CENTER, size.x - 2 * MARGIN,
			LEG_FONT_SIZE, Palette.TEXT)
	if _bars.is_empty():
		return
	var width := (size.x - 2 * MARGIN - GAP * (_bars.size() - 1)) / _bars.size()
	var top := MARGIN + LINE
	var height := size.y - top - 2 * LINE - MARGIN - 2
	var said := texts()
	var x := MARGIN
	for joint: String in _bars:
		draw_string(font, Vector2(x - GAP / 2, MARGIN + font.get_ascent(FONT_SIZE)), said[joint], HORIZONTAL_ALIGNMENT_CENTER,
				width + GAP, FONT_SIZE, Palette.TEXT)
		draw_rect(Rect2(x, top, width, height), Palette.LINE)
		var value: float = _bars[joint]
		if is_finite(value):
			var filled := height * value / 100.0
			draw_rect(Rect2(x, top + height - filled, width, filled),
					Palette.ORANGE if ServoActivation.is_high(value) else Palette.BLUE)
		draw_string(font, Vector2(x - GAP / 2, top + height + font.get_ascent(FONT_SIZE) + 1), joint, HORIZONTAL_ALIGNMENT_CENTER,
				width + GAP, FONT_SIZE, Palette.MUTED)
		x += width + GAP

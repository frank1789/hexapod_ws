extends Control
## One control of the joypad, drawn here with plain shapes, and lit while the robot hears it pressed.

# The engine spells it so. cspell:ignore colored
const Controls := preload("res://joypad_controls.gd")
const Palette := preload("res://palette.gd")

const Shape := Controls.Shape
const SIDE := 44.0
const LINE_WIDTH := 2.0
const FONT_SIZE := 13
const ROUND_POINTS := 40
## How far the cap of a stick goes from the middle when it leans all the way.
const LEAN := 9.0
const CAP_RADIUS := 11.0
## Less than this is a trigger or a stick at rest.
const LEAST := 0.05

var _shape: int
var _fields: Array
var _mark: String
# Field -> how far; empty while nothing is heard, and then it is drawn plain.
var _values := {}


func _init(control: String) -> void:
	var about: Dictionary = Controls.CONTROLS[control]
	_shape = about["shape"]
	_fields = about["fields"]
	_mark = about.get("mark", "")
	custom_minimum_size = Vector2(SIDE, SIDE)
	size_flags_vertical = SIZE_SHRINK_BEGIN
	mouse_filter = MOUSE_FILTER_IGNORE


## `values` of JoypadState.
func show_values(values: Dictionary) -> void:
	var mine := {}
	for field: String in _fields:
		if values.has(field):
			mine[field] = values[field]
	if mine != _values:
		_values = mine
		queue_redraw()


## The fields that are drawn as pressed or leaning.
func lit() -> Array:
	return _fields.filter(func(field: String) -> bool: return absf(_of(field)) >= LEAST)


## Where the cap of the stick goes, on the screen: y of the joypad is away from the person, so up.
func lean() -> Vector2:
	return Vector2(_of(_fields[0]), -_of(_fields[1])).limit_length() if _shape == Shape.STICK else Vector2.ZERO


func _of(field: String) -> float:
	return _values.get(field, 0.0)


func _draw() -> void:
	draw_set_transform((size - Vector2(SIDE, SIDE)) / 2)
	var is_lit := not lit().is_empty()
	var line := Palette.BRIGHT if is_lit else Palette.MUTED
	var fill := Palette.BLUE if is_lit else Palette.BACKGROUND
	match _shape:
		Shape.TRIANGLE, Shape.CIRCLE, Shape.CROSS, Shape.SQUARE:
			_round(18.0, fill, line)
			_draw_face(line)
		Shape.START:
			_body(Rect2(6, 13, 32, 18), 9.0, fill, line)
			draw_colored_polygon([Vector2(18, 17), Vector2(28, 22), Vector2(18, 27)], line)
		Shape.SELECT:
			_body(Rect2(6, 13, 32, 18), 9.0, fill, line)
			draw_rect(Rect2(17, 19, 10, 6), line)
		Shape.HOME:
			_round(18.0, fill, line)
			_round(6.0, line, line)
		Shape.SHOULDER:
			_body(Rect2(3, 13, 38, 18), 6.0, fill, line)
			_write(line)
		Shape.TRIGGER:
			_body(Rect2(6, 4, 32, 36), 10.0, Palette.BACKGROUND, line)
			# It fills from below as far as it is pulled.
			var pull := clampf(_of(_fields[0]), 0.0, 1.0) * 32.0
			if is_lit:
				_body(Rect2(8, 38.0 - pull, 28, pull), minf(8.0, pull / 2), Palette.BLUE, Palette.BLUE)
			_write(line)
		Shape.STICK:
			_round(20.0, Palette.BACKGROUND, line)
			for way in 4:
				_arrowhead(Vector2.from_angle(way * PI / 2), 17.0, 3.0, Palette.MUTED)
			_round(CAP_RADIUS, fill, line, lean() * LEAN)
			_write(line, lean() * LEAN)
		Shape.STICK_PRESS:
			_round(20.0, Palette.BACKGROUND, line)
			_round(14.0, fill, line)
			_write(line)
		Shape.ARROWS:
			for i in 4:
				# The fields go round from up, clockwise.
				var way := Vector2.UP.rotated(i * PI / 2)
				var is_down: bool = _of(_fields[i]) >= LEAST
				var arm := Rect2(Vector2(22, 22) + way * 12.5 - Vector2(6.5, 6.5), Vector2(13, 13))
				_body(arm, 3.0, Palette.BLUE if is_down else Palette.BACKGROUND, Palette.BRIGHT if is_down else Palette.MUTED)
				_arrowhead(way, 16.0, 3.5, Palette.BRIGHT if is_down else Palette.MUTED)


func _draw_face(line: Color) -> void:
	var middle := Vector2(SIDE, SIDE) / 2
	match _shape:
		Shape.TRIANGLE:
			var corners := PackedVector2Array()
			for i in 4:
				corners.append(middle + Vector2(0, 1.5) + Vector2.UP.rotated(i * TAU / 3) * 9.5)
			draw_polyline(corners, line, LINE_WIDTH, true)
		Shape.CIRCLE:
			draw_arc(middle, 8.0, 0.0, TAU, ROUND_POINTS, line, LINE_WIDTH, true)
		Shape.CROSS:
			draw_line(middle - Vector2(7, 7), middle + Vector2(7, 7), line, LINE_WIDTH, true)
			draw_line(middle - Vector2(7, -7), middle + Vector2(7, -7), line, LINE_WIDTH, true)
		Shape.SQUARE:
			draw_rect(Rect2(middle - Vector2(7, 7), Vector2(14, 14)), line, false, LINE_WIDTH)


func _round(radius: float, fill: Color, line: Color, off := Vector2.ZERO) -> void:
	var middle := Vector2(SIDE, SIDE) / 2 + off
	draw_circle(middle, radius, fill, true, -1.0, true)
	draw_arc(middle, radius, 0.0, TAU, ROUND_POINTS, line, LINE_WIDTH, true)


func _body(place: Rect2, corner: float, fill: Color, line: Color) -> void:
	var box := StyleBoxFlat.new()
	box.bg_color = fill
	box.border_color = line
	box.set_border_width_all(int(LINE_WIDTH))
	box.set_corner_radius_all(int(corner))
	draw_style_box(box, place)


func _arrowhead(way: Vector2, out: float, half: float, colour: Color) -> void:
	var tip := Vector2(SIDE, SIDE) / 2 + way * (out + half / 2)
	var across := way.orthogonal() * half
	draw_colored_polygon([tip, tip - way * half + across, tip - way * half - across], colour)


func _write(colour: Color, off := Vector2.ZERO) -> void:
	var font := get_theme_font("font", "Heading")
	var baseline := (SIDE + font.get_ascent(FONT_SIZE) - font.get_descent(FONT_SIZE)) / 2
	draw_string(font, Vector2(0, baseline) + off, _mark, HORIZONTAL_ALIGNMENT_CENTER, SIDE, FONT_SIZE, colour)

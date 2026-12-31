extends Control
## One control of the joypad, drawn here with plain shapes, and lit while the robot hears it pressed.
## It is as large as it is made: 44 in a row, and what its place on the drawing of the joypad asks.

# The engine spells it so. cspell:ignore clampi colored
const Controls := preload("res://joypad_controls.gd")
const Palette := preload("res://palette.gd")

const Shape := Controls.Shape
const SIDE := Controls.SIDE
const LINE_WIDTH := 2.0
const FONT_SIZE := 13
## Smaller than this nobody reads it, also where the drawing of the pad is small.
const LEAST_FONT_SIZE := 10
## A wide shoulder does not shout.
const MOST_FONT_SIZE := 15
const ROUND_POINTS := 40
## How far the cap of a stick goes from the middle when it leans all the way.
const LEAN := 9.0
const CAP_RADIUS := 11.0
## Of the ring around the mark of a stick that is pressed in.
const PRESS_RADIUS := 14.0
## Half the horizon of the tilt, and how far it goes for a joypad that stands upright. The two ticks
## beside it stand for level.
const HORIZON_HALF := 12.0
const HORIZON_FALL := 12.0
const LEVEL_TICK := 4.0
## Less than this is a trigger or a stick at rest.
const LEAST := 0.05

var _shape: int
var _fields: Array
var _mark: String
# Field -> how far; empty while nothing is heard, and then it is drawn plain.
var _values := {}
# Whether the body of the robot follows the tilt.
var _is_followed := false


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


## Whether the body of the robot follows the tilt: only the robot knows.
func show_followed(is_followed: bool) -> void:
	if is_followed != _is_followed:
		_is_followed = is_followed
		queue_redraw()


## The fields that are drawn as pressed or leaning. A tilt is always there, so it lights up only while the
## body of the robot follows it.
func lit() -> Array:
	if _shape == Shape.TILT:
		return _fields.slice(1) if _is_followed and _is_measured() else []
	return _fields.filter(func(field: String) -> bool: return absf(_of(field)) >= LEAST)


## Where the cap of the stick goes, on the screen: y of the joypad is away from the person, so up.
func lean() -> Vector2:
	return Vector2(_of(_fields[0]), -_of(_fields[1])).limit_length() if _shape == Shape.STICK else Vector2.ZERO


func _is_measured() -> bool:
	return _values.has_all(_fields) and _of(_fields[0]) > 0.0


## The two ends of the horizon on the screen, for a joypad seen from behind: its left side up is up on the
## left, and its far side down brings the whole line down. None while no tilt is measured: a level line would
## say that the joypad is held level.
func horizon() -> PackedVector2Array:
	if _shape != Shape.TILT or not _is_measured():
		return PackedVector2Array()
	var middle := Vector2(SIDE, SIDE) / 2 + Vector2(0, sin(_of(_fields[2])) * HORIZON_FALL)
	var along := Vector2.RIGHT.rotated(_of(_fields[1])) * HORIZON_HALF
	return PackedVector2Array([middle - along, middle + along])


func _of(field: String) -> float:
	return _values.get(field, 0.0)


## How much larger than in a row it is drawn. The coordinates below are those of a row.
func _zoom() -> float:
	return minf(size.x, size.y) / SIDE


static func font_size_at(zoom: float) -> int:
	return clampi(roundi(FONT_SIZE * zoom), LEAST_FONT_SIZE, MOST_FONT_SIZE)


func _line_width() -> float:
	return clampf(LINE_WIDTH * _zoom(), 1.25, LINE_WIDTH)


func _draw() -> void:
	var zoom := _zoom()
	draw_set_transform((size - Vector2(SIDE, SIDE) * zoom) / 2)
	var is_lit := not lit().is_empty()
	var line := Palette.BRIGHT if is_lit else Palette.MUTED
	var fill := Palette.BLUE if is_lit else Palette.BACKGROUND
	var extent := Controls.extent(_shape)
	match _shape:
		Shape.TRIANGLE, Shape.CIRCLE, Shape.CROSS, Shape.SQUARE:
			_round(18.0, fill, line)
			_draw_face(line)
		Shape.START:
			_body(extent, 9.0, fill, line)
			_polygon([Vector2(18, 17), Vector2(28, 22), Vector2(18, 27)], line)
		Shape.SELECT:
			_body(extent, 9.0, fill, line)
			draw_rect(Rect2(Vector2(17, 19) * zoom, Vector2(10, 6) * zoom), line)
		Shape.HOME:
			_round(18.0, fill, line)
			_round(6.0, line, line)
		Shape.SHOULDER:
			_body(extent, 6.0, fill, line)
			_write(line)
		Shape.TRIGGER:
			_body(extent, 10.0, Palette.BACKGROUND, line)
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
			_round(PRESS_RADIUS, fill, line)
			_write(line)
		Shape.TILT:
			_round(20.0, fill, line)
			for x: float in [2.0, SIDE - 2.0 - LEVEL_TICK]:
				draw_line(Vector2(x, SIDE / 2) * zoom, Vector2(x + LEVEL_TICK, SIDE / 2) * zoom, line, _line_width(), true)
			var ends := horizon()
			if not ends.is_empty():
				draw_line(ends[0] * zoom, ends[1] * zoom, line, _line_width() * 1.5, true)
				_round(2.0, line, line, (ends[0] + ends[1] - Vector2(SIDE, SIDE)) / 2)
		Shape.ARROWS:
			for i in 4:
				# The fields go round from up, clockwise.
				var way := Vector2.UP.rotated(i * PI / 2)
				var is_down: bool = _of(_fields[i]) >= LEAST
				var arm := Rect2(Vector2(22, 22) + way * 12.5 - Vector2(6.5, 6.5), Vector2(13, 13))
				_body(arm, 3.0, Palette.BLUE if is_down else Palette.BACKGROUND, Palette.BRIGHT if is_down else Palette.MUTED)
				_arrowhead(way, 16.0, 3.5, Palette.BRIGHT if is_down else Palette.MUTED)


func _draw_face(line: Color) -> void:
	var zoom := _zoom()
	var middle := Vector2(SIDE, SIDE) / 2 * zoom
	match _shape:
		Shape.TRIANGLE:
			var corners := PackedVector2Array()
			for i in 4:
				corners.append(middle + (Vector2(0, 1.5) + Vector2.UP.rotated(i * TAU / 3) * 9.5) * zoom)
			draw_polyline(corners, line, _line_width(), true)
		Shape.CIRCLE:
			draw_arc(middle, 8.0 * zoom, 0.0, TAU, ROUND_POINTS, line, _line_width(), true)
		Shape.CROSS:
			draw_line(middle - Vector2(7, 7) * zoom, middle + Vector2(7, 7) * zoom, line, _line_width(), true)
			draw_line(middle - Vector2(7, -7) * zoom, middle + Vector2(7, -7) * zoom, line, _line_width(), true)
		Shape.SQUARE:
			draw_rect(Rect2(middle - Vector2(7, 7) * zoom, Vector2(14, 14) * zoom), line, false, _line_width())


func _round(radius: float, fill: Color, line: Color, off := Vector2.ZERO) -> void:
	var middle := (Vector2(SIDE, SIDE) / 2 + off) * _zoom()
	draw_circle(middle, radius * _zoom(), fill, true, -1.0, true)
	draw_arc(middle, radius * _zoom(), 0.0, TAU, ROUND_POINTS, line, _line_width(), true)


func _body(place: Rect2, corner: float, fill: Color, line: Color) -> void:
	var box := StyleBoxFlat.new()
	box.bg_color = fill
	box.border_color = line
	box.set_border_width_all(roundi(_line_width()))
	box.set_corner_radius_all(roundi(corner * _zoom()))
	draw_style_box(box, Rect2(place.position * _zoom(), place.size * _zoom()))


func _polygon(corners: Array[Vector2], colour: Color) -> void:
	var points := PackedVector2Array()
	for corner in corners:
		points.append(corner * _zoom())
	draw_colored_polygon(points, colour)


func _arrowhead(way: Vector2, out: float, half: float, colour: Color) -> void:
	var tip := Vector2(SIDE, SIDE) / 2 + way * (out + half / 2)
	var across := way.orthogonal() * half
	_polygon([tip, tip - way * half + across, tip - way * half - across], colour)


func _write(colour: Color, off := Vector2.ZERO) -> void:
	var font_size := font_size_at(_zoom())
	var font := get_theme_font("font", "Heading")
	var side := SIDE * _zoom()
	var baseline := (side + font.get_ascent(font_size) - font.get_descent(font_size)) / 2
	draw_string(font, Vector2(0, baseline) + off * _zoom(), _mark, HORIZONTAL_ALIGNMENT_CENTER, side, font_size, colour)

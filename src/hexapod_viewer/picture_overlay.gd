extends Control
## What lies over the picture: the obstacles and the horizon. Everything is placed by
## PictureFit, so it stays on the picture whatever the panel does.

const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const PictureFit := preload("res://picture_fit.gd")

# The horizon in shares of the picture, as the mock-up draws it.
const PITCH_SHARE_PER_DEGREE := 0.015
const HORIZON_ENDS := [0.41, 0.08]
const HORIZON_DIP := 0.035
const MARK_SHARE := 0.03
const LINE_WIDTH := 2.0
const DASH := 6.0
const FONT_SIZE := 12
const LABEL_MARGIN := Vector2(4, 2)

var _picture := Vector2.ZERO
var _obstacles := {}
var _tilt: Variant = null


func _init() -> void:
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	clip_contents = true
	set_anchors_preset(Control.PRESET_FULL_RECT)
	resized.connect(queue_redraw)


func set_picture_size(picture: Vector2) -> void:
	if picture != _picture:
		_picture = picture
		queue_redraw()


## The data of a message about obstacles; empty for none.
func set_obstacles(data: Dictionary) -> void:
	if not (_obstacles.is_empty() and data.is_empty()):
		_obstacles = data
		queue_redraw()


## Roll and pitch in degrees, or null for no horizon.
func set_tilt(tilt: Variant) -> void:
	if tilt != _tilt:
		_tilt = tilt
		queue_redraw()


## Where each obstacle is drawn and how far it is, as [Rect2, metres]. An entry that is not
## whole is left out; lists of unequal length say nothing about which is whose.
static func boxes(data: Dictionary, on: Rect2) -> Array:
	var source := Vector2(JsonValues.number(data, "image_width"), JsonValues.number(data, "image_height"))
	var x := JsonValues.numbers(data, "x")
	var y := JsonValues.numbers(data, "y")
	var width := JsonValues.numbers(data, "width")
	var height := JsonValues.numbers(data, "height")
	var distance := JsonValues.numbers(data, "distance_m")
	var placed := []
	if not source.is_finite() or [y.size(), width.size(), height.size(), distance.size()] != [x.size(), x.size(), x.size(), x.size()]:
		return placed
	for i in x.size():
		var part := PictureFit.part(Rect2(x[i], y[i], width[i], height[i]), source, on)
		if part.is_finite() and part.has_area() and is_finite(distance[i]):
			placed.append([part, distance[i]])
	return placed


func _draw() -> void:
	var on := PictureFit.shown(size, _picture)
	if not on.has_area():
		return
	for box: Array in boxes(_obstacles, on):
		_draw_obstacle(box[0], Labels.METRES % box[1], on.end.x)
	if _tilt != null:
		_draw_horizon(on, _tilt)


func _draw_obstacle(box: Rect2, distance: String, right_edge: float) -> void:
	var corners: Array[Vector2] = [box.position, Vector2(box.end.x, box.position.y), box.end, Vector2(box.position.x, box.end.y)]
	for i in corners.size():
		draw_dashed_line(corners[i], corners[(i + 1) % corners.size()], Palette.ORANGE, LINE_WIDTH, DASH)
	var font := get_theme_font("font", "Reading")
	var extent := font.get_string_size(distance, HORIZONTAL_ALIGNMENT_LEFT, -1, FONT_SIZE) + LABEL_MARGIN * 2
	# A box can be narrower than its label.
	var corner := Vector2(minf(box.position.x, right_edge - extent.x), box.position.y)
	draw_rect(Rect2(corner, extent), Palette.SHADE)
	draw_string(font, corner + LABEL_MARGIN + Vector2(0, font.get_ascent(FONT_SIZE)), distance,
			HORIZONTAL_ALIGNMENT_LEFT, -1, FONT_SIZE, Palette.ORANGE)


func _draw_horizon(on: Rect2, tilt: Vector2) -> void:
	var middle := on.get_center()
	# The front up shows more sky, so the horizon goes down; the right side down turns it left.
	draw_set_transform(middle + Vector2(0, tilt.y * PITCH_SHARE_PER_DEGREE * on.size.y), -deg_to_rad(tilt.x))
	for side: float in [-1.0, 1.0]:
		draw_line(Vector2(side * HORIZON_ENDS[0] * on.size.x, 0), Vector2(side * HORIZON_ENDS[1] * on.size.x, 0),
				Palette.HORIZON, LINE_WIDTH, true)
		draw_line(Vector2(side * HORIZON_ENDS[1] * on.size.x, 0), Vector2(0, HORIZON_DIP * on.size.y),
				Palette.HORIZON, LINE_WIDTH, true)
	draw_set_transform(middle)
	var arm := MARK_SHARE * on.size.x
	draw_line(Vector2(-arm, 0), Vector2(arm, 0), Palette.BRIGHT, LINE_WIDTH)
	draw_line(Vector2(0, -arm / 2), Vector2(0, arm / 2), Palette.BRIGHT, LINE_WIDTH)
	draw_set_transform(Vector2.ZERO)

extends Control
## What lies over the picture: the depth, the obstacles and the horizon. Everything is placed by
## PictureFit, so it stays on the picture whatever the panel does.

const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const PictureFit := preload("res://picture_fit.gd")

# What the colour lens sees from top to bottom: 2 atan(480 / 2 / 381.8), from the height and
# the fy of /d455/color/camera_info, read from the D455 of this robot at 640x480 on
# 28 December 2026. Another size of picture can be cut from the sensor in another way.
const FIELD_OF_VIEW_DEGREES := 64.3
# The same of the lens of the infrared and the depth: 480 rows, fy 429.6, read from
# /d455/infra1/camera_info at 848x480 on the same day.
const INFRARED_FIELD_OF_VIEW_DEGREES := 58.4
# The shape of the line in shares of the picture, as the mock-up draws it.
const HORIZON_ENDS := [0.41, 0.08]
const HORIZON_DIP := 0.035
const MARK_SHARE := 0.03
const LINE_WIDTH := 2.0
const DASH := 6.0
const FONT_SIZE := 12
const LABEL_MARGIN := Vector2(4, 2)

var field_of_view := FIELD_OF_VIEW_DEGREES

var _picture := Vector2.ZERO
var _depth: Texture2D = null
var _depth_opacity := 1.0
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


## The depth is laid over the whole picture, whatever its own proportions, as the obstacles are,
## which were found in it. Null for none.
func set_depth(texture: Texture2D, opacity: float) -> void:
	if texture != _depth or opacity != _depth_opacity:
		_depth = texture
		_depth_opacity = opacity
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
	if _depth != null:
		draw_texture_rect(_depth, on, false, Color(1, 1, 1, _depth_opacity))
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


## Where the horizon lies on a picture shown at `on`, as the place and the turn of its middle,
## through a lens without distortion. The front up shows less ground, so it goes down; the
## right side down turns it to the left. It goes down across itself, not down the screen.
static func horizon(tilt: Vector2, on: Rect2, view_degrees := FIELD_OF_VIEW_DEGREES) -> Transform2D:
	var focal_length := on.size.y / 2 / tan(deg_to_rad(view_degrees) / 2)
	var turned := Transform2D(-deg_to_rad(tilt.x), on.get_center())
	return turned.translated_local(Vector2(0, focal_length * tan(deg_to_rad(tilt.y))))


func _draw_horizon(on: Rect2, tilt: Vector2) -> void:
	var middle := on.get_center()
	draw_set_transform_matrix(horizon(tilt, on, field_of_view))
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

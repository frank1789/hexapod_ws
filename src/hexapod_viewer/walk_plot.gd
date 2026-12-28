extends Control
## The way walked and the feet, seen from above with the robot in the middle.
##
## They are counted from the steps, in a frame that is joined to neither the camera nor the
## model, so they are drawn here and never over the picture.

# The engine spells it so. cspell:ignore colored
const AgedValue := preload("res://aged_value.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const WalkView := preload("res://walk_view.gd")

const FONT_SIZE := 11
const TEXT_MARGIN := 6.0
const FOOT_RADIUS := 4.0
const TRACK_WIDTH := 3.0
const BODY: Array[Vector2] = [Vector2(0.09, 0.0), Vector2(0.05, 0.05), Vector2(-0.08, 0.05), Vector2(-0.08, -0.05), Vector2(0.05, -0.05)]

var shows_path := true
var shows_feet := true

var _pose := AgedValue.new()
var _track := AgedValue.new()
var _drawn_pose := {}
var _drawn_track := PackedVector2Array()


func _init() -> void:
	clip_contents = true
	tooltip_text = Labels.WALK_TOOLTIP
	resized.connect(queue_redraw)


func take_gait(data: Dictionary, now_ms: int) -> void:
	_pose.take(WalkView.pose_of(data), now_ms)


func take_track(data: Dictionary, now_ms: int) -> void:
	_track.take(WalkView.track_of(data), now_ms)


func has_feet(now_ms: int) -> bool:
	var pose: Variant = _pose.fresh(now_ms)
	return pose != null and not pose.is_empty()


func has_path(now_ms: int) -> bool:
	return has_feet(now_ms) and _track.fresh(now_ms) != null


## The name of the gait, or an empty text.
func gait(now_ms: int) -> String:
	return _pose.fresh(now_ms)["gait"] if has_feet(now_ms) else ""


func refresh(now_ms: int) -> void:
	var pose: Dictionary = _pose.fresh(now_ms) if has_feet(now_ms) else {}
	var track: PackedVector2Array = _track.fresh(now_ms) if has_path(now_ms) else PackedVector2Array()
	if pose != _drawn_pose or track != _drawn_track:
		_drawn_pose = pose
		_drawn_track = track
		queue_redraw()


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Palette.BACKGROUND)
	var font := get_theme_font("font", "Reading")
	if _drawn_pose.is_empty():
		draw_string(font, Vector2(0, size.y / 2), Labels.NOT_AVAILABLE, HORIZONTAL_ALIGNMENT_CENTER, size.x, FONT_SIZE, Palette.MUTED)
		return
	var base: Vector2 = _drawn_pose["base"]
	var middle := size / 2
	var reach := WalkView.reach(_drawn_track if shows_path else PackedVector2Array(), base)
	var scale := minf(size.x, size.y) / 2 / reach
	var step := WalkView.grid_step(reach)
	_draw_grid(base, middle, scale, step)
	if shows_path and _drawn_track.size() > 1:
		var line := PackedVector2Array()
		for point in _drawn_track:
			line.append(WalkView.to_plot(point, base, middle, scale))
		draw_polyline(line, Palette.TEAL, TRACK_WIDTH, true)
	var body := PackedVector2Array()
	for corner in BODY:
		body.append(WalkView.to_plot(base + corner.rotated(_drawn_pose["yaw"]), base, middle, scale))
	draw_colored_polygon(body, Palette.LINE)
	body.append(body[0])
	draw_polyline(body, Palette.MUTED, 1.0, true)
	if shows_feet:
		for i: int in _drawn_pose["feet"].size():
			var foot := WalkView.to_plot(_drawn_pose["feet"][i], base, middle, scale)
			draw_circle(foot, FOOT_RADIUS, Palette.BLUE if _drawn_pose["lifted"][i] else Palette.BRIGHT, true, -1, true)
	draw_string(font, Vector2(TEXT_MARGIN, TEXT_MARGIN + font.get_ascent(FONT_SIZE)),
			Labels.WALK_NOTE % (Labels.METRES % step), HORIZONTAL_ALIGNMENT_LEFT, -1, FONT_SIZE, Palette.MUTED)
	if shows_feet:
		draw_string(font, Vector2(TEXT_MARGIN, size.y - TEXT_MARGIN), Labels.WALK_IN_THE_AIR, HORIZONTAL_ALIGNMENT_LEFT, -1, FONT_SIZE, Palette.MUTED)


func _draw_grid(base: Vector2, middle: Vector2, scale: float, step: float) -> void:
	# The lines stay on the ground, so that they pass by when the robot walks.
	var reach := Vector2(middle.y, middle.x) / scale
	for ahead in range(ceili((base.x - reach.x) / step), floori((base.x + reach.x) / step) + 1):
		var y := WalkView.to_plot(Vector2(ahead * step, 0), base, middle, scale).y
		draw_line(Vector2(0, y), Vector2(size.x, y), Palette.GRID)
	for left in range(ceili((base.y - reach.y) / step), floori((base.y + reach.y) / step) + 1):
		var x := WalkView.to_plot(Vector2(0, left * step), base, middle, scale).x
		draw_line(Vector2(x, 0), Vector2(x, size.y), Palette.GRID)

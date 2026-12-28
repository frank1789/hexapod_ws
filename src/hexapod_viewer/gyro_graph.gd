extends Control
## The angular velocity on the three axes over the last seconds.

const Palette := preload("res://palette.gd")
const TimeWindow := preload("res://time_window.gd")

const WINDOW_MS := 10000
# Three times the rate the gateway sends at, for one that is set to send more.
const CAPACITY := 450
# Two samples further apart than this have silence between them, which is no line.
const GAP_MS := 500
const LINE_WIDTH := 1.6
const SCALES: Array[float] = [10.0, 50.0, 100.0, 250.0, 500.0, 1000.0, 2000.0]
const COLOURS: Array[Color] = [Palette.BLUE, Palette.ORANGE, Palette.BRIGHT]
# The third is dashed, so that the three are not told apart by colour alone.
const DASHED_AXIS := 2

## What the top edge stands for, in degrees a second.
var scale_dps := SCALES[0]

var _samples := TimeWindow.new(WINDOW_MS, CAPACITY)
var _now_ms := 0
var _line := PackedVector2Array()


func _init() -> void:
	clip_contents = true
	resized.connect(queue_redraw)


func add(degrees_per_second: Vector3, now_ms: int) -> void:
	_samples.add(degrees_per_second, now_ms)


func size_of_window() -> int:
	return _samples.size()


## The line moves on with the time, as long as there is one.
func refresh(now_ms: int) -> void:
	if _samples.size() == 0:
		return
	_now_ms = now_ms
	_samples.trim(now_ms)
	var largest := 0.0
	for i in _samples.size():
		var value := _samples.value_at(i).abs()
		largest = maxf(largest, value[value.max_axis_index()])
	scale_dps = scale_for(largest)
	queue_redraw()


static func scale_for(largest: float) -> float:
	for scale in SCALES:
		if largest <= scale:
			return scale
	return SCALES[-1]


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Palette.BACKGROUND)
	draw_line(Vector2(0, size.y / 2), Vector2(size.x, size.y / 2), Palette.LINE)
	for axis in COLOURS.size():
		# Pairs of points, so that a gap is possible. The array keeps its memory.
		_line.clear()
		for i in range(1, _samples.size()):
			if _samples.time_at(i) - _samples.time_at(i - 1) > GAP_MS or (axis == DASHED_AXIS and i % 2 == 0):
				continue
			_line.append(_point(i - 1, axis))
			_line.append(_point(i, axis))
		if not _line.is_empty():
			draw_multiline(_line, COLOURS[axis], LINE_WIDTH)


func _point(index: int, axis: int) -> Vector2:
	return Vector2(
			size.x * (1.0 - float(_now_ms - _samples.time_at(index)) / WINDOW_MS),
			size.y / 2 * (1.0 - _samples.value_at(index)[axis] / scale_dps))

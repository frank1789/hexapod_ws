extends RefCounted
## The numbers behind the plot of the walk: what of gait/state and dashboard/track can be
## drawn, and how much ground the plot has to show.

const JsonValues := preload("res://json_values.gd")

const FEET := 6
## As foot_ground_tolerance_m of the dashboard node: up to here a foot stands.
const GROUND_TOLERANCE_M := 0.002
## The robot with its feet out, and some ground around it.
const SMALLEST_REACH_M := 0.3
const MARGIN := 1.1
## The squares of the grid, and how many of them the reach may hold.
const GRID_STEPS_M: Array[float] = [0.1, 0.5, 1.0, 5.0, 10.0, 50.0]
const MOST_SQUARES := 5.0


## {base: Vector2, yaw: float, feet: [Vector2 on the ground], lifted: [bool], gait: String},
## in the metres of the ground; empty when a part of it is missing.
static func pose_of(data: Dictionary) -> Dictionary:
	var base := Vector2(JsonValues.number(data, "base_x"), JsonValues.number(data, "base_y"))
	var yaw := JsonValues.number(data, "base_yaw")
	var x := JsonValues.numbers(data, "foot_x")
	var y := JsonValues.numbers(data, "foot_y")
	var z := JsonValues.numbers(data, "foot_z")
	if not base.is_finite() or not is_finite(yaw) or x.size() != FEET or y.size() != FEET or z.size() != FEET:
		return {}
	var feet: Array[Vector2] = []
	var lifted: Array[bool] = []
	for i in FEET:
		var foot := base + Vector2(x[i], y[i]).rotated(yaw)
		if not foot.is_finite() or not is_finite(z[i]):
			return {}
		feet.append(foot)
		lifted.append(z[i] > GROUND_TOLERANCE_M)
	var gait: Variant = data.get("gait")
	return {"base": base, "yaw": yaw, "feet": feet, "lifted": lifted, "gait": gait if typeof(gait) == TYPE_STRING else ""}


## The way walked, in the metres of the ground; empty when the lists do not match.
static func track_of(data: Dictionary) -> PackedVector2Array:
	var x := JsonValues.numbers(data, "x")
	var y := JsonValues.numbers(data, "y")
	var track := PackedVector2Array()
	if x.size() != y.size():
		return track
	for i in x.size():
		var point := Vector2(x[i], y[i])
		if point.is_finite():
			track.append(point)
	return track


## How far from the base the plot has to reach to hold the whole track.
static func reach(track: PackedVector2Array, base: Vector2) -> float:
	var furthest := 0.0
	for point in track:
		furthest = maxf(furthest, point.distance_to(base))
	return maxf(furthest * MARGIN, SMALLEST_REACH_M)


static func grid_step(reach_m: float) -> float:
	for step in GRID_STEPS_M:
		if reach_m <= step * MOST_SQUARES:
			return step
	return GRID_STEPS_M[-1]


## From the metres of the ground, x ahead and y to the left, to the plot, where ahead is up.
static func to_plot(point: Vector2, base: Vector2, middle: Vector2, pixels_per_m: float) -> Vector2:
	var seen := point - base
	return middle + Vector2(-seen.y, -seen.x) * pixels_per_m

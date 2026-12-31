extends RefCounted
## Where the walk has the robot: the base on the ground, the body over it, and the feet, all from
## one message of gait/state. Counted from the steps, neither a plan nor a measurement.
##
## The walk has x ahead, y left and z up, the engine y up: (x, y, z) there is (x, z, -y) here.

const JsonValues := preload("res://json_values.gd")
const RobotModel := preload("res://robot_model.gd")
const WalkView := preload("res://walk_view.gd")

## The point the body turns about, in the model at rest: this far below the hips, as Body.pivot_z in
## legs.lua of hexapod_model has it. A test holds the two together.
const PIVOT_BELOW_HIPS_M := 0.008005
const PIVOT := RobotModel.HIPS + Vector3.DOWN * PIVOT_BELOW_HIPS_M

## At the origin, looking ahead, the body at its rest.
const HOME := {"base": Vector2.ZERO, "yaw": 0.0, "ahead": 0.0, "left": 0.0, "up": 0.0, "roll": 0.0, "pitch": 0.0, "twist": 0.0}
const BODY := {"ahead": "body_x", "left": "body_y", "up": "body_z", "roll": "body_roll", "pitch": "body_pitch", "twist": "body_yaw"}
## A place may have its whole body here instead, as a Transform3D: one that was worked out from the
## angles of the legs, see body_fit.gd.
const WORKED_OUT := "worked_out"


## HOME with the numbers of a message, and with `feet`, seen from the base and with their height above
## the ground, `lifted` and `walking`. Empty when a part of the walk is missing. A robot from before the
## moves of the body does not say them, and its body is at rest.
static func of(data: Dictionary) -> Dictionary:
	var pose := WalkView.pose_of(data)
	if pose.is_empty():
		return {}
	var place := {"base": pose["base"], "yaw": pose["yaw"], "lifted": pose["lifted"]}
	for move: String in BODY:
		var value := JsonValues.number(data, BODY[move])
		place[move] = value if is_finite(value) else 0.0
	var x := JsonValues.numbers(data, "foot_x")
	var y := JsonValues.numbers(data, "foot_y")
	var z := JsonValues.numbers(data, "foot_z")
	var feet := PackedVector3Array()
	for i in WalkView.FEET:
		feet.append(Vector3(x[i], z[i], -y[i]))
	place["feet"] = feet
	place["walking"] = typeof(data.get("walking")) == TYPE_BOOL and data["walking"]
	return place


## The base on the ground, in the scene.
static func ground(place: Dictionary) -> Transform3D:
	var base: Vector2 = place["base"]
	return Transform3D(Basis(Vector3.UP, place["yaw"]), Vector3(base.x, 0.0, -base.y))


## The body over the base, for the model as it was exported. The order is that of WalkPoseSolver of
## hexapod_model: roll, then yaw, then pitch, each about an axis that stays put, and then the way it is moved.
static func body(place: Dictionary) -> Transform3D:
	if place.has(WORKED_OUT):
		return place[WORKED_OUT]
	var turned := Basis(Vector3.FORWARD, place["pitch"]) * Basis(Vector3.UP, place["twist"]) * Basis(Vector3.RIGHT, place["roll"])
	var moved := Vector3(place["ahead"], place["up"], -place["left"])
	return Transform3D(turned, PIVOT + moved - turned * PIVOT)


## Between two places, `share` of the way from the first.
static func between(from: Dictionary, to: Dictionary, share: float) -> Dictionary:
	var place := to.duplicate()
	place["base"] = (from["base"] as Vector2).lerp(to["base"], share)
	place["yaw"] = lerp_angle(from["yaw"], to["yaw"], share)
	for move: String in BODY:
		place[move] = lerpf(from[move], to[move], share)
	if from.has(WORKED_OUT) or to.has(WORKED_OUT):
		place[WORKED_OUT] = body(from).interpolate_with(body(to), share)
	if from.has("feet") and to.has("feet"):
		var feet := PackedVector3Array()
		for i in WalkView.FEET:
			feet.append(from["feet"][i].lerp(to["feet"][i], share))
		place["feet"] = feet
	return place


## The same place with the body of another.
static func with_body_of(place: Dictionary, other: Dictionary) -> Dictionary:
	var changed := place.duplicate()
	for move: String in BODY:
		changed[move] = other[move]
	changed.erase(WORKED_OUT)
	if other.has(WORKED_OUT):
		changed[WORKED_OUT] = other[WORKED_OUT]
	return changed


## The same place with a body that was worked out.
static func with_worked_out(place: Dictionary, body_over_feet: Transform3D) -> Dictionary:
	var changed := place.duplicate()
	changed[WORKED_OUT] = body_over_feet
	return changed


## Where the feet are, in the space of the model: there one that stands is not at height 0.
static func stands(place: Dictionary) -> PackedVector3Array:
	return Transform3D(Basis.IDENTITY, RobotModel.STANDING_FOOT_HEIGHT * Vector3.UP) * (place["feet"] as PackedVector3Array)


static func is_far(from: Dictionary, to: Dictionary, metres: float, radians: float) -> bool:
	return (from["base"] as Vector2).distance_to(to["base"]) > metres or absf(angle_difference(from["yaw"], to["yaw"])) > radians

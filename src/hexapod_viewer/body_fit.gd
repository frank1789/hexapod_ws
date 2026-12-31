extends RefCounted
## Works out how a body stands over feet that stay where they are, from the feet as the angles of the
## legs have them, seen from the body. That is a rigid move with the least squares left between the feet
## and the places where they stand. Nothing measures it.
##
## A foot that was lifted or put elsewhere does not fit and is left out. With five or six feet there is
## one answer. With four or three there are nearly always more, because a body that tips puts lifted feet
## on the ground too. What tells them apart is that no foot is under the ground, and that the body
## does not leap: the feet that stood go on standing for as long as they fit. Where that does not do, there
## is no answer.

const RobotModel := preload("res://robot_model.gd")

## How far a foot may be from its place and still stand there. The poses of the rig of 31 December 2026
## that moved the body alone fit within 0.4 mm, and the gateway rounds a place to 1 mm.
const FIT_M := 0.002
## How near a foot that did not stand has to come to stand again. Less, or it would change with every pose.
const JOIN_M := 0.001
## All six fit as well as this when the body alone moves. A foot that begins to lift already tips the body
## that fits best, and one half tipped is as near to the wrong answer as to the right one.
const SURE_M := 0.0005
## How far a foot that does not stand may seem to be under the ground.
const UNDER_M := 0.004
## A foot that went less than this from the body did not move: angles come in hundredths of a degree.
const UNMOVED_M := 0.0002
## The furthest any foot may go with the body when other feet, fewer than five, are taken to stand.
const LEAP_M := 0.01
const FEET := 6
const ALL := (1 << FEET) - 1
const LEAST_FEET := 3
## So many need no other proof.
const ENOUGH_FEET := FEET - 1
## Each turns the body by what is still missing, and what then remains goes with its cube.
const ROUNDS := 2
# The arms are about this long: in metres the determinant would be too small to be told from none.
const ARM_M := 0.1
const LEAST_DETERMINANT := 1e-3

# How many feet are left out -> which stay, each a number with a bit for every foot.
static var _choices := _all_choices()

# Which feet stood last, 0 for none.
var _kept := 0
# The last body that was sure, or null, and the feet it had then.
var _sure: Variant = null
var _sure_feet := PackedVector3Array()


static func _all_choices() -> Array[PackedInt32Array]:
	var choices: Array[PackedInt32Array] = []
	for left_out in FEET - LEAST_FEET + 1:
		choices.append(PackedInt32Array())
	for kept in range(ALL, 0, -1):
		var left_out := FEET - count_of(kept)
		if left_out < choices.size():
			choices[left_out].append(kept)
	return choices


static func count_of(kept: int) -> int:
	var count := 0
	for i in FEET:
		count += (kept >> i) & 1
	return count


## The body is known from elsewhere, and stands on all its feet: from the walk.
func trust(body: Transform3D, feet: PackedVector3Array) -> void:
	_kept = ALL
	_sure = body
	_sure_feet = feet


## Nothing is known any more.
func forget() -> void:
	_kept = 0
	_sure = null


## The body for the next feet: {"body": Transform3D, "kept": a bit for each foot that stands}. Empty when
## nobody can tell.
func find(feet: PackedVector3Array, stands: PackedVector3Array) -> Dictionary:
	var found := _find(feet, stands)
	_kept = found.get("kept", 0)
	if found.get("is_sure", true) and not found.is_empty():
		_sure = found["body"]
		_sure_feet = feet
	return found


func _find(feet: PackedVector3Array, stands: PackedVector3Array) -> Dictionary:
	var from: Transform3D = Transform3D.IDENTITY if _sure == null else _sure
	var on_all := _on(ALL, feet, stands, from, FIT_M if _kept in [0, ALL] else JOIN_M)
	if not on_all.is_empty() and on_all["off"] <= SURE_M:
		return on_all
	# A body that did not move is the simplest answer, whichever feet did.
	var still := {} if _sure == null else _with_the_near(from, feet, stands)
	still["is_sure"] = false
	if still.has("body") and _holds_the_body(still, stands):
		# One that stood is not said to have lifted at the first millimetre.
		for i in FEET:
			if (_kept >> i) & 1 and (from * feet[i]).distance_to(stands[i]) < FIT_M:
				still["kept"] |= 1 << i
		return still
	if not on_all.is_empty() and not (still.has("body") and still["off"] < on_all["off"] / 2.0):
		on_all["is_sure"] = not still.has("body") and on_all["off"] < JOIN_M
		return on_all
	# On two feet that did not move a body can only tip, and then a third foot that is lifted looks as one
	# that stands.
	if _sure != null and _unmoved(feet) >= 2:
		return {}
	if _kept not in [0, ALL]:
		var on_same := _on(_kept, feet, stands, from, FIT_M)
		if not on_same.is_empty() and _holds_the_body(on_same, stands):
			return _with_more(on_same, feet, stands)
	var on_five := _on_five(feet, stands, from)
	if not on_five.is_empty() or _sure == null:
		on_five["is_sure"] = on_five.get("off", 0.0) < JOIN_M
		return on_five if on_five.has("body") else {}
	return _nearest(feet, stands, from)


## How many feet are where they were, seen from the body, when it was last sure.
func _unmoved(feet: PackedVector3Array) -> int:
	var count := 0
	for i in FEET:
		count += int(feet[i].distance_to(_sure_feet[i]) < UNMOVED_M)
	return count


## The feet that stand under this body as it is, or empty when they are too few or one is under the ground.
static func _with_the_near(body: Transform3D, feet: PackedVector3Array, stands: PackedVector3Array) -> Dictionary:
	var kept := 0
	for i in FEET:
		if (body * feet[i]).distance_to(stands[i]) < JOIN_M:
			kept |= 1 << i
	if count_of(kept) < LEAST_FEET or _is_under(body, kept, feet, stands):
		return {}
	return {"body": body, "kept": kept, "off": worst(feet, stands, kept, body)}


## Whether a foot that does not stand would be under the ground. With five that stand it may: they agree
## only where they stand, and in the rig there is no ground.
static func _is_under(body: Transform3D, kept: int, feet: PackedVector3Array, stands: PackedVector3Array) -> bool:
	if count_of(kept) >= ENOUGH_FEET:
		return false
	for i in FEET:
		if not (kept >> i) & 1 and (body * feet[i]).y < stands[i].y - UNDER_M:
			return true
	return false


## The body on these feet alone, or empty when they do not fit or could not stand so.
static func _on(kept: int, feet: PackedVector3Array, stands: PackedVector3Array, from: Transform3D, fit_m: float) -> Dictionary:
	var body := over(feet, stands, kept, from)
	var off := worst(feet, stands, kept, body)
	if off > fit_m or _is_under(body, kept, feet, stands):
		return {}
	return {"body": body, "kept": kept, "off": off}


## The same with the feet that came back to their places.
static func _with_more(found: Dictionary, feet: PackedVector3Array, stands: PackedVector3Array) -> Dictionary:
	var near := _with_the_near(found["body"], feet, stands)
	if near.is_empty() or near["kept"] == found["kept"]:
		return found
	var more := _on(near["kept"] | found["kept"], feet, stands, found["body"], FIT_M)
	return found if more.is_empty() else more


static func _on_five(feet: PackedVector3Array, stands: PackedVector3Array, from: Transform3D) -> Dictionary:
	var best := {}
	for kept in _choices[1]:
		var found := _on(kept, feet, stands, from, FIT_M)
		if not found.is_empty() and (best.is_empty() or found["off"] < best["off"]):
			best = found
	return best


## Of all the ways to stand on four feet or three, the one that moves the robot least from `from`.
## More feet are no better: two that stand and two that are lifted fit a body that tips.
static func _nearest(feet: PackedVector3Array, stands: PackedVector3Array, from: Transform3D) -> Dictionary:
	var best := {}
	var least := LEAP_M
	for left_out in range(2, _choices.size()):
		for kept in _choices[left_out]:
			var found := _on(kept, feet, stands, from, FIT_M)
			if found.is_empty():
				continue
			var way := _way(feet, from, found["body"])
			if way < least:
				least = way
				best = found
	if best.is_empty():
		return {}
	best = _with_more(best, feet, stands)
	return best if _holds_the_body(best, stands) else {}


## Whether the hips are over the feet that stand. Three on one side would not carry the robot, and are so
## nearly in one line that they say little about its lean.
static func _holds_the_body(found: Dictionary, stands: PackedVector3Array) -> bool:
	if count_of(found["kept"]) > LEAST_FEET:
		return true
	var hips: Vector3 = found["body"] * RobotModel.HIPS
	var corners := PackedVector2Array()
	for i in FEET:
		if (found["kept"] >> i) & 1:
			corners.append(Vector2(stands[i].x, stands[i].z))
	return Geometry2D.is_point_in_polygon(Vector2(hips.x, hips.z), corners)


## The body that brings the feet of `kept` as near to their places as it can, searched from `body` on.
static func over(feet: PackedVector3Array, stands: PackedVector3Array, kept: int, body: Transform3D) -> Transform3D:
	var middle := Vector3.ZERO
	var target := Vector3.ZERO
	var count := 0
	for i in FEET:
		if (kept >> i) & 1:
			middle += feet[i]
			target += stands[i]
			count += 1
	middle /= count
	target /= count
	var turned := body.basis
	for _round in ROUNDS:
		var torque := Vector3.ZERO
		# The three columns of the inertia of the feet about their middle.
		var x := Vector3.ZERO
		var y := Vector3.ZERO
		var z := Vector3.ZERO
		for i in FEET:
			if (kept >> i) & 1:
				var arm := turned * (feet[i] - middle) / ARM_M
				var square := arm.length_squared()
				torque += arm.cross((stands[i] - target) / ARM_M)
				x += Vector3(square, 0.0, 0.0) - arm * arm.x
				y += Vector3(0.0, square, 0.0) - arm * arm.y
				z += Vector3(0.0, 0.0, square) - arm * arm.z
		var inertia := Basis(x, y, z)
		# Feet in one line leave the body free to turn about it.
		if inertia.determinant() < LEAST_DETERMINANT:
			break
		var missing := inertia.inverse() * torque
		if not missing.is_zero_approx():
			turned = Basis(missing.normalized(), missing.length()) * turned
	turned = turned.orthonormalized()
	return Transform3D(turned, target - turned * middle)


## How far the worst foot of `kept` is from its place.
static func worst(feet: PackedVector3Array, stands: PackedVector3Array, kept: int, body: Transform3D) -> float:
	var most := 0.0
	for i in FEET:
		if (kept >> i) & 1:
			most = maxf(most, (body * feet[i]).distance_squared_to(stands[i]))
	return sqrt(most)


## The furthest that any foot goes from one body to the other.
static func _way(feet: PackedVector3Array, from: Transform3D, to: Transform3D) -> float:
	var most := 0.0
	for foot in feet:
		most = maxf(most, (from * foot).distance_squared_to(to * foot))
	return sqrt(most)

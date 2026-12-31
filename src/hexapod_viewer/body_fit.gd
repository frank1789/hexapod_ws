extends RefCounted
## Works out how a body stands over feet that stay where they are, from the feet as the angles of the
## legs have them, seen from the body. That is a rigid move with the least squares left between the feet
## and the places where they stand. Nothing measures it.
##
## A foot that was lifted or put elsewhere does not fit and is left out, as long as three agree.

## How far a foot may be from its place and still stand there. The poses of the rig of 31 December 2026
## that moved the body alone fit within 0.4 mm, and the gateway rounds a place to 1 mm. One foot alone
## is found once it is 3 to 5 mm away, and until then moves the body by less than this.
const FIT_M := 0.002
const FEET := 6
const ALL := (1 << FEET) - 1
const LEAST_FEET := 3
## Each turns the body by what is still missing, and what then remains goes with its cube.
const ROUNDS := 2
# The arms are about this long: in metres the determinant would be too small to be told from none.
const ARM_M := 0.1
const LEAST_DETERMINANT := 1e-3

# How many feet are left out -> which stay, each a number with a bit for every foot.
static var _choices := _all_choices()


static func _all_choices() -> Array[PackedInt32Array]:
	var choices: Array[PackedInt32Array] = []
	for left_out in FEET - LEAST_FEET + 1:
		choices.append(PackedInt32Array())
	for kept in range(ALL, 0, -1):
		var left_out := 0
		for i in FEET:
			left_out += 1 - ((kept >> i) & 1)
		if left_out < choices.size():
			choices[left_out].append(kept)
	return choices


## The body for which as many feet as possible stand: {"body": Transform3D, "kept": a bit for each foot
## that stands}. Empty when fewer than three agree. `before` is where the body was.
##
## Four feet can often be chosen in more than one way, and three nearly always, because a tilted body
## puts any three on the ground. Then it is the choice that moves the robot least from `before`.
static func find(feet: PackedVector3Array, stands: PackedVector3Array, before: Transform3D) -> Dictionary:
	for left_out in _choices.size():
		var best := {}
		var least := INF
		for kept in _choices[left_out]:
			var body := over(feet, stands, kept, before)
			var off := worst(feet, stands, kept, body)
			if off > FIT_M:
				continue
			var cost := off if left_out < 2 else _way(feet, before, body)
			if cost < least:
				least = cost
				best = {"body": body, "kept": kept}
		if not best.is_empty():
			return best
	return {}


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


static func _way(feet: PackedVector3Array, from: Transform3D, to: Transform3D) -> float:
	var sum := 0.0
	for foot in feet:
		sum += (from * foot).distance_squared_to(to * foot)
	return sum

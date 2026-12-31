extends "res://test/suite.gd"
## With poses of Maya the body of the 3D robot moves and the feet that stand do not. maya_recorded.jsonl
## is what the robot heard on 31 December 2026 while the body, and then single feet, were moved in the
## rig, taken from its log and put as the gateway sends it. The walk stood still, its own body leaning.
## The log has the places of the feet to 0.1 mm, and the gateway sends them to 1 mm: see ROUNDED.

const BodyFit := preload("res://body_fit.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const Labels := preload("res://labels.gd")
const RobotModel := preload("res://robot_model.gd")
const RobotMotion := preload("res://robot_motion.gd")
const RobotPanel := preload("res://robot_panel.gd")
const ServoActivation := preload("res://servo_activation.gd")
const WalkPlace := preload("res://walk_place.gd")

const MAYA := "res://test/maya_recorded.jsonl"
const WALK := "res://test/walk_recorded.jsonl"
const GAIT_MS := 66
## The same places as the gateway sends them.
const ROUNDED := {"foot_x": [0.139, 0.0, -0.139, 0.139, 0.0, -0.139], "foot_y": [0.139, 0.172, 0.139, -0.139, -0.172, -0.139]}
const NOW_MS := 5000
## Of a foot that stands, from its place.
const MOST_OFF_M := 0.002
## Of a foot in the pictures of a walk, as test_robot_motion.gd allows.
const MOST_SLIDE_M := 0.004
const PICTURE_MS := 16
## The spans of the recording: from, to, and the foot that was moved alone, if any.
const TILTED := [70, 17132]
const FRONT_LEFT := [50000, 58682]
const SHIFTED := [70764, 88000]
const MID_LEFT := [88000, 96248]
## The first pose of the walk in it, which has the leaning body of the walk.
const FROM_WALK_MS := 17132


# Path -> its messages: reading them takes longer than the tests.
static var _read := {}


static func _messages(path: String) -> Array:
	if _read.has(path):
		return _read[path]
	var messages := []
	for line in FileAccess.get_file_as_string(path).split("\n", false):
		messages.append(JSON.parse_string(line))
	_read[path] = messages
	return messages


## Plays a part of the recording as it arrives, and gives what was made of every pose:
## {at_ms, degrees, place}. Each pose once.
static func _steps(from_ms: int, to_ms: int, gait := {}) -> Array[Dictionary]:
	var motion := RobotMotion.new()
	var degrees := {}
	var heard := {}
	var steps: Array[Dictionary] = []
	for message: Dictionary in _messages(MAYA):
		var at_ms := int(message["at_ms"])
		if at_ms > to_ms:
			break
		heard[message["topic"]] = message["data"]
		if message["topic"] != "joints":
			continue
		degrees = _degrees_of(message["data"])
		motion.take_motion(heard["motion"], at_ms)
		motion.take_source(heard["pose_source"], at_ms)
		motion.take_gait(heard["gait"].merged(gait, true), at_ms)
		motion.step(degrees, at_ms)
		if at_ms >= from_ms:
			steps.append({"at_ms": at_ms, "degrees": degrees, "place": motion._frames.back()["place"]})
	return steps


static func _degrees_of(joints: Dictionary) -> Dictionary:
	var degrees := {}
	for i in joints["name"].size():
		degrees[joints["name"][i]] = float(joints["position"][i])
	return degrees


## How far each foot is drawn from where the walk has it.
static func _off(degrees: Dictionary, place: Dictionary, body: Transform3D) -> PackedFloat64Array:
	var stands := WalkPlace.stands(place)
	var off := PackedFloat64Array()
	for i in 6:
		off.append((body * RobotModel.foot_of(ServoActivation.LEGS[i], degrees)).distance_to(stands[i]))
	return off


static func _largest(values: PackedFloat64Array) -> float:
	var sorted := values.duplicate()
	sorted.sort()
	return sorted[-1]


## Roll about ahead and pitch about left, in degrees, of a body that hardly turns to the side.
static func _roll_and_pitch(body: Transform3D) -> Vector2:
	var up := body.basis.inverse() * Vector3.UP
	return Vector2(rad_to_deg(atan2(-up.z, up.y)), rad_to_deg(atan2(-up.x, up.y)))


## Further than any body leans, from a body at rest, and all at once.
func test_a_large_turn_is_found() -> void:
	var stands := PackedVector3Array()
	for leg in ServoActivation.LEGS:
		stands.append(RobotModel.foot_of(leg, _pose_at(40000)))
	for axis: Vector3 in [Vector3.RIGHT, Vector3.UP, Vector3.BACK, Vector3(1, -1, 1).normalized()]:
		for kept: int in [BodyFit.ALL, 0b010101]:
			var body := Transform3D(Basis(axis, 0.6), Vector3(0.05, -0.04, 0.03))
			var feet := body.affine_inverse() * stands
			var found := BodyFit.over(feet, stands, kept, Transform3D.IDENTITY)
			var off := BodyFit.worst(feet, stands, BodyFit.ALL, found)
			check(off < 0.0003, "about %s: %.3f mm" % [axis, off * 1000])


## Such feet cannot come from the robot, but from a message they can.
func test_feet_in_one_line_or_in_one_place_give_no_body() -> void:
	for step: Vector3 in [Vector3.ZERO, Vector3(0.05, 0.0, 0.0)]:
		var feet := PackedVector3Array()
		var stands := PackedVector3Array()
		for i in 6:
			feet.append(step * i)
			stands.append(WalkPlace.stands(WalkPlace.of(_gait()))[i])
		check(BodyFit.new().find(feet, stands).is_empty(), "feet %s apart" % step)
		check(BodyFit.over(feet, stands, BodyFit.ALL, Transform3D.IDENTITY).basis == Basis.IDENTITY, "nor is one turned")


## Two feet turned about the line through the middle ones: either these are lifted, or the body tips and
## the other two are. Both fit, and the wrong one better, because one place is half a millimetre off.
func test_of_two_bodies_that_fit_the_nearer_one_is_taken() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	for lifted: Array in [[0, 3, 0.15], [2, 5, -0.15]]:
		var feet := stands.duplicate()
		for i in 2:
			feet[lifted[i]] = stands[1] + (stands[lifted[i]] - stands[1]).rotated(Vector3.BACK, lifted[2])
		var other: int = 2 - lifted[0]
		feet[other] += Vector3(0.0005, 0.0, 0.0)
		var before := Transform3D(Basis.IDENTITY, Vector3(0.002, 0.001, 0.0))
		var fit := BodyFit.new()
		fit.trust(before, before.affine_inverse() * stands)
		var found := fit.find(feet, stands)
		check(not found.is_empty() and found["kept"] == BodyFit.ALL - (1 << lifted[0]) - (1 << lifted[1]), "%s lifted: %s" % [lifted, found])


func test_two_feet_that_stand_are_too_few() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	var feet := stands.duplicate()
	for i: int in [0, 2, 3, 4]:
		feet[i] += [Vector3(0.04, 0, 0), Vector3.ZERO, Vector3(0, 0, 0.07), Vector3(-0.1, 0, 0), Vector3(0, 0, -0.055)][i]
	check(_trusting(stands).find(feet, stands).is_empty(), "two")
	feet[3] = stands[3]
	check_equal(_trusting(stands).find(feet, stands).get("kept"), 0b101010, "three are enough")
	check(BodyFit.new().find(feet, stands).is_empty(), "but not when nobody knows where the body was")
	feet[0] = stands[0]
	feet[3] += Vector3(0.05, 0, 0)
	feet[5] += Vector3(0.05, 0.02, 0)
	feet[2] = stands[2]
	feet[4] = stands[4] + Vector3(0, 0.03, 0)
	check(_trusting(stands).find(feet, stands).is_empty(), "nor when they are all on one side")


## A fit that knows a body at rest over these places.
static func _trusting(stands: PackedVector3Array) -> BodyFit:
	var fit := BodyFit.new()
	fit.trust(Transform3D.IDENTITY, stands)
	return fit


## The furthest any point where a foot stands goes from one body to the other.
static func _way(stands: PackedVector3Array, from: Transform3D, to: Transform3D) -> float:
	var most := 0.0
	for stand in stands:
		most = maxf(most, (to * (from.affine_inverse() * stand)).distance_to(stand))
	return most


## Straight up, which leaves nothing beside the places to tell the feet by, from slow to all at once.
func test_feet_lifted_straight_up_leave_the_body_where_it_is() -> void:
	var leaning := Transform3D(Basis(Vector3(1, 0, 1).normalized(), 0.2), Vector3(0.01, 0.02, -0.03))
	for rounded: Dictionary in [{}, ROUNDED]:
		var stands := WalkPlace.stands(WalkPlace.of(_gait(rounded)))
		var true_stands := WalkPlace.stands(WalkPlace.of(_gait()))
		for body: Transform3D in [Transform3D.IDENTITY, leaning]:
			for legs: Array in [[0], [4], [0, 3], [2, 5], [0, 1], [4, 5], [1, 4], [0, 5], [0, 2, 4], [1, 3, 5]]:
				for step: float in [0.0005, 0.001, 0.002, 0.004, 0.04]:
					var fit := BodyFit.new()
					var first: Transform3D = fit.find(body.affine_inverse() * true_stands, stands)["body"]
					var most := 0.0
					var found := {}
					# Up, held there, and down again.
					var n := roundi(0.04 / step)
					for i in 2 * n + 5:
						var up := step * clampi(mini(i + 1, 2 * n + 4 - i), 0, n)
						found = fit.find(body.affine_inverse() * _lifted_up(true_stands, legs, up), stands)
						if found.is_empty():
							break
						most = maxf(most, _way(stands, first, found["body"]))
						if up == step * n and BodyFit.count_of(found["kept"]) != 6 - legs.size():
							found = {}
							break
					check(not found.is_empty(), "%s by %.4f: the others stand" % [legs, step])
					check(most < 0.0015, "%s by %.4f: the body went %.1f mm" % [legs, step, most * 1000])
					check_equal(found.get("kept"), BodyFit.ALL, "%s by %.4f: down again" % [legs, step])


static func _lifted_up(stands: PackedVector3Array, legs: Array, up: float) -> PackedVector3Array:
	var feet := stands.duplicate()
	for leg: int in legs:
		feet[leg].y += up
	return feet


## The other three are nearly in one line, and could not carry the robot: a body that rolls looks the same.
func test_with_all_feet_of_one_side_up_there_is_no_body() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	for legs: Array in [[0, 1, 2], [3, 4, 5]]:
		for step: float in [0.0005, 0.002, 0.004, 0.04]:
			var fit := _trusting(stands)
			var found := {}
			var most := 0.0
			for i in roundi(0.04 / step):
				found = fit.find(_lifted_up(stands, legs, step * (i + 1)), stands)
				most = maxf(most, _way(stands, Transform3D.IDENTITY, found.get("body", Transform3D.IDENTITY)))
			check(found.is_empty(), "%s by %.4f" % [legs, step])
			check(most < 0.02, "%s by %.4f: it rolls %.1f mm before that" % [legs, step, most * 1000])


## Four feet up by different heights: the two that are left carry nothing, and a third that is up seems to.
func test_four_feet_lifted_unevenly_do_not_tip_the_body() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	var random := RandomNumberGenerator.new()
	random.seed = 4
	var most := 0.0
	var bodies := 0
	for run in 100:
		var up := PackedFloat64Array()
		for leg in 6:
			up.append(random.randf_range(0.02, 0.05))
		up[run % 6] = 0.0
		up[(run % 6 + 1 + run % 5) % 6] = 0.0
		var fit := _trusting(stands)
		var found := {}
		for i in 60:
			var feet := stands.duplicate()
			for leg in 6:
				feet[leg].y += up[leg] * minf(1.0, (i + 1) / 50.0)
			found = fit.find(feet, stands)
			if not found.is_empty():
				most = maxf(most, rad_to_deg(found["body"].basis.get_rotation_quaternion().get_angle()))
		bodies += int(not found.is_empty())
	print("test_maya_poses: four feet lifted unevenly, the body leans %.1f degrees at most in passing, %d of 100 keep one" % [most, bodies])
	check(most < 5.0 and bodies == 0, "%.1f degrees, %d bodies" % [most, bodies])


## Feet go up while the body moves on, and stay up: slowly and fast. Two on one side look like a body that
## rolls: there it can be wrong in passing, by up to 3 cm. In the end it is right, or there is none.
func test_the_body_can_move_while_feet_lift() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait(ROUNDED)))
	var most := 0.0
	var most_of_a_side := 0.0
	for legs: Array in [[0], [0, 3], [2, 5], [0, 1], [4, 5], [1, 4], [0, 5], [0, 2, 4], [1, 3, 5]]:
		for step: float in [0.001, 0.002, 0.004, 0.005, 0.007, 0.04]:
			for speed: float in [0.3, 1.0, 2.0]:
				var fit := BodyFit.new()
				var found := {}
				var end := 0.0
				for i in 60:
					var on := mini(i, 40) * speed
					var body := Transform3D(Basis(Vector3.BACK, 0.003 * on), Vector3(0.0012, 0.0004, 0.0008) * on)
					var up := clampf(step * (i - 5), 0.0, 0.04)
					found = fit.find(body.affine_inverse() * _lifted_up(stands, legs, up), stands)
					end = _way(stands, body, found["body"]) if not found.is_empty() else 0.0
					if legs in [[0, 1], [4, 5]]:
						most_of_a_side = maxf(most_of_a_side, end)
					else:
						most = maxf(most, end)
				if legs not in [[0, 1], [4, 5]] and speed <= 1.0:
					check(not found.is_empty(), "%s by %.3f, speed %.1f: no body" % [legs, step, speed])
				check(end < 0.0015, "%s by %.3f, speed %.1f: %.1f mm off in the end" % [legs, step, speed, end * 1000])
	print("test_maya_poses: feet lift while the body moves, %.1f mm off at most in passing, two of one side %.1f" % [most * 1000, most_of_a_side * 1000])
	check(most < 0.009 and most_of_a_side < 0.035, "%.1f and %.1f mm" % [most * 1000, most_of_a_side * 1000])


## In one message the body goes a little and feet leave the ground: no foot is where it was. Lifted that
## little, they fit a body that tips as well: below 8 mm it may be off by what they were lifted.
func test_feet_that_lift_while_the_body_moves() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	for legs: Array in [[0, 3], [2, 5], [0, 5], [2, 3], [1, 4], [0, 2, 4], [1, 3, 5]]:
		for way: Vector3 in [Vector3(0.003, 0, 0), Vector3(-0.003, 0, 0), Vector3(0, 0, 0.003), Vector3(0.002, 0.001, -0.002)]:
			for up: float in [0.005, 0.006, 0.008, 0.012, 0.04]:
				var body := Transform3D(Basis.IDENTITY, way)
				var found := _trusting(stands).find(body.affine_inverse() * _lifted_up(stands, legs, up), stands)
				var off := _way(stands, body, found.get("body", Transform3D(Basis.IDENTITY, Vector3.ONE)))
				check(off < (0.001 if up >= 0.008 else up + 0.001), "%s by %.3f, the body by %s: %.1f mm off" % [legs, up, way, off * 1000])


## Three feet come down as the other three go up, and the body moves: those that stood would be under the ground.
func test_three_feet_take_over_from_the_other_three() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	for legs: Array in [[0, 2, 4], [1, 3, 5]]:
		var fit := _trusting(stands)
		fit.find(_lifted_up(stands, legs, 0.04), stands)
		var others := range(6).filter(func(leg: int) -> bool: return leg not in legs)
		var body := Transform3D(Basis.IDENTITY, Vector3(0.003, 0.0, 0.002))
		var found := fit.find(body.affine_inverse() * _lifted_up(stands, others, 0.04), stands)
		check(not found.is_empty() and _way(stands, body, found["body"]) < 0.001, "%s come down: %s" % [legs, found])


## Three centimetres from one message to the next: over feet that stood it is the body that went. With other
## feet than before nobody can tell.
func test_a_leap_of_the_body() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	var body := Transform3D(Basis.IDENTITY, Vector3(0.03, 0.0, 0.0))
	for legs: Array in [[0, 3], [0, 2, 4]]:
		var feet := body.affine_inverse() * _lifted_up(stands, legs, 0.04)
		check(_trusting(stands).find(feet, stands).is_empty(), "%s lifted in the leap" % [legs])
		var fit := _trusting(stands)
		fit.find(_lifted_up(stands, legs, 0.04), stands)
		var found := fit.find(feet, stands)
		check(not found.is_empty() and _way(stands, body, found["body"]) < 0.001, "%s lifted before: %s" % [legs, found])


## Up and down by a hair, about where it stops to count as one that stands.
func test_a_foot_that_trembles_does_not_change_what_is_said() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	for middle: float in [0.0008, 0.001, 0.0015, 0.002]:
		for legs: Array in [[0], [0, 2, 4]]:
			var fit := _trusting(stands)
			var said := {}
			var changes := 0
			var last := 0
			for i in 40:
				var found := fit.find(_lifted_up(stands, legs, middle + (0.0002 if i % 2 == 0 else -0.0002)), stands)
				var count := BodyFit.count_of(found.get("kept", 0))
				said[count] = true
				changes += int(i > 0 and count != last)
				last = count
			check(changes <= 1, "%s at %.1f mm: %d changes, %s" % [legs, middle * 1000, changes, said.keys()])


## The feet put 30 mm ahead one after the other, the body still. The places on the ground are those of the
## walk, which does not step: so it ends 30 mm further back over the same places.
func test_steps_made_by_hand() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	var fit := _trusting(stands)
	var feet := stands.duplicate()
	var said := []
	for leg: int in [0, 4, 2, 3, 1, 5]:
		feet[leg].x += 0.03
		var found := fit.find(feet, stands)
		said.append([BodyFit.count_of(found.get("kept", 0)), roundi(found["body"].origin.x * 1000) if not found.is_empty() else 0])
	check_equal(said, [[5, 0], [4, 0], [3, 0], [0, 0], [5, -30], [6, -30]], "feet that stand, and mm the body went")


## A pose of Maya that is held while the joypad lets the walk go, and stops it again.
func test_the_robot_stays_while_a_walk_goes_on_under_a_still_pose() -> void:
	var motion := RobotMotion.new()
	var degrees := _pose_at(TILTED[0])
	var first := _go_on(motion, "maya", true, degrees, NOW_MS)
	var at: Vector2 = first["base"]
	for i in range(1, 40):
		var walks := i < 25
		var moved := {"walking": walks, "base_x": at.x + 0.003 * mini(i, 24), "foot_z": [0.02 if walks else 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]}
		var place := _go_on(motion, "maya", true, degrees, NOW_MS + GAIT_MS * i, moved)
		check(WalkPlace.body(place).is_equal_approx(WalkPlace.body(first)), "at %d the same legs have the same body" % i)
		if walks:
			check_equal(place["base"], at, "at %d it stays" % i)
			check(motion.is_held() == (i > 3), "at %d that is said" % i)
	check(absf(motion._frames.back()["place"]["base"].x - at.x - 0.072) < 0.0001, "the walk stands, and it is put there")
	check(not motion.is_held(), "and nothing is said any more")


## With the angles of real legs, through all of it.
func test_three_real_legs_lifted() -> void:
	var rest := _pose_at(TILTED[0])
	for legs: Array in [[0, 2, 4], [1, 3, 5]]:
		var motion := _armed("maya", NOW_MS)
		var first := WalkPlace.body(_go_on(motion, "maya", true, rest, NOW_MS + GAIT_MS, ROUNDED))
		var degrees := rest.duplicate()
		for i in range(1, 21):
			for leg: int in legs:
				var name := ServoActivation.LEGS[leg]
				_reach(degrees, name, first.affine_inverse() * (first * RobotModel.foot_of(name, rest) + Vector3.UP * 0.002 * i))
			var place := _go_on(motion, "maya", true, degrees.duplicate(), NOW_MS + GAIT_MS * (i + 1), ROUNDED)
			var way := _way(WalkPlace.stands(place), first, WalkPlace.body(place))
			check(place.has(WalkPlace.WORKED_OUT) and way < 0.0015, "%s, %d mm up: %.1f mm" % [legs, 2 * i, way * 1000])
		check_equal(motion.placed_by(), 3, "%s" % [legs])


## What was known of the body when three feet lift in one message: from the walk itself, from a walk that Maya
## followed, or nothing.
func test_three_feet_need_a_body_that_was_known() -> void:
	var pose := _pose_at(FROM_WALK_MS)
	var lifted := _lifted(pose, [0, 2, 4], 20.0)
	var later_ms := NOW_MS + RobotMotion.HISTORY_MS + 2 * GAIT_MS
	var motion := _armed("walk", NOW_MS)
	_go_on(motion, "walk", true, pose, NOW_MS + GAIT_MS)
	check(_go_on(motion, "maya", true, lifted, NOW_MS + 2 * GAIT_MS).has(WalkPlace.WORKED_OUT), "after the walk")
	motion = RobotMotion.new()
	_go_on(motion, "maya", true, pose, NOW_MS, {"walking": true})
	check(_go_on(motion, "maya", true, lifted, later_ms).has(WalkPlace.WORKED_OUT), "after a walk that was followed")
	_go_on(motion, "maya", true, {}, later_ms + GAIT_MS)
	check(not _go_on(motion, "maya", true, lifted, later_ms + 2 * GAIT_MS).has(WalkPlace.WORKED_OUT), "after no pose at all")


## Turn the three joints of a leg until its foot is there.
static func _reach(degrees: Dictionary, leg: String, goal: Vector3) -> void:
	for turn in 6:
		var foot := RobotModel.foot_of(leg, degrees)
		var ways: Array[Vector3] = []
		for part in ServoActivation.PARTS:
			var other := degrees.duplicate()
			other[RobotModel.joint_of(leg, part)] += 0.05
			ways.append((RobotModel.foot_of(leg, other) - foot) * 2000.0)
		var missing := Basis(ways[0], ways[1], ways[2]).inverse() * ((goal - foot) * 100.0)
		for part in 3:
			degrees[RobotModel.joint_of(leg, ServoActivation.PARTS[part])] += missing[part]


## What the live gateway sends.
func test_the_recorded_poses_stand_on_rounded_places_too() -> void:
	for span: Array in [TILTED, FRONT_LEFT, SHIFTED, MID_LEFT]:
		var most := 0.0
		for step in _steps(span[0], span[1], ROUNDED):
			var off := _off(step["degrees"], step["place"], WalkPlace.body(step["place"]))
			off.sort()
			check(step["place"].has(WalkPlace.WORKED_OUT), "a body at %d" % step["at_ms"])
			most = maxf(most, off[4])
		print("test_maya_poses: rounded places, %s: %.2f mm at most but for one foot" % [span, most * 1000])
		check(most < MOST_OFF_M, "%.2f mm" % (most * 1000))


func test_the_feet_stand_while_the_body_leans_and_shifts() -> void:
	for span: Array in [["leaning", TILTED], ["shifting", SHIFTED]]:
		var most := 0.0
		var before := 0.0
		var box := AABB()
		var turns := Rect2()
		var steps := _steps(span[1][0], span[1][1])
		check(steps.size() >= 16, "%s: %d poses" % [span[0], steps.size()])
		for i in steps.size():
			var place: Dictionary = steps[i]["place"]
			check(place.has(WalkPlace.WORKED_OUT), "%s: a body at %d" % [span[0], steps[i]["at_ms"]])
			var body := WalkPlace.body(place)
			most = maxf(most, _largest(_off(steps[i]["degrees"], place, body)))
			before = maxf(before, _largest(_off(steps[i]["degrees"], place, Transform3D.IDENTITY)))
			var hips := body * RobotModel.HIPS - RobotModel.HIPS
			var turned := _roll_and_pitch(body)
			box = AABB(hips, Vector3.ZERO) if i == 0 else box.expand(hips)
			turns = Rect2(turned, Vector2.ZERO) if i == 0 else turns.expand(turned)
		print("test_maya_poses: %s, %d poses: a foot is %.2f mm off at most, %.1f mm with a body at rest; hips %s to %s mm, roll and pitch %s to %s"
				% [span[0], steps.size(), most * 1000, before * 1000, box.position * 1000, box.end * 1000, turns.position, turns.end])
		check(most < MOST_OFF_M, "%s: a foot that stands is %.2f mm off" % [span[0], most * 1000])
		if span[1] == TILTED:
			check(absf(turns.end.x - 10.0) < 0.1 and absf(turns.position.x + 8.4) < 0.1, "rolled from +10 to -8.4: %s" % turns)
			check(absf(turns.position.y + 10.0) < 0.2 and absf(turns.end.y + 10.0) < 0.1, "pitched by -10: %s" % turns)
		else:
			# x ahead, y up, and z to the right.
			check(absf(box.position.x + 0.0905) < 0.001 and absf(box.end.x - 0.0398) < 0.001, "ahead: %s" % box)
			check(absf(box.position.y + 0.0431) < 0.001 and absf(box.end.y - 0.0155) < 0.001, "up: %s" % box)
			check(absf(box.position.z + 0.0158) < 0.001 and absf(box.end.z - 0.0151) < 0.001, "to the side: %s" % box)


func test_a_foot_that_is_moved_alone_moves_alone() -> void:
	for span: Array in [[0, FRONT_LEFT, 0.12], [1, MID_LEFT, 0.05]]:
		var steps := _steps(span[1][0], span[1][1])
		var furthest := 0.0
		var first: Dictionary = steps.filter(func(s: Dictionary) -> bool: return s["at_ms"] > span[1][0] + 200)[0]
		for step in steps:
			var place: Dictionary = step["place"]
			var body := WalkPlace.body(place)
			var off := _off(step["degrees"], place, body)
			furthest = maxf(furthest, off[span[0]])
			off[span[0]] = 0.0
			check(place.has(WalkPlace.WORKED_OUT) and _largest(off) < MOST_OFF_M, "at %d the others are %s off" % [step["at_ms"], off])
			if step["at_ms"] > first["at_ms"] and step["at_ms"] < span[1][1] - 1000:
				var way := body.origin.distance_to(WalkPlace.body(first["place"]).origin)
				check(way < 0.001, "at %d the body went %.2f mm" % [step["at_ms"], way * 1000])
		check(furthest > span[2], "foot %d went %.0f mm" % [span[0], furthest * 1000])


## Every change between Maya and the walk is in it, and what the angles do there is a leap of the legs.
func test_no_pose_of_the_recording_slides_more_than_one_foot() -> void:
	var steps := _steps(70, 99000)
	check(steps.size() > 100, "%d poses" % steps.size())
	for step in steps:
		var slid := 0
		for off in _off(step["degrees"], step["place"], WalkPlace.body(step["place"])):
			slid += int(off > MOST_OFF_M)
		check(slid <= 1, "%d feet at %d" % [slid, step["at_ms"]])


## A motion that heard the walk of the recording and is armed.
func _armed(source: String, now_ms: int) -> RobotMotion:
	var motion := RobotMotion.new()
	_go_on(motion, source, true, {}, now_ms)
	return motion


## One more message of everything, and the place that comes of it.
func _go_on(motion: RobotMotion, source: String, is_armed: bool, degrees: Dictionary, now_ms: int, gait := {}) -> Dictionary:
	motion.take_motion({"enabled": is_armed}, now_ms)
	motion.take_source({"text": source}, now_ms)
	motion.take_gait(_gait(gait), now_ms)
	motion.step(degrees, now_ms)
	return motion._frames.back()["place"]


static func _gait(changes := {}) -> Dictionary:
	for message: Dictionary in _messages(MAYA):
		if message["topic"] == "gait":
			return message["data"].merged(changes, true)
	return {}


static func _pose_at(from_ms: int) -> Dictionary:
	for message: Dictionary in _messages(MAYA):
		if message["topic"] == "joints" and message["at_ms"] >= from_ms:
			return _degrees_of(message["data"])
	return {}


## The same legs, however the word of their source and of the arm comes: before them or after.
func test_the_body_does_not_jump_when_the_source_changes() -> void:
	for pose: Array in [["Maya", _pose_at(TILTED[0])], ["the walk", _pose_at(FROM_WALK_MS)]]:
		var motion := _armed("walk", NOW_MS)
		var now_ms := NOW_MS + GAIT_MS
		var first := WalkPlace.body(_go_on(motion, "walk", true, pose[1], now_ms))
		check(_roll_and_pitch(first).length() > 5.0, "a body that leans")
		for word: Array in [["maya", true], ["maya", true], ["walk", true], ["none", true], ["maya", true], ["maya", false], ["walk", false], ["maya", false], ["maya", true]]:
			now_ms += GAIT_MS
			var body := WalkPlace.body(_go_on(motion, word[0], word[1], pose[1], now_ms))
			for leg in ServoActivation.LEGS:
				var foot := RobotModel.foot_of(leg, pose[1])
				check((body * foot).distance_to(first * foot) < MOST_OFF_M, "the pose of %s, %s: %s" % [pose[0], word, leg])


func test_a_window_opened_after_the_stop_shows_the_body_of_maya() -> void:
	var motion := RobotMotion.new()
	var degrees := _pose_at(SHIFTED[0] + 5000)
	var place := _go_on(motion, "maya", false, degrees, NOW_MS)
	check(place.has(WalkPlace.WORKED_OUT) and _largest(_off(degrees, place, WalkPlace.body(place))) < MOST_OFF_M, "it stands")


## Feet lifted by turning their femurs, a little more every time, or at once. The gateway gives the places
## in whole millimetres, so the feet that stand are not quite there, and others can seem to fit better.
func test_with_two_or_three_feet_moved_the_others_stand() -> void:
	var furthest := 0.0
	var last := 0.0
	for rest: Dictionary in [_pose_at(40000), _pose_at(TILTED[0])]:
		for legs: Array in [[0, 3], [0, 1], [2, 5], [1, 4], [0, 5], [0, 2, 4], [1, 3, 5]]:
			for turns: Array in [range(1, 21), [20]]:
				var motion := _armed("maya", NOW_MS)
				var first := WalkPlace.body(_go_on(motion, "maya", true, rest, NOW_MS + GAIT_MS, ROUNDED))
				var i := 1
				for turn: int in turns:
					i += 1
					var place := _go_on(motion, "maya", true, _lifted(rest, legs, turn), NOW_MS + GAIT_MS * i, ROUNDED)
					check(place.has(WalkPlace.WORKED_OUT), "%s by %d degrees: no body" % [legs, turn])
					var body := WalkPlace.body(place)
					var way := 0.0
					for leg in ServoActivation.LEGS:
						var foot := RobotModel.foot_of(leg, rest)
						way = maxf(way, (body * foot).distance_to(first * foot))
					check(way < 2.0 * MOST_OFF_M, "%s by %d degrees: the body went %.1f mm" % [legs, turn, way * 1000])
					furthest = maxf(furthest, way)
					last = maxf(last, way if turn == 20 else 0.0)
	print("test_maya_poses: two or three feet lifted, the body goes %.2f mm at most, %.2f in the end" % [furthest * 1000, last * 1000])


static func _lifted(rest: Dictionary, legs: Array, degrees: float) -> Dictionary:
	var pose := rest.duplicate()
	for leg: int in legs:
		pose[RobotModel.joint_of(ServoActivation.LEGS[leg], "femur")] -= degrees
	return pose


## What cannot be worked out is drawn as before, and the line says that feet can slide.
func test_a_body_that_cannot_be_worked_out_is_level_and_is_not_claimed() -> void:
	var panel := RobotPanel.new()
	var leaning := _pose_at(TILTED[0])
	var apart := _pose_at(40000)
	for leg in ServoActivation.LEGS.size() - 2:
		apart[RobotModel.joint_of(ServoActivation.LEGS[leg], "femur")] -= 5.0 + 9.0 * leg
		apart[RobotModel.joint_of(ServoActivation.LEGS[leg], "coxa")] += 14.0 - 9.0 * leg
	var now_ms := NOW_MS
	for pose: Array in [["fits", leaning, 6], ["one is up", _lifted(leaning, [1], 20.0), 5], ["two feet stand", apart, 0], ["fits again", leaning, 6]]:
		now_ms += GAIT_MS
		panel.take_motion({"enabled": true}, now_ms)
		panel.take_source({"text": "maya"}, now_ms)
		panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		panel.take_joints({"name": pose[1].keys(), "position": pose[1].values()}, now_ms)
		panel.take_gait(_gait(), now_ms)
		panel.refresh(now_ms)
		var body := WalkPlace.body(panel._motion._frames.back()["place"])
		check_equal(body.is_equal_approx(Transform3D.IDENTITY), pose[2] == 0, "%s: at rest" % pose[0])
		check_equal(panel.shown()["place"]["said"], Labels.PLACE_WORKED_OUT % pose[2] if pose[2] > 0 else Labels.PLACE_WITH_MAYA, pose[0])
	panel.free()


## The line for legs that stand still under a walk is one of its own: nobody stopped that robot.
func test_the_panel_says_that_the_walk_goes_on_without_the_legs() -> void:
	var panel := RobotPanel.new()
	var degrees := _pose_at(TILTED[0])
	var at_x: float = _gait()["base_x"]
	for i in 11:
		var now_ms := NOW_MS + GAIT_MS * i
		panel.take_motion({"enabled": true}, now_ms)
		panel.take_source({"text": "maya"}, now_ms)
		panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		panel.take_joints({"name": degrees.keys(), "position": degrees.values()}, now_ms)
		panel.take_gait(_gait({"walking": i > 0, "base_x": at_x + 0.003 * i}), now_ms)
		panel.refresh(now_ms)
	check_equal(panel.shown()["place"]["said"], Labels.PLACE_HELD, "the walk is 30 mm ahead")
	panel.free()


func test_without_a_walk_or_without_angles_there_is_no_body() -> void:
	var motion := RobotMotion.new()
	motion.take_motion({"enabled": true}, NOW_MS)
	motion.take_source({"text": "maya"}, NOW_MS)
	motion.step(_pose_at(TILTED[0]), NOW_MS)
	check(not motion.is_body_worked_out(), "no walk was heard")
	check(_go_on(motion, "maya", true, _pose_at(TILTED[0]), NOW_MS + GAIT_MS).has(WalkPlace.WORKED_OUT), "now there is one")
	var silent_ms := NOW_MS + GAIT_MS + RobotMotion.SILENCE_MS
	motion.step(_pose_at(TILTED[0]), silent_ms)
	check(motion.is_body_worked_out(), "the walk is silent, and the legs are the same")
	motion.step(_pose_at(SHIFTED[0]), silent_ms + GAIT_MS)
	check(not motion.is_body_worked_out(), "other legs, and nobody says where their feet stand")
	check(_go_on(motion, "maya", true, _pose_at(TILTED[0]), silent_ms + 2 * GAIT_MS).has(WalkPlace.WORKED_OUT), "it speaks again")
	check(not _go_on(motion, "maya", true, {}, silent_ms + 3 * GAIT_MS).has(WalkPlace.WORKED_OUT), "no angles")


## The recorded walk, told to come from Maya: her rig follows the steps of the walk.
func test_the_feet_stand_while_maya_follows_a_walk() -> void:
	var motion := RobotMotion.new()
	var messages := _messages(WALK)
	var degrees := {}
	var next := 0
	var now_ms := 0
	var most := 0.0
	var stood := 0
	var steps := 0
	while next < messages.size():
		now_ms += PICTURE_MS
		while next < messages.size() and messages[next]["at_ms"] <= now_ms:
			var data: Dictionary = messages[next]["data"]
			match messages[next]["topic"]:
				"joints":
					degrees = _degrees_of(data)
				"motion":
					motion.take_motion(data, now_ms)
					motion.take_source({"text": "maya"}, now_ms)
				"gait":
					motion.take_gait(data, now_ms)
					motion.step(degrees, now_ms)
					steps += int(data["walking"])
					check(motion.is_body_worked_out() or now_ms < 100, "no body at %d" % now_ms)
			next += 1
		var frame := motion.frame(now_ms)
		if frame.is_empty() or frame["degrees"].is_empty() or not frame["place"].has("feet"):
			continue
		var place: Dictionary = frame["place"]
		var off := _off(frame["degrees"], place, WalkPlace.body(place))
		for i in 6:
			if not place["lifted"][i] and place["feet"][i].y < 0.0005:
				most = maxf(most, off[i])
				stood += 1
	print("test_maya_poses: a walk followed by Maya, a foot that stands is %.2f mm off at most" % (most * 1000))
	check(steps > 50 and stood > 1000, "it walked")
	check(most < MOST_SLIDE_M, "%.2f mm" % (most * 1000))


func test_legs_that_do_not_walk_get_no_body_from_a_walk_that_does() -> void:
	var motion := RobotMotion.new()
	var fitted := 0
	var walked := 0
	var since_ms := -1
	for message: Dictionary in _messages(WALK):
		if message["topic"] != "gait":
			continue
		var at_ms := int(message["at_ms"])
		motion.take_motion({"enabled": true}, at_ms)
		motion.take_source({"text": "maya"}, at_ms)
		motion.take_gait(message["data"], at_ms)
		# They move a little all the time: legs that are quite still keep the body they have.
		var degrees := _pose_at(40000)
		degrees["L_mid_coxa_jnt"] += 0.1 if (at_ms / GAIT_MS) % 2 == 0 else 0.0
		motion.step(degrees, at_ms)
		if not message["data"]["walking"]:
			since_ms = -1
			continue
		since_ms = at_ms if since_ms < 0 else since_ms
		# Until then the walk that stood is still among the moments.
		if at_ms - since_ms > RobotMotion.HISTORY_MS + GAIT_MS:
			walked += 1
			fitted += int(motion.is_body_worked_out())
	print("test_maya_poses: legs that stand still, a body for %d of %d moments of a walk" % [fitted, walked])
	check(walked > 50 and fitted == 0, "%d of %d" % [fitted, walked])

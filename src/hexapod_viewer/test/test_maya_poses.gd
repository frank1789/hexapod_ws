extends "res://test/suite.gd"
## With poses of Maya the body of the 3D robot moves and the feet that stand do not. maya_recorded.jsonl
## is what the robot heard on 31 December 2026 while the body, and then single feet, were moved in the
## rig, taken from its log and put as the gateway sends it. The walk stood still, its own body leaning.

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
static func _steps(from_ms: int, to_ms: int) -> Array[Dictionary]:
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
		motion.take_gait(heard["gait"], at_ms)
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
		check(BodyFit.find(feet, stands, Transform3D.IDENTITY).is_empty(), "feet %s apart" % step)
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
		var found := BodyFit.find(feet, stands, before)
		check(not found.is_empty() and found["kept"] == BodyFit.ALL - (1 << lifted[0]) - (1 << lifted[1]), "%s lifted: %s" % [lifted, found])


func test_two_feet_that_stand_are_too_few() -> void:
	var stands := WalkPlace.stands(WalkPlace.of(_gait()))
	var feet := stands.duplicate()
	for i in 4:
		feet[i] += [Vector3(0.04, 0, 0), Vector3(0, 0, 0.07), Vector3(-0.1, 0, 0), Vector3(0, 0, -0.055)][i]
	check(BodyFit.find(feet, stands, Transform3D.IDENTITY).is_empty(), "%s" % BodyFit.find(feet, stands, Transform3D.IDENTITY))
	feet[3] = stands[3]
	check_equal(BodyFit.find(feet, stands, Transform3D.IDENTITY).get("kept"), 0b111000, "three are enough")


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
	var rounded := {"foot_x": [0.139, 0.0, -0.139, 0.139, 0.0, -0.139], "foot_y": [0.139, 0.172, 0.139, -0.139, -0.172, -0.139]}
	var furthest := 0.0
	var last := 0.0
	for rest: Dictionary in [_pose_at(40000), _pose_at(TILTED[0])]:
		for legs: Array in [[0, 3], [0, 1], [2, 5], [1, 4], [0, 5], [0, 2, 4], [1, 3, 5]]:
			for turns: Array in [range(1, 21), [20]]:
				var motion := _armed("maya", NOW_MS)
				var first := WalkPlace.body(_go_on(motion, "maya", true, rest, NOW_MS + GAIT_MS, rounded))
				var i := 1
				for turn: int in turns:
					i += 1
					var place := _go_on(motion, "maya", true, _lifted(rest, legs, turn), NOW_MS + GAIT_MS * i, rounded)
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
	for pose: Array in [["fits", leaning, true], ["two feet stand", apart, false], ["fits again", leaning, true]]:
		now_ms += GAIT_MS
		panel.take_motion({"enabled": true}, now_ms)
		panel.take_source({"text": "maya"}, now_ms)
		panel.take_status({"joint_command_age_s": 0.0}, now_ms)
		panel.take_joints({"name": pose[1].keys(), "position": pose[1].values()}, now_ms)
		panel.take_gait(_gait(), now_ms)
		panel.refresh(now_ms)
		var body := WalkPlace.body(panel._motion._frames.back()["place"])
		check_equal(body.is_equal_approx(Transform3D.IDENTITY), not pose[2], "%s: at rest" % pose[0])
		check_equal(panel.shown()["place"]["said"], Labels.PLACE_WORKED_OUT if pose[2] else Labels.PLACE_WITH_MAYA, pose[0])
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
		motion.step(_pose_at(40000), at_ms)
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

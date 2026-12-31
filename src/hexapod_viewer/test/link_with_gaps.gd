extends RefCounted
## Plays a recording as a link with gaps would bring it, and measures the feet of the robot that is drawn.
##
## What is true is read from the whole recording: every place on the ground where a foot stood. A foot
## that is drawn as one that stands has to be on one of these, and stay there. So a robot that goes to a
## later moment all at once passes, and one that glides there does not.

const RobotModel := preload("res://robot_model.gd")
const RobotPanel := preload("res://robot_panel.gd")
const ServoActivation := preload("res://servo_activation.gd")
const WalkPlace := preload("res://walk_place.gd")
const WalkView := preload("res://walk_view.gd")

const POSES: Array[String] = ["gait", "joints"]
const EVERYTHING: Array[String] = ["gait", "joints", "motion", "pose_source"]
## As a phone draws; the messages come half as often.
const PICTURE_MS := 33
## As main.gd refreshes the panels.
const REFRESH_MS := 100
## A foot is on the ground up to here: the gateway rounds to 1 mm.
const GROUND_M := 0.0005
## Two places of one foot nearer than this are the same one, told apart by the rounding alone.
const SAME_PLACE_M := 0.006

# Path -> its messages: reading them takes longer than drawing them.
static var _read := {}


static func recorded(path: String) -> Array:
	if not _read.has(path):
		var messages := []
		for line in FileAccess.get_file_as_string(path).split("\n", false):
			messages.append(JSON.parse_string(line))
		_read[path] = messages
	return _read[path]


## The same messages with a gap of `gap_ms` in these topics, from `first_ms` on and again every
## `every_ms`. What falls into one is lost, or with `is_late` comes all at once when it ends.
static func cut(messages: Array, topics: Array[String], gap_ms: int, first_ms: int, every_ms: int, is_late := false) -> Array:
	var left := []
	var held := []
	for message: Dictionary in messages:
		var since := int(message["at_ms"]) - first_ms
		var is_in_gap: bool = since >= 0 and since % every_ms < gap_ms
		while not held.is_empty() and (not is_in_gap or held[0]["at_ms"] <= message["at_ms"]):
			left.append(held.pop_front())
		if not is_in_gap or message["topic"] not in topics:
			left.append(message)
		elif is_late:
			held.append(message.merged({"at_ms": first_ms + since - since % every_ms + gap_ms}, true))
	return left + held


## For each foot the places on the ground where it stood.
static func footholds(messages: Array) -> Array[PackedVector3Array]:
	var holds: Array[PackedVector3Array] = []
	for i in WalkView.FEET:
		holds.append(PackedVector3Array())
	for message: Dictionary in messages:
		if message["topic"] != "gait":
			continue
		var place := WalkPlace.of(message["data"])
		var feet := WalkPlace.ground(place) * (place["feet"] as PackedVector3Array)
		for i in WalkView.FEET:
			if place["feet"][i].y <= GROUND_M and (holds[i].is_empty() or holds[i][-1].distance_to(feet[i]) > SAME_PLACE_M):
				holds[i].append(feet[i])
	return holds


## Draws `messages` and gives, in metres, how far a standing foot `slid` on its place, how far one was `off`
## every place where it ever stood, and how far a foot was drawn from where the place that is drawn has it
## (`apart`). Also how many `stands` there were, the `way` that was gone, the `leaps` of the robot from one
## picture to the next, the longest time it stood `still_ms`, and what the panel `said`.
static func watch(messages: Array, holds: Array[PackedVector3Array]) -> Dictionary:
	var panel := RobotPanel.new()
	var view := panel._view
	var seen := {"slid": 0.0, "off": 0.0, "apart": 0.0, "stands": 0, "way": 0.0, "leaps": 0, "still_ms": 0, "said": {}, "at_ms": 0, "end": Vector3.ZERO}
	var on := PackedInt32Array([-1, -1, -1, -1, -1, -1])
	var from := PackedVector3Array()
	from.resize(WalkView.FEET)
	var last: Variant = null
	var moved_ms := 0
	var next := 0
	var now_ms := 0
	while next < messages.size():
		now_ms += PICTURE_MS
		while next < messages.size() and messages[next]["at_ms"] <= now_ms:
			give(panel, messages[next]["topic"], messages[next]["data"], now_ms)
			next += 1
		if now_ms % REFRESH_MS < PICTURE_MS:
			panel.take_status({"joint_command_age_s": 0.0}, now_ms)
			panel.refresh(now_ms)
			seen["said"][panel.shown()["place"]["said"]] = true
		panel.move(now_ms, PICTURE_MS / 1000.0)
		var frame := panel._motion.frame(now_ms)
		if view._shown_degrees.is_empty() or not frame["place"].has("feet"):
			continue
		var place: Dictionary = frame["place"]
		var way: float = 0.0 if last == null else view._place.distance_to(last)
		seen["way"] += way
		seen["leaps"] += int(way > 0.01)
		if way > 0.0 or last == null:
			moved_ms = now_ms
		seen["still_ms"] = maxi(seen["still_ms"], now_ms - moved_ms)
		last = view._place
		var ground := WalkPlace.ground(place)
		for i in WalkView.FEET:
			var foot: Vector3 = view._model.transform * RobotModel.foot_of(ServoActivation.LEGS[i], view._shown_degrees)
			seen["apart"] = maxf(seen["apart"], foot.distance_to(ground * place["feet"][i] + RobotModel.STANDING_FOOT_HEIGHT * Vector3.UP))
			if place["lifted"][i] or place["feet"][i].y > GROUND_M:
				on[i] = -1
				continue
			var hold := nearest(holds[i], foot)
			var off := flat(foot, holds[i][hold])
			if off > seen["off"]:
				seen["off"] = off
				seen["at_ms"] = now_ms
			if on[i] != hold:
				on[i] = hold
				from[i] = foot
				seen["stands"] += 1
			seen["slid"] = maxf(seen["slid"], flat(foot, from[i]))
	seen["end"] = view._place
	panel.free()
	return seen


static func give(panel: RobotPanel, topic: String, data: Dictionary, now_ms: int) -> void:
	match topic:
		"gait":
			panel.take_gait(data, now_ms)
		"joints":
			panel.take_joints(data, now_ms)
		"motion":
			panel.take_motion(data, now_ms)
		"pose_source":
			panel.take_source(data, now_ms)


static func nearest(places: PackedVector3Array, foot: Vector3) -> int:
	var best := 0
	for i in places.size():
		if flat(places[i], foot) < flat(places[best], foot):
			best = i
	return best


static func flat(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()

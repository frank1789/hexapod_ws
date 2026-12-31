extends RefCounted
## Puts the commanded angles and the walk together, so that the feet of the 3D robot stay where they
## stand while its body goes over them.
##
## The two come as messages of their own, 15 a second each, and the angles are up to a tenth of a
## second older: a foot that belongs to one moment over a base of another slides by a centimetre and
## more. So the angles are laid beside the last places of the walk, and get the one their feet fit.
## What is drawn is a moment behind, and goes evenly from one such pair to the next.
##
## Angles that are not the walk's, those of Maya, come without a word about the body. Then it is worked
## out from them: it is where the feet that stand stay on the places the walk has for them.

const AgedValue := preload("res://aged_value.gd")
const BodyFit := preload("res://body_fit.gd")
const RobotModel := preload("res://robot_model.gd")
const ServoActivation := preload("res://servo_activation.gd")
const WalkPlace := preload("res://walk_place.gd")
const WalkView := preload("res://walk_view.gd")

## As the bridge says it on pose_source.
const FROM_THE_WALK := "walk"
const FROM_MAYA := "maya"
## How far behind the drawing is. More than two messages apart, so that there is nearly always a next one.
const DELAY_MS := 150
## How far back the walk is searched for the moment of some angles.
const HISTORY_MS := 600
## Nothing is made up between two moments further apart.
const LONGEST_STEP_MS := 300
## The walk comes 15 times a second: after this it is not waited for.
const SILENCE_MS := 300
const KEPT_MS := 1000
## How well the feet have to fit, on average.
const FIT_M := 0.01
## The same for a body that is worked out, which leaves less to be off: legs that stand still while the
## walk lifts one foot must not fit.
const WORKED_OUT_FIT_M := 0.004
## Further than a robot gets from one message to the next, at its fastest with two of three lost: the
## walk was started again. The first as track_jump_m of the dashboard node.
const JUMP_M := 0.1
const JUMP_RAD := 0.5
## Of motion_enabled and pose_source, which the bridge repeats ten times a second.
const BRIDGE_LIMIT_MS := 1000
const APART_M := 0.01

var _armed := AgedValue.new()
var _source := AgedValue.new()
# Of the walk, the newest last, each with `at_ms`.
var _history: Array[Dictionary] = []
# What is drawn, the newest last: {at_ms, degrees, place, jumps}.
var _frames: Array[Dictionary] = []
var _has_place := false
# The last angles looked for in the walk while the bridge said whose they are, and the place they got.
var _known_degrees := {}
var _known_place := WalkPlace.HOME
var _jumps := 0
var _is_apart := false
var _is_held := false
var _fit := BodyFit.new()
# How many feet the body was placed by, when it was worked out.
var _placed_by := 0


func take_motion(data: Dictionary, now_ms: int) -> void:
	_armed.take(data.get("enabled"), now_ms)


func take_source(data: Dictionary, now_ms: int) -> void:
	_source.take(data.get("text"), now_ms)


func take_gait(data: Dictionary, now_ms: int) -> void:
	var place := WalkPlace.of(data)
	if place.is_empty():
		return
	place["at_ms"] = now_ms
	if not _history.is_empty() and WalkPlace.is_far(_history.back(), place, JUMP_M, JUMP_RAD):
		_history.clear()
	_history.append(place)
	while now_ms - _history[0]["at_ms"] > HISTORY_MS:
		_history.pop_front()


func is_walk_silent(now_ms: int) -> bool:
	return _history.is_empty() or now_ms - _history.back()["at_ms"] >= SILENCE_MS


## Give the newest angles, joint -> degrees and empty for none, their place. To be called right after
## each message of the walk, because only then the moment of angles that came before it is known; and
## without one while the walk is silent.
func step(degrees: Dictionary, now_ms: int) -> void:
	var held: Dictionary = WalkPlace.HOME if _frames.is_empty() else _frames.back()["place"]
	var place := held
	_is_apart = false
	_is_held = false
	if not is_walk_silent(now_ms):
		place = _place_for(degrees, held, now_ms)
	elif held.has(WalkPlace.WORKED_OUT) and degrees != _frames.back()["degrees"]:
		# Nobody says where the feet of these other angles stand.
		place = WalkPlace.with_body_of(held, WalkPlace.HOME)
	if degrees.is_empty():
		place = WalkPlace.with_body_of(place, WalkPlace.HOME)
		_fit.forget()
	if WalkPlace.is_far(held, place, JUMP_M, JUMP_RAD):
		_jumps += 1
	# A model that gets a pose, or loses it, does not go there gradually.
	if not _frames.is_empty() and _frames.back()["degrees"].is_empty() != degrees.is_empty():
		_frames.clear()
	_frames.append({"at_ms": now_ms, "degrees": degrees, "place": place, "jumps": _jumps})
	while _frames.size() > 2 and now_ms - _frames[1]["at_ms"] > KEPT_MS:
		_frames.pop_front()


func _place_for(degrees: Dictionary, held: Dictionary, now_ms: int) -> Dictionary:
	var is_armed: bool = _armed.fresh(now_ms, BRIDGE_LIMIT_MS) == true
	var source: Variant = _source.fresh(now_ms, BRIDGE_LIMIT_MS)
	var is_known := degrees == _known_degrees
	# A robot that is stopped keeps its legs still, however the walk goes on or the joypad moves the body
	# of the walk. Feet that then come near the still ones mean nothing, so its angles are looked for
	# once, and the same legs keep the same body. The source may be heard after them: until then they
	# are not known, or they would never be looked for.
	var place := {}
	if source == FROM_THE_WALK and (is_armed or not is_known):
		place = _moment_of(degrees)
		if not place.is_empty():
			_fit.trust(WalkPlace.body(place), _feet_of(degrees))
	if place.is_empty() and is_armed and is_known and _is_walking() and held.has(WalkPlace.WORKED_OUT):
		# The walk steps and these legs do not: they stand where they stood, and the body with them.
		_is_held = true
		_is_apart = WalkPlace.is_far(held, _history.back(), APART_M, TAU)
		place = held
	elif place.is_empty():
		var body := _known_place if is_known else held
		place = _place_without_moment(WalkPlace.with_body_of(held, body), is_armed, source == FROM_THE_WALK)
		# Also when the walk is the source and none of its moments fits: at a change of source the word of
		# it can be here before the angles.
		if not degrees.is_empty() and (is_armed or (source == FROM_MAYA and not is_known)):
			place = _with_body_from_legs(place, degrees)
	_has_place = true
	if not degrees.is_empty() and (is_armed or not is_known) and source in [FROM_THE_WALK, FROM_MAYA]:
		_known_degrees = degrees
		_known_place = place
	return place


## The place with the body that these legs hold over its feet, or as it is when that cannot be worked out.
func _with_body_from_legs(place: Dictionary, degrees: Dictionary) -> Dictionary:
	if not place.has("feet"):
		return place
	var feet := _feet_of(degrees)
	if not _is_walking():
		var found := _fit.find(feet, WalkPlace.stands(place))
		if found.is_empty():
			return place
		_placed_by = BodyFit.count_of(found["kept"])
		return WalkPlace.with_worked_out(place, found["body"])
	# While it walks, the moment of the angles counts, and only all six feet tell it: the three that
	# stand fit legs that do not walk at all.
	var moments: Array[Dictionary] = []
	for moment in _history:
		moments.append(WalkPlace.with_worked_out(moment, BodyFit.over(feet, WalkPlace.stands(moment), BodyFit.ALL, WalkPlace.body(place))))
	var fitting := _moment_of(degrees, moments, WORKED_OUT_FIT_M)
	if fitting.is_empty():
		return place
	_fit.trust(WalkPlace.body(fitting), feet)
	_placed_by = BodyFit.FEET
	return fitting


## Whether any moment of the walk that is still searched is one of a step.
func _is_walking() -> bool:
	return _history.any(func(moment: Dictionary) -> bool: return moment["walking"])


func _place_without_moment(held: Dictionary, is_armed: bool, is_from_walk: bool) -> Dictionary:
	var newest: Dictionary = _history.back()
	if is_armed:
		return newest if is_from_walk else WalkPlace.with_body_of(newest, WalkPlace.HOME)
	# A leap of the count is no reason: after a stall of the link the walk has gone as far. One that was
	# started again stands still at first.
	if not _has_place or not newest["walking"]:
		return WalkPlace.with_body_of(newest, held)
	_is_apart = WalkPlace.is_far(held, newest, APART_M, TAU)
	return held


## The place of the walk, between two of its messages if need be, over which the feet of these angles
## stand where the walk has them. Empty when they fit nowhere.
func _moment_of(degrees: Dictionary, moments := _history, fit_m := FIT_M) -> Dictionary:
	if degrees.is_empty():
		return {}
	var feet := _feet_of(degrees)
	var best := {}
	var least := fit_m * fit_m * WalkView.FEET
	var after := PackedVector3Array()
	for i in range(moments.size() - 1, -1, -1):
		var off := _off(feet, moments[i])
		# How far off each foot is changes evenly from one message to the next, or nearly.
		var share := 0.0
		if not after.is_empty():
			var along := 0.0
			var length := 0.0
			for foot in off.size():
				var way := after[foot] - off[foot]
				along -= off[foot].dot(way)
				length += way.length_squared()
			share = clampf(along / length, 0.0, 1.0) if length > 0.0 else 0.0
		var sum := 0.0
		for foot in off.size():
			sum += (off[foot] if after.is_empty() else off[foot].lerp(after[foot], share)).length_squared()
		if sum < least:
			least = sum
			best = moments[i] if after.is_empty() else WalkPlace.between(moments[i], moments[i + 1], share)
		after = off
	return best


static func _feet_of(degrees: Dictionary) -> PackedVector3Array:
	var feet := PackedVector3Array()
	for leg in ServoActivation.LEGS:
		feet.append(RobotModel.foot_of(leg, degrees))
	return feet


static func _off(feet: PackedVector3Array, place: Dictionary) -> PackedVector3Array:
	var body := WalkPlace.body(place)
	var off := PackedVector3Array()
	for i in feet.size():
		off.append(body * feet[i] - RobotModel.STANDING_FOOT_HEIGHT * Vector3.UP - place["feet"][i])
	return off


## Whether the robot is stopped and the walk goes on without it.
func is_apart() -> bool:
	return _is_apart


## Whether the angles are those of Maya, which has steps of its own.
func is_from_maya(now_ms: int) -> bool:
	return _source.fresh(now_ms, BRIDGE_LIMIT_MS) == FROM_MAYA


## Whether the body is where the angles of the legs put it, and not where the walk has it.
func is_body_worked_out() -> bool:
	return not _frames.is_empty() and _frames.back()["place"].has(WalkPlace.WORKED_OUT)


## By how many of its six feet it was placed there.
func placed_by() -> int:
	return _placed_by


## Whether the robot is armed and stays where its legs stand, while the walk goes on without them.
func is_held() -> bool:
	return _is_held and _is_apart


## The newest place of the walk, or empty when it is silent.
func walk(now_ms: int) -> Dictionary:
	return {} if is_walk_silent(now_ms) else _history.back()


## What to draw now: {degrees, place, jumps}. `jumps` counts the times the robot went somewhere without
## walking there. Empty before the first step().
func frame(now_ms: int) -> Dictionary:
	if _frames.is_empty():
		return {}
	var at_ms := now_ms - DELAY_MS
	var next := 0
	while next < _frames.size() and _frames[next]["at_ms"] <= at_ms:
		next += 1
	var from: Dictionary = _frames[maxi(next - 1, 0)]
	if next == 0 or next == _frames.size():
		return from
	var to: Dictionary = _frames[next]
	var span: int = to["at_ms"] - from["at_ms"]
	if to["jumps"] != from["jumps"] or span > LONGEST_STEP_MS:
		return from
	var share := float(at_ms - from["at_ms"]) / span
	var degrees := {}
	for joint: String in to["degrees"]:
		degrees[joint] = lerpf(from["degrees"][joint], to["degrees"][joint], share)
	return {"degrees": degrees, "place": WalkPlace.between(from["place"], to["place"], share), "jumps": to["jumps"]}

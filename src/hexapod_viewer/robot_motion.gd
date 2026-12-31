extends RefCounted
## Puts the commanded angles and the walk together, so that the feet of the 3D robot stay where they
## stand while its body goes over them.
##
## The two come as messages of their own, 15 a second each, and the angles are up to a tenth of a
## second older: a foot that belongs to one moment over a base of another slides by a centimetre and
## more. So the angles are laid beside the last places of the walk, and get the one their feet fit.
## What is drawn is a moment behind, and goes evenly from one such pair to the next.
##
## Over a link with gaps the moment of some angles can be one that never came. They are not put on the
## place of another: the last pair stays until there is a new one, and then the robot is there at once.
## It goes evenly only where the feet that stand stay on their places all the way.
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
## And in how many of its messages for its own angles, which are 150 ms behind at most. After a burst their times
## say nothing, and a cycle ago, ten messages at the fastest gait and speed 1, the legs were the same.
const LATEST := 5
## Those of Maya went to her and back, and can be further behind: as many as HISTORY_MS has without a burst.
const LATEST_FOR_MAYA := 9
## The one rule for a gap. The walk comes 15 times a second: after this it is silent, nothing is made up
## between two moments further apart, and the place of a pair this old is not said to be known.
const SILENCE_MS := 300
## Messages are missing for that long when the last one is this old, because the next was only due after one interval
## of the gateway, feed_rate_hz. A gap of 250 ms mostly leaves more than 300 ms between two messages.
const LOST_MS := SILENCE_MS + 66
## A walk that is silent for longer is no walk any more, and the legs are drawn without it. The angles of the walk that
## fit nowhere for as long are drawn as they come, too.
const GIVEN_UP_MS := AgedValue.LIMIT_MS
const KEPT_MS := 1000
## How well the feet have to fit, on average.
const FIT_M := 0.01
## The same for a body that is worked out, which leaves less to be off: legs that stand still while the
## walk lifts one foot must not fit.
const WORKED_OUT_FIT_M := 0.004
## And how well each foot that stands has to: feet in the air go in a curve between two messages, these do not.
const STAND_FIT_M := 0.002
## What a foot in the air counts for beside one that stands, when the moment is looked for between two messages.
const IN_THE_AIR_WEIGHT := 0.05
## The most that a foot may go along the ground, or be from its place there, on the way between two moments.
## More, and it made a step that nobody saw.
const HOLD_M := 0.003
## As WalkView.GROUND_TOLERANCE_M, but for a foot that stays: the gateway rounds a height to 1 mm.
const GROUND_M := 0.0005
## Further than a robot gets from one message to the next, at its fastest with two of three lost: the
## walk was started again. The first as track_jump_m of the dashboard node.
const JUMP_M := 0.1
const JUMP_RAD := 0.5
## After a gap it can have walked that far. The camera eases after it, but not over more than this: the robot
## would be at the edge of the view, or out of it.
const EASED_M := 0.25
## Of motion_enabled and pose_source, which the bridge repeats ten times a second.
const BRIDGE_LIMIT_MS := 1000
const APART_M := 0.01

var _armed := AgedValue.new()
var _source := AgedValue.new()
# Of the walk, the newest last, each with `at_ms`.
var _history: Array[Dictionary] = []
# Since when no message of it is missing, nor of the angles, and when those were heard last, or -1.
var _whole_since_ms := 0
var _angles_ms := -1
# What is drawn, the newest last: {at_ms, of_ms, degrees, place, jumps, fits, leaps}. `of_ms` is the moment of the
# walk, `fits` whether the angles belong to the place, and `leaps` whether the robot is there at once, and not on
# its way from the one before.
var _frames: Array[Dictionary] = []
var _has_place := false
# The last angles looked for in the walk while the bridge said whose they are, and the place they got.
var _known_degrees := {}
var _known_place := WalkPlace.HOME
var _jumps := 0
# Whether the count of the steps began again and no pair was made since.
var _began_again := false
var _is_apart := false
var _is_held := false
# Whether the walk is silent and there are angles it says nothing of.
var _is_unplaced := false
# Whether the newest angles belong to their place.
var _fits := true
# The moment of the newest pair that belongs together, and that of what is drawn.
var _paired_ms := 0
var _drawn_ms := 0
var _fit := BodyFit.new()
# How many feet the body was placed by, when it was worked out.
var _placed_by := 0


func take_motion(data: Dictionary, now_ms: int) -> void:
	_armed.take(data.get("enabled"), now_ms)


func take_source(data: Dictionary, now_ms: int) -> void:
	_source.take(data.get("text"), now_ms)


## Angles came, the same as before or others.
func hear_angles(now_ms: int) -> void:
	if _are_angles_silent(now_ms):
		_whole_since_ms = now_ms
	_angles_ms = now_ms


func _are_angles_silent(now_ms: int) -> bool:
	return _angles_ms >= 0 and now_ms - _angles_ms >= SILENCE_MS


func take_gait(data: Dictionary, now_ms: int) -> void:
	var place := WalkPlace.of(data)
	if place.is_empty():
		return
	place["at_ms"] = now_ms
	if not _history.is_empty() and WalkPlace.is_far(_history.back(), place, JUMP_M, JUMP_RAD):
		# After a gap it may have walked there.
		_began_again = _began_again or _is_next(_history.back(), place)
		_history.clear()
	if _history.is_empty() or not _is_next(_history.back(), place):
		_whole_since_ms = now_ms
	_history.append(place)
	while now_ms - _history[0]["at_ms"] > HISTORY_MS:
		_history.pop_front()


static func _is_next(from: Dictionary, to: Dictionary) -> bool:
	return to["at_ms"] - from["at_ms"] <= SILENCE_MS


func is_walk_silent(now_ms: int) -> bool:
	return _history.is_empty() or now_ms - _history.back()["at_ms"] >= SILENCE_MS


## Give the newest angles, joint -> degrees and empty for none, their place. To be called after
## the messages of the walk, because only then the moment of angles that came before them is known, and once
## for a burst of them; and without one while the walk is silent.
func step(degrees: Dictionary, now_ms: int) -> void:
	var last: Dictionary = {} if _frames.is_empty() else _frames.back()
	var held: Dictionary = last.get("place", WalkPlace.HOME)
	var place := held
	# Only a pair that is there can stay until there is another one.
	var can_stay: bool = not degrees.is_empty() and not last.get("degrees", {}).is_empty()
	var is_other: bool = can_stay and degrees != last["degrees"]
	_is_apart = false
	_is_held = false
	_is_unplaced = false
	_fits = true
	_drawn_ms = now_ms if not can_stay else _drawn_ms
	if not is_walk_silent(now_ms):
		place = _place_for(degrees, held, now_ms, can_stay, is_other)
		if place.is_empty():
			return
	elif can_stay and _is_walk_expected(now_ms):
		_is_unplaced = is_other
		return
	else:
		_drawn_ms = now_ms
		_fits = not is_other and last.get("fits", true)
		if held.has(WalkPlace.WORKED_OUT) and degrees != last["degrees"]:
			# Nobody says where the feet of these other angles stand.
			place = WalkPlace.with_body_of(held, WalkPlace.HOME)
	if degrees.is_empty():
		place = WalkPlace.with_body_of(place, WalkPlace.HOME)
		_fit.forget()
	if WalkPlace.is_far(held, place, JUMP_M, JUMP_RAD) and (_began_again or WalkPlace.is_far(held, place, EASED_M, TAU)):
		_jumps += 1
	_began_again = false
	# A model that gets a pose, or loses it, does not go there gradually.
	if not _frames.is_empty() and last["degrees"].is_empty() != degrees.is_empty():
		_frames.clear()
	var next := {"at_ms": now_ms, "of_ms": _drawn_ms, "degrees": degrees, "place": place, "jumps": _jumps, "fits": _fits, "leaps": true}
	if not _frames.is_empty():
		next["leaps"] = _is_leap(last, next)
	_frames.append(next)
	while _frames.size() > 2 and now_ms - _frames[1]["at_ms"] > KEPT_MS:
		_frames.pop_front()


## Whether the walk fell silent a moment ago and is likely to go on.
func _is_walk_expected(now_ms: int) -> bool:
	return not _history.is_empty() and now_ms - _history.back()["at_ms"] < GIVEN_UP_MS


## Empty when these angles have no place yet, and the pair that is drawn has to stay.
func _place_for(degrees: Dictionary, held: Dictionary, now_ms: int, can_stay: bool, is_other: bool) -> Dictionary:
	var is_armed: bool = _armed.fresh(now_ms, BRIDGE_LIMIT_MS) == true
	var source: Variant = _source.fresh(now_ms, BRIDGE_LIMIT_MS)
	var is_known := degrees == _known_degrees
	# A robot that is stopped keeps its legs still, however the walk goes on or the joypad moves the body
	# of the walk. Feet that then come near the still ones mean nothing, so its angles are looked for
	# once, and the same legs keep the same body. The source may be heard after them: until then they
	# are not known, or they would never be looked for.
	var place := {}
	if source == FROM_THE_WALK and (is_armed or not is_known):
		place = _moment_of(degrees, _history.slice(-LATEST))
		if not place.is_empty():
			_fit.trust(WalkPlace.body(place), _feet_of(degrees))
	var is_moment := not place.is_empty()
	if place.is_empty() and is_armed and is_known and _is_walking() and held.has(WalkPlace.WORKED_OUT):
		# The walk steps and these legs do not: they stand where they stood, and the body with them.
		_is_held = true
		_is_apart = WalkPlace.is_far(held, _history.back(), APART_M, TAU)
		place = held
	elif place.is_empty():
		var can_wait := can_stay and (is_armed or not is_known) and _is_worth_waiting(source, is_armed, is_other, now_ms)
		if can_wait and source != FROM_MAYA:
			return {}
		var body := _known_place if is_known else held
		place = _place_without_moment(WalkPlace.with_body_of(held, body), is_armed, source == FROM_THE_WALK)
		# Also when the walk is the source and none of its moments fits: at a change of source the word of
		# it can be here before the angles.
		var found := {}
		if not degrees.is_empty() and (is_armed or (source == FROM_MAYA and not is_known)):
			found = _with_body_from_legs(place, degrees, LATEST_FOR_MAYA if source == FROM_MAYA else LATEST)
			is_moment = found.get("walking", false)
		if not found.is_empty():
			place = found
		elif not degrees.is_empty() and (is_armed or not is_known):
			if can_wait:
				_is_apart = false
				return {}
			_fits = false
	_drawn_ms = place["at_ms"] if is_moment else now_ms
	if _fits:
		_paired_ms = _drawn_ms
	_has_place = true
	if not degrees.is_empty() and (is_armed or not is_known) and source in [FROM_THE_WALK, FROM_MAYA]:
		_known_degrees = degrees
		_known_place = place
	return place


## Whether the moment of angles that fit nowhere may still be found. It can be one that a gap took, and the
## next angles have one again.
func _is_worth_waiting(source: Variant, is_armed: bool, is_other: bool, now_ms: int) -> bool:
	# The bridge falls silent with the rest, so nobody may have said yet that they are the walk's.
	var is_from_walk: bool = source == FROM_THE_WALK or source == null
	if _armed.fresh(now_ms, BRIDGE_LIMIT_MS) == false:
		# A robot that was stopped sends no other angles, and whoever stopped it wants to see that.
		return false
	if not is_other:
		# The same legs as before: it is the angles that do not come, or no others were commanded.
		return is_from_walk and is_armed
	var since_ms := now_ms - maxi(_paired_ms, _whole_since_ms)
	if is_from_walk:
		return since_ms < GIVEN_UP_MS
	# Legs with steps of their own look the same as those that follow the walk, until it was heard for long enough.
	return source == FROM_MAYA and _is_walking() and (since_ms < HISTORY_MS or _are_angles_silent(now_ms))


## The place with the body that these legs hold over its feet, or empty when that cannot be worked out.
func _with_body_from_legs(place: Dictionary, degrees: Dictionary, latest: int) -> Dictionary:
	if not place.has("feet"):
		return {}
	var feet := _feet_of(degrees)
	if not _is_walking():
		var found := _fit.find(feet, WalkPlace.stands(place))
		if found.is_empty():
			return {}
		_placed_by = BodyFit.count_of(found["kept"])
		return WalkPlace.with_worked_out(place, found["body"])
	# While it walks, the moment of the angles counts, and only all six feet tell it: the three that
	# stand fit legs that do not walk at all.
	var moments: Array[Dictionary] = []
	for moment: Dictionary in _history.slice(-latest):
		moments.append(WalkPlace.with_worked_out(moment, BodyFit.over(feet, WalkPlace.stands(moment), BodyFit.ALL, WalkPlace.body(place))))
	var fitting := _moment_of(degrees, moments, WORKED_OUT_FIT_M)
	if fitting.is_empty():
		return {}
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
func _moment_of(degrees: Dictionary, moments: Array[Dictionary], fit_m := FIT_M) -> Dictionary:
	if degrees.is_empty():
		return {}
	var feet := _feet_of(degrees)
	var best := {}
	var least := fit_m * fit_m * WalkView.FEET
	var after := PackedVector3Array()
	for i in range(moments.size() - 1, -1, -1):
		var off := _off(feet, moments[i])
		if not after.is_empty() and not _is_next(moments[i], moments[i + 1]):
			after.clear()
		# How far off each foot is changes evenly from one message to the next, for one in the air only nearly.
		var share := 0.0
		if not after.is_empty():
			var along := 0.0
			var length := 0.0
			for foot in off.size():
				var way := after[foot] - off[foot]
				var stands: bool = maxf(moments[i]["feet"][foot].y, moments[i + 1]["feet"][foot].y) < GROUND_M
				var weight := 1.0 if stands else IN_THE_AIR_WEIGHT
				along -= off[foot].dot(way) * weight
				length += way.length_squared() * weight
			share = clampf(along / length, 0.0, 1.0) if length > 0.0 else 0.0
		var sum := 0.0
		var stand_off := 0.0
		for foot in off.size():
			var left := (off[foot] if after.is_empty() else off[foot].lerp(after[foot], share)).length_squared()
			sum += left
			var height: float = moments[i]["feet"][foot].y
			if not after.is_empty():
				height = lerpf(height, moments[i + 1]["feet"][foot].y, share)
			if height < GROUND_M:
				stand_off = maxf(stand_off, left)
		if sum < least and stand_off < STAND_FIT_M * STAND_FIT_M:
			least = sum
			best = moments[i] if after.is_empty() else WalkPlace.between(moments[i], moments[i + 1], share)
			if not after.is_empty():
				best["at_ms"] = roundi(lerpf(moments[i]["at_ms"], moments[i + 1]["at_ms"], share))
		elif not best.is_empty():
			# The one before may fit better still, but a cycle ago the legs were the same, and the robot was elsewhere.
			break
		after = off
	return best


## Whether the robot is at `to` all at once: the way there was not seen, or a foot that stands would slide on it.
static func _is_leap(from: Dictionary, to: Dictionary) -> bool:
	if from["fits"] != to["fits"] or to["of_ms"] - from["of_ms"] > SILENCE_MS:
		return true
	if WalkPlace.is_far(from["place"], to["place"], JUMP_M, JUMP_RAD):
		return true
	if to["degrees"].is_empty() or not from["place"].has("feet") or not to["place"].has("feet"):
		return false
	var middle := _between(from, to, 0.5)
	var on_ground: Array[PackedVector3Array] = []
	var off: Array[PackedVector3Array] = []
	for frame: Dictionary in [from, middle, to]:
		on_ground.append(WalkPlace.ground(frame["place"]) * (frame["place"]["feet"] as PackedVector3Array))
		off.append(_off(_feet_of(frame["degrees"]), frame["place"]))
	for foot in WalkView.FEET:
		var low := _share_on_ground(from["place"]["feet"][foot].y, to["place"]["feet"][foot].y)
		if low * on_ground[0][foot].distance_to(on_ground[2][foot]) > HOLD_M:
			return true
		# The legs turn evenly and their feet go in a curve, furthest from the place half-way. One that Maya
		# lifted is not on the place that the walk has for it.
		var is_there := off[0][foot].length() < FIT_M and off[2][foot].length() < FIT_M
		if is_there and off[1][foot].length() * (4.0 * low * (1.0 - low) if low < 0.5 else 1.0) > HOLD_M:
			return true
	return false


## For how much of the way a foot is on the ground that goes evenly from one height to another.
static func _share_on_ground(from_m: float, to_m: float) -> float:
	var lower := minf(from_m, to_m)
	var higher := maxf(from_m, to_m)
	if higher <= GROUND_M:
		return 1.0
	if lower >= GROUND_M:
		return 0.0
	return (GROUND_M - lower) / (higher - lower)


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
	return not _is_unplaced and not _frames.is_empty() and _frames.back()["place"].has(WalkPlace.WORKED_OUT)


## By how many of its six feet it was placed there.
func placed_by() -> int:
	return _placed_by


## Whether the robot is armed and stays where its legs stand, while the walk goes on without them.
func is_held() -> bool:
	return _is_held and _is_apart


## Whether where the robot is now is not known: messages are missing, counted from when the last one came, or they come
## and their angles fitted no moment for as long as one is searched. A pair can be a message or two older than they are.
func is_waiting(now_ms: int) -> bool:
	if not _is_walk_expected(now_ms) or _frames.is_empty():
		return false
	var heard_ms: int = _history.back()["at_ms"] if _angles_ms < 0 else mini(_history.back()["at_ms"], _angles_ms)
	return now_ms - heard_ms >= LOST_MS or now_ms - _frames.back()["at_ms"] >= HISTORY_MS


## Whether what is drawn can be old, because messages are missing. The angles come for ever, also for a robot without a
## walk, so without them it is the link.
func is_behind(now_ms: int) -> bool:
	return is_waiting(now_ms) or (_angles_ms >= 0 and now_ms - _angles_ms >= LOST_MS)


## The newest place of the walk, or empty when it is silent.
func walk(now_ms: int) -> Dictionary:
	return {} if is_walk_silent(now_ms) else _history.back()


## What to draw now: {degrees, place, jumps}. `jumps` counts the times the robot went somewhere without
## walking there, or too far for the camera to ease. Empty before the first step().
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
	if to["leaps"]:
		return from
	return _between(from, to, float(at_ms - from["at_ms"]) / (to["at_ms"] - from["at_ms"]))


static func _between(from: Dictionary, to: Dictionary, share: float) -> Dictionary:
	var degrees := {}
	for joint: String in to["degrees"]:
		degrees[joint] = lerpf(from["degrees"][joint], to["degrees"][joint], share)
	return {"degrees": degrees, "place": WalkPlace.between(from["place"], to["place"], share), "jumps": to["jumps"]}

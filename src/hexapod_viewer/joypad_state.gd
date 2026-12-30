extends RefCounted
## What the joypad of the robot was last heard to do, and whether it is heard at all.
##
## Only the joypad the robot itself reads: one that is plugged in where this window runs commands
## nothing, so nothing is said of it.

const AgedValue := preload("res://aged_value.gd")
const JsonValues := preload("res://json_values.gd")

## The joypad speaks 20 times a second, also when nobody touches it, and the gateway passes 15 on.
const LIMIT_MS := 1000

var _state := AgedValue.new()
var _age_s := AgedValue.new()


func take_joypad(data: Dictionary, now_ms: int) -> void:
	_state.take(data, now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_age_s.take(JsonValues.number(data, "joypad_state_age_s"), now_ms)


## Whether the robot hears it, as dashboard/status has it. No status, or a joypad that never spoke,
## is a no.
func is_heard(now_ms: int) -> bool:
	var age_s: Variant = _age_s.fresh(now_ms, LIMIT_MS)
	return age_s != null and age_s >= 0.0 and age_s * 1000.0 < LIMIT_MS


## Whether it is known what is pressed.
func is_live(now_ms: int) -> bool:
	return _state.fresh(now_ms, LIMIT_MS) != null


## Field -> how far, 0 to 1 and -1 to 1 for a stick. Only what the message says: a field that is
## missing is not in it, and nothing is once the joypad fell silent.
func values(now_ms: int) -> Dictionary:
	var state: Variant = _state.fresh(now_ms, LIMIT_MS)
	var found := {}
	if state == null:
		return found
	for field: String in state:
		if typeof(state[field]) == TYPE_BOOL:
			found[field] = 1.0 if state[field] else 0.0
		elif is_finite(JsonValues.number(state, field)):
			found[field] = JsonValues.number(state, field)
	return found

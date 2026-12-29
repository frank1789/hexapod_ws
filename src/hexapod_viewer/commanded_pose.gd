extends RefCounted
## The pose that was asked of the servos, and whether it may look live.
##
## dashboard/joint_degrees repeats the last pose for ever, and says 90 degrees before there was
## one. So only dashboard/status tells whether a pose was ever commanded, and how long ago.

enum { NO_DATA, NOT_LIVE, LIVE }

const AgedValue := preload("res://aged_value.gd")
const JsonValues := preload("res://json_values.gd")
const RobotModel := preload("res://robot_model.gd")

var _state := NO_DATA
var _degrees := {}
var _heard := AgedValue.new()
var _command_age_s := AgedValue.new()


func take_joints(data: Dictionary, now_ms: int) -> void:
	var pose := pose_of(JsonValues.texts(data, "name"), JsonValues.numbers(data, "position"))
	if not pose.is_empty():
		_heard.take(pose, now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_command_age_s.take(JsonValues.number(data, "joint_command_age_s"), now_ms)


func refresh(now_ms: int) -> void:
	var pose: Variant = _heard.fresh(now_ms)
	var age_s: Variant = _command_age_s.fresh(now_ms)
	if age_s != null and not age_s >= 0.0:
		_degrees = {}
	elif age_s != null and pose != null:
		_degrees = pose
		if age_s * 1000.0 < AgedValue.LIMIT_MS:
			_state = LIVE
			return
	_state = NO_DATA if _degrees.is_empty() else NOT_LIVE


func state() -> int:
	return _state


## Joint -> degrees as commanded. Empty is no pose: the model rests.
func degrees() -> Dictionary:
	return _degrees


## Empty unless each of the eighteen joints has an angle: half a pose is one nobody asked for.
static func pose_of(names: PackedStringArray, angles: PackedFloat64Array) -> Dictionary:
	if names.size() != angles.size():
		return {}
	var pose := {}
	for joint in RobotModel.joints():
		var at := names.find(joint)
		if at < 0 or not is_finite(angles[at]):
			return {}
		pose[joint] = angles[at]
	return pose

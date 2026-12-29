extends "res://test/suite.gd"

const CommandedPose := preload("res://commanded_pose.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")

const HEARD_MS := 1000
const OLD_MS := HEARD_MS + 5000


func _joints() -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text("joints.json"))["data"]


## [state, whether there is a pose] for how old the last command was said to be, null for nothing said.
func _after(age_s: Variant, has_joints := true, now_ms := HEARD_MS) -> Array:
	var pose := CommandedPose.new()
	if has_joints:
		pose.take_joints(_joints(), HEARD_MS)
	if age_s != null:
		pose.take_status({"joint_command_age_s": age_s}, HEARD_MS)
	pose.refresh(now_ms)
	return [pose.state(), not pose.degrees().is_empty()]


func test_only_a_recent_command_is_live() -> void:
	check_equal(_after(0.1), [CommandedPose.LIVE, true], "just commanded")
	check_equal(_after(4.9), [CommandedPose.LIVE, true], "not long ago")
	check_equal(_after(5.0), [CommandedPose.NOT_LIVE, true], "long ago: the last pose, and it says so")


func test_what_nobody_commanded_is_no_data() -> void:
	check_equal(_after(-1.0), [CommandedPose.NO_DATA, false], "never commanded, and the feed says 90 all the same")
	check_equal(_after(null), [CommandedPose.NO_DATA, false], "nobody said how old it is")
	check_equal(_after(NAN), [CommandedPose.NO_DATA, false], "no number")
	check_equal(_after(0.1, false), [CommandedPose.NO_DATA, false], "no joints")
	check_equal(_after(0.1, true, OLD_MS), [CommandedPose.NO_DATA, false], "both too old when first looked at")


func test_a_live_pose_that_falls_silent_stays_and_says_so() -> void:
	var pose := CommandedPose.new()
	pose.take_joints(_joints(), HEARD_MS)
	pose.take_status({"joint_command_age_s": 0.1}, HEARD_MS)
	pose.refresh(HEARD_MS)
	check_equal(pose.degrees()["L_front_femur_jnt"], 171.0, "as commanded")
	pose.refresh(OLD_MS)
	check_equal([pose.state(), pose.degrees().size()], [CommandedPose.NOT_LIVE, 18], "silent")
	pose.take_status({"joint_command_age_s": -1.0}, OLD_MS)
	pose.refresh(OLD_MS)
	check_equal([pose.state(), pose.degrees().size()], [CommandedPose.NO_DATA, 0], "a robot that was never told anything")


func test_half_a_pose_is_none() -> void:
	var data := _joints()
	var names := PackedStringArray(data["name"])
	var angles := PackedFloat64Array(data["position"])
	check_equal(CommandedPose.pose_of(names, angles).size(), 18, "whole")
	check_equal(CommandedPose.pose_of(names.slice(1), angles.slice(1)), {}, "a joint is missing")
	check_equal(CommandedPose.pose_of(names, angles.slice(1)), {}, "unequal lists")
	angles[4] = NAN
	check_equal(CommandedPose.pose_of(names, angles), {}, "an angle is no number")

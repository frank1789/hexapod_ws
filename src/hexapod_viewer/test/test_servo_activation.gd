extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const JsonValues := preload("res://json_values.gd")
const ServoActivation := preload("res://servo_activation.gd")


func test_the_formula() -> void:
	for pair: Array in [[90.0, 0.0], [0.0, 100.0], [180.0, 100.0], [45.0, 50.0], [135.0, 50.0], [99.0, 10.0]]:
		check(is_equal_approx(ServoActivation.percent(pair[0]), pair[1]), "%s degrees" % pair[0])


func test_beyond_the_ends_is_the_end() -> void:
	check_equal(ServoActivation.percent(-20.0), 100.0, "below")
	check_equal(ServoActivation.percent(250.0), 100.0, "above")
	check(is_nan(ServoActivation.percent(NAN)), "no number")
	check(is_nan(ServoActivation.percent(INF)), "infinite")


func test_high_is_above_85() -> void:
	check(not ServoActivation.is_high(85.0), "85")
	check(ServoActivation.is_high(85.1), "85.1")
	check(not ServoActivation.is_high(NAN), "unknown")


func test_groups_the_recorded_joints_by_leg() -> void:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("joints.json"))["data"]
	var legs := ServoActivation.by_leg(JsonValues.texts(data, "name"), JsonValues.numbers(data, "position"))
	check_equal(legs.keys(), ServoActivation.LEGS as Array, "legs")
	check(is_equal_approx(legs["L_front"]["coxa"], 10.0), "coxa")
	check(is_equal_approx(legs["L_front"]["femur"], 90.0), "femur")
	check(is_equal_approx(legs["L_front"]["tibia"], 50.0), "tibia")
	check(is_equal_approx(legs["R_back"]["tibia"], 100.0), "the last one")
	check(is_equal_approx(legs["R_mid"]["coxa"], 0.0), "one at rest")


func test_a_name_of_another_scheme_goes_to_other() -> void:
	var legs := ServoActivation.by_leg(
			PackedStringArray(["L_coxaA", "L_front_coxa", "X_front_coxa_jnt", "camera_pan_jnt", "", "L_mid_femur_jnt"]),
			PackedFloat64Array([90.0, 90.0, 90.0, 45.0, 90.0, 0.0]))
	check_equal(legs["other"].keys(), ["L_coxaA", "L_front_coxa", "X_front_coxa_jnt", "camera_pan_jnt", ""], "others")
	check(is_equal_approx(legs["other"]["camera_pan_jnt"], 50.0), "with its angle")
	check(is_equal_approx(legs["L_mid"]["femur"], 100.0), "the known one")
	check(is_nan(legs["L_front"]["coxa"]), "nobody named it")


func test_lists_that_do_not_match_say_nothing() -> void:
	var legs := ServoActivation.by_leg(PackedStringArray(["L_front_coxa_jnt"]), PackedFloat64Array([0.0, 0.0]))
	check(is_nan(legs["L_front"]["coxa"]), "unknown")
	check(not legs.has("other"), "no other")

extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const WalkView := preload("res://walk_view.gd")


func _data(name: String) -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text(name))["data"]


func test_the_recorded_pose() -> void:
	var pose := WalkView.pose_of(_data("gait.json"))
	check(pose["base"].is_equal_approx(Vector2(0.25, -0.1)), "base")
	check_equal(pose["gait"], "ripple", "gait")
	check_equal(pose["lifted"], [true, false, false, false, false, false] as Array[bool], "one foot in the air")
	check(pose["feet"][0].is_equal_approx(Vector2(0.25, -0.1) + Vector2(0.139, 0.139).rotated(0.1)), "feet turn with the base")


func test_a_pose_that_is_not_whole_is_none() -> void:
	for field in ["base_x", "base_yaw", "foot_x", "foot_z"]:
		var data := _data("gait.json")
		data.erase(field)
		check_equal(WalkView.pose_of(data), {}, "without %s" % field)
	var short := _data("gait.json")
	short["foot_y"].pop_back()
	check_equal(WalkView.pose_of(short), {}, "five feet")
	var holed := _data("gait.json")
	holed["foot_x"][2] = null
	check_equal(WalkView.pose_of(holed), {}, "a foot nowhere")


func test_the_recorded_track() -> void:
	var track := WalkView.track_of(_data("track.json"))
	check_equal(track.size(), 3, "points")
	check(track[1].is_equal_approx(Vector2(0.125, -0.025)), "the second")
	check_equal(WalkView.track_of({"x": [1.0], "y": []}), PackedVector2Array(), "lists that do not match")


func test_the_plot_holds_the_track() -> void:
	check_equal(WalkView.reach(PackedVector2Array(), Vector2.ZERO), WalkView.SMALLEST_REACH_M, "nothing walked")
	check(WalkView.reach(PackedVector2Array([Vector2.ZERO]), Vector2(3, 4)) > 5.0, "five metres away")
	check_equal(WalkView.grid_step(0.3), 0.1, "near")
	check_equal(WalkView.grid_step(4.0), 1.0, "far")


func test_ahead_is_up_and_left_is_left() -> void:
	var middle := Vector2(100, 100)
	check_equal(WalkView.to_plot(Vector2(1, 0), Vector2.ZERO, middle, 10.0), Vector2(100, 90), "ahead")
	check_equal(WalkView.to_plot(Vector2(0, 1), Vector2.ZERO, middle, 10.0), Vector2(90, 100), "left")

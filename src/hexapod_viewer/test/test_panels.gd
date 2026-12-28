extends "res://test/suite.gd"
## The panels by themselves, without a window: what they say for what they are given.

const Attitude := preload("res://attitude.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const GyroGraph := preload("res://gyro_graph.gd")
const GyroPanel := preload("res://gyro_panel.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const PictureOverlay := preload("res://picture_overlay.gd")
const PictureState := preload("res://picture_state.gd")
const RobotPanel := preload("res://robot_panel.gd")
const ServoPanel := preload("res://servo_panel.gd")
const TelemetryPanel := preload("res://telemetry_panel.gd")
const VideoPanel := preload("res://video_panel.gd")

const HEARD_MS := 1000
const OLD_MS := HEARD_MS + 5000
const NOTHING := Labels.NOT_AVAILABLE


func _data(feed: String) -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text(feed + ".json"))["data"]


func _refreshed(video: VideoPanel, now_ms: int, state := PictureState.LIVE, tilt: Variant = null) -> Dictionary:
	video.refresh(now_ms, "/picture", state, 40.0, 30.0, tilt)
	return video.shown()


func test_servo_bars_need_a_recent_pose() -> void:
	var servo := ServoPanel.new()
	servo.take_joints(_data("joints"), HEARD_MS)
	servo.refresh(HEARD_MS)
	check_equal(servo.shown()["L_front"]["femur"], NOTHING, "nobody said how old the pose is")
	servo.take_status({"joint_command_age_s": -1.0}, HEARD_MS)
	servo.refresh(HEARD_MS)
	check_equal(servo.shown()["L_front"]["femur"], NOTHING, "no pose was ever sent")
	servo.take_status(_data("status"), HEARD_MS)
	servo.refresh(HEARD_MS)
	check_equal(servo.shown()["L_front"], {"coxa": "10 %", "femur": "90 %", "tibia": "50 %"}, "a recent one")
	check_equal(servo.shown().size(), 6, "legs")
	servo.refresh(OLD_MS)
	check_equal(servo.shown()["L_front"]["femur"], NOTHING, "the topic went silent")
	servo.free()


func test_telemetry_says_only_what_somebody_measures() -> void:
	var telemetry := TelemetryPanel.new()
	telemetry.refresh(HEARD_MS)
	for reading: String in telemetry.shown().values():
		check_equal(reading, NOTHING, "before anything came")
	telemetry.take_status(_data("status"), HEARD_MS)
	telemetry.take_motion(_data("motion"), HEARD_MS)
	telemetry.refresh(HEARD_MS)
	var said := telemetry.shown()
	check_equal([said["state"], said["servo_cycle"], said["camera"]], [Labels.ARMED, "20.0 Hz", "30.0 fps"], "readings")
	check_equal([said["network"], said["battery"], said["cpu"]], [NOTHING, NOTHING, NOTHING], "no source")
	telemetry.refresh(HEARD_MS + TelemetryPanel.STATE_LIMIT_MS)
	check_equal(telemetry.shown()["state"], NOTHING, "armed is not shown from memory")
	telemetry.take_motion({"enabled": "yes"}, OLD_MS)
	telemetry.refresh(OLD_MS)
	check_equal(telemetry.shown()["state"], NOTHING, "no truth value")
	check_equal(telemetry.shown()["camera"], NOTHING, "the status went silent")
	telemetry.free()


func test_a_rate_of_a_topic_never_heard_is_not_zero() -> void:
	check_equal(TelemetryPanel.rate_text({"r": 0.0, "a": -1.0}, "r", "a", "%.1f"), "", "never heard")
	check_equal(TelemetryPanel.rate_text({"r": 0.0, "a": 6.0}, "r", "a", "%.1f"), "", "long ago")
	check_equal(TelemetryPanel.rate_text({"r": 0.0, "a": 2.0}, "r", "a", "%.1f"), "0.0", "it has just stopped")


func test_gyroscope_with_and_without_data() -> void:
	var gyro := GyroPanel.new()
	gyro.refresh(HEARD_MS, "")
	var said := gyro.shown()
	check_equal([said["no_data"], said["roll"], said["gyro_z"]], [true, NOTHING, NOTHING], "the IMU is off")
	gyro.take_gyro(_data("gyro"), HEARD_MS)
	gyro.take_accel(_data("accel"), HEARD_MS)
	gyro.refresh(HEARD_MS, "")
	said = gyro.shown()
	check_equal([said["no_data"], said["roll"], said["pitch"], said["gyro_z"]], [false, "+10.0°", "+5.0°", "+20.1 °/s"], "readings")
	gyro.refresh(OLD_MS, "")
	check_equal(gyro.shown()["no_data"], true, "it went silent")
	gyro.free()


func test_the_scale_of_the_graph_holds_the_largest() -> void:
	check_equal(GyroGraph.scale_for(0.0), 10.0, "still")
	check_equal(GyroGraph.scale_for(11.0), 50.0, "moving")
	check_equal(GyroGraph.scale_for(99999.0), 2000.0, "more than the sensor can say")


func test_the_horizon_of_a_level_camera_is_in_the_middle() -> void:
	var on := Rect2(100, 50, 640, 480)
	var level := PictureOverlay.horizon(Vector2.ZERO, on)
	check(level.origin.is_equal_approx(on.get_center()), "place %s" % level.origin)
	check(is_zero_approx(level.get_rotation()), "turn")


func test_the_front_up_takes_the_horizon_down_as_the_lens_sees_it() -> void:
	var on := Rect2(0, 0, 640, 480)
	# fy of the camera_info the field of view was read from.
	var expected := 381.8 * tan(deg_to_rad(5.0))
	var up := PictureOverlay.horizon(Vector2(0, 5), on)
	check(absf(up.origin.y - 240 - expected) < 0.2 and up.origin.x == 320, "5 degrees up: %s" % up.origin)
	check(PictureOverlay.horizon(Vector2(0, -5), on).origin.y < 240, "down")
	var edge := PictureOverlay.horizon(Vector2(0, PictureOverlay.FIELD_OF_VIEW_DEGREES / 2), on)
	check(absf(edge.origin.y - 480) < 0.01, "half the field of view is the edge of the picture")
	var half := PictureOverlay.horizon(Vector2(0, 5), Rect2(0, 0, 320, 240))
	check(absf(half.origin.y - 120 - expected / 2) < 0.2, "on a picture shown half as large")


# With the right side down the right end of the horizon is the higher one.
func test_the_right_side_down_lifts_the_right_end_of_the_horizon() -> void:
	var on := Rect2(0, 0, 640, 480)
	var turned := PictureOverlay.horizon(Vector2(10, 0), on)
	check((turned * Vector2(100, 0)).y < (turned * Vector2(-100, 0)).y, "right end above the left")
	check(is_equal_approx(turned.get_rotation(), deg_to_rad(-10.0)), "by as much")


# Every point that is level with the camera is on the line: at right angles to the acceleration.
func test_the_horizon_is_where_the_recorded_sample_has_it() -> void:
	var up: Vector3 = JsonValues.axes(_data("accel"))
	var line := PictureOverlay.horizon(Attitude.tilt(up), Rect2(0, 0, 640, 480))
	for along: float in [-200.0, 0.0, 200.0]:
		var pixel := line * Vector2(along, 0)
		var ray := Vector3(pixel.x - 320, pixel.y - 240, 381.8)
		check(absf(ray.normalized().dot(up.normalized())) < 0.001, "at %s" % pixel)


func test_the_window_says_whose_tilt_it_is() -> void:
	check(Labels.ROLL.contains("camera") and Labels.PITCH.contains("camera"), "not the body")
	check(Labels.GYROSCOPE_NOTE.contains("not yaw") and Labels.GYROSCOPE_NOTE.contains("unconfirmed"), "note")
	check(Labels.VIDEO_NOTE.contains("horizon") and Labels.VIDEO_NOTE.contains("unconfirmed"), "over the picture")


func test_obstacles_lie_on_the_shown_picture() -> void:
	var on := Rect2(100, 0, 640, 480)
	var boxes := PictureOverlay.boxes(_data("obstacles"), on)
	check_equal(boxes.size(), 2, "cells")
	var first: Rect2 = boxes[0][0]
	check(first.position.is_equal_approx(Vector2(100 + 318 * 640 / 424.0, 240)), "corner %s" % first.position)
	check(first.size.is_equal_approx(Vector2(53 * 640 / 424.0, 80)), "size %s" % first.size)
	check_equal(boxes[0][1], 0.53, "distance")


func test_obstacles_that_make_no_sense_are_not_drawn() -> void:
	var on := Rect2(0, 0, 640, 480)
	var short := _data("obstacles")
	short["distance_m"].pop_back()
	check_equal(PictureOverlay.boxes(short, on), [], "one distance too few")
	var holed := _data("obstacles")
	holed["distance_m"][0] = null
	check_equal(PictureOverlay.boxes(holed, on).size(), 1, "one distance unknown")
	var shapeless := _data("obstacles")
	shapeless["image_width"] = 0.0
	check_equal(PictureOverlay.boxes(shapeless, on), [], "of a picture without a size")
	check_equal(PictureOverlay.boxes({}, on), [], "none")


func test_layers_follow_their_sources() -> void:
	var video := VideoPanel.new()
	check_equal(_refreshed(video, HEARD_MS)["layers"], [], "nothing came")
	video.take_hud(_data("hud"), HEARD_MS)
	video.take_obstacles(_data("obstacles"), HEARD_MS)
	var said := _refreshed(video, HEARD_MS, PictureState.LIVE, Vector2.ZERO)
	check_equal(said["layers"], [Labels.LAYER_TELEMETRY, Labels.LAYER_GYROSCOPE, Labels.LAYER_OBSTACLES], "layers")
	check_equal([said["obstacles"], said["horizon"]], [["0.53 m", "0.52 m"], true], "drawn")
	check(said["hud"].begins_with("ARMED\n"), "text")
	check_equal(_refreshed(video, HEARD_MS, PictureState.NOT_LIVE)["obstacles"], [], "not over an old picture")
	check_equal(_refreshed(video, HEARD_MS + VideoPanel.OBSTACLE_LIMIT_MS)["obstacles"], [], "old obstacles are not drawn")
	check_equal(_refreshed(video, OLD_MS)["layers"], [], "all silent")
	for layer: String in [Labels.LAYER_DEPTH, Labels.LAYER_INFRARED]:
		check(video._buttons[layer].disabled, "%s is disabled" % layer)
		check_equal(video._buttons[layer].tooltip_text, "not available", "%s says why" % layer)
	video.free()


func test_a_layer_can_be_switched_off() -> void:
	var video := VideoPanel.new()
	video.take_hud(_data("hud"), HEARD_MS)
	video.take_obstacles(_data("obstacles"), HEARD_MS)
	video._buttons[Labels.LAYER_OBSTACLES].button_pressed = false
	video._buttons[Labels.LAYER_TELEMETRY].button_pressed = false
	var said := _refreshed(video, HEARD_MS)
	check_equal([said["obstacles"], said["hud"]], [[], ""], "both off")
	video.free()


func test_another_size_of_picture_makes_another_texture() -> void:
	var video := VideoPanel.new()
	for size: Vector2i in [Vector2i(64, 48), Vector2i(64, 48), Vector2i(32, 48), Vector2i(128, 72)]:
		video.show_picture(Image.create_empty(size.x, size.y, false, Image.FORMAT_RGB8))
		check_equal(Vector2i(video.picture_texture.get_size()), size, "texture")
		check_equal(Vector2i(video._overlay._picture), size, "overlay")
	video.show_picture(Image.create_empty(128, 72, false, Image.FORMAT_L8))
	check_equal(video.picture_texture.get_format(), Image.FORMAT_L8, "another format")
	video.free()


func test_the_walk_plot() -> void:
	var robot := RobotPanel.new()
	robot.take_track(_data("track"), HEARD_MS)
	check(not robot.has_path(HEARD_MS), "a track without a robot has no middle")
	robot.take_gait(_data("gait"), HEARD_MS)
	robot.refresh(HEARD_MS)
	check(robot.has_feet(HEARD_MS) and robot.has_path(HEARD_MS), "both")
	check_equal(robot.shown()["track"].size(), 3, "track")
	robot.refresh(OLD_MS)
	check(not robot.has_feet(OLD_MS), "silent")
	check_equal(robot.shown()["pose"], {}, "nothing is drawn")
	robot.free()

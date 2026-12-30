extends "res://test/suite.gd"
## The panels by themselves, without a window: what they say for what they are given.

# The engine spells it so. cspell:ignore colors

const Attitude := preload("res://attitude.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const GyroGraph := preload("res://gyro_graph.gd")
const GyroPanel := preload("res://gyro_panel.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const PictureDecoder := preload("res://picture_decoder.gd")
const PictureOverlay := preload("res://picture_overlay.gd")
const PictureState := preload("res://picture_state.gd")
const RobotPanel := preload("res://robot_panel.gd")
const ServoPanel := preload("res://servo_panel.gd")
const TelemetryPanel := preload("res://telemetry_panel.gd")
const VideoPanel := preload("res://video_panel.gd")

const HEARD_MS := 1000
const OLD_MS := HEARD_MS + 5000
const NOTHING := Labels.NOT_AVAILABLE
## What the hello says of the depth.
const ENDS := {"near_m": 0.3, "far_m": 4.0}
const JPEG_TOLERANCE := 0.15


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
	check(Labels.NOTE_HORIZON.contains("horizon") and Labels.NOTE_HORIZON.contains("unconfirmed"), "over the picture")


func test_obstacles_lie_on_the_shown_picture() -> void:
	var on := Rect2(100, 0, 640, 480)
	var boxes := PictureOverlay.boxes(_data("obstacles"), on)
	check_equal(boxes.size(), 2, "cells")
	var first: Rect2 = boxes[0][0]
	check(first.position.is_equal_approx(Vector2(100 + 240 * 640 / 320.0, 240)), "corner %s" % first.position)
	check(first.size.is_equal_approx(Vector2(40 * 640 / 320.0, 80)), "size %s" % first.size)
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
		video.set_available(layer, true)
		check(not video._buttons[layer].disabled, "%s can be switched on" % layer)
		check(not video.is_shown(layer), "%s is off until somebody does" % layer)
	video.free()


# The D455 at rest on 28 December 2026: in one start of the camera as it should be, in the next
# with everything doubled, a fault of the accelerometer described in doc/vision.md.
const ACCEL_AT_REST := {"x": -0.369, "y": -9.341, "z": 0.156}
const ACCEL_DOUBLED := {"x": -0.876, "y": -19.009, "z": 0.355}


func test_the_gyroscope_layer_is_there_while_both_feeds_are_fresh() -> void:
	var gyro := GyroPanel.new()
	var video := VideoPanel.new()
	gyro.take_gyro(_data("gyro"), HEARD_MS)
	gyro.take_accel(ACCEL_AT_REST, HEARD_MS)
	gyro.refresh(HEARD_MS, "")
	var said := gyro.shown()
	check_equal([said["roll"], said["pitch"], said["no_data"]], ["+2.3°", "+1.0°", false], "the panel")
	var layers := _refreshed(video, HEARD_MS, PictureState.LIVE, gyro.tilt(HEARD_MS))
	check(layers["layers"].has(Labels.LAYER_GYROSCOPE), "the layer can be switched")
	check(not video._buttons[Labels.LAYER_GYROSCOPE].disabled, "its button")
	check_equal(layers["horizon"], true, "and is on from the start")
	gyro.free()
	video.free()


func test_a_doubled_accelerometer_gives_no_tilt_and_leaves_the_gyroscope() -> void:
	var gyro := GyroPanel.new()
	var video := VideoPanel.new()
	gyro.take_gyro(_data("gyro"), HEARD_MS)
	gyro.take_accel(ACCEL_DOUBLED, HEARD_MS)
	gyro.refresh(HEARD_MS, "")
	var said := gyro.shown()
	check_equal([said["roll"], said["pitch"], said["gyro_z"]], [NOTHING, NOTHING, "+20.1 °/s"], "the panel")
	var layers := _refreshed(video, HEARD_MS, PictureState.LIVE, gyro.tilt(HEARD_MS))
	check_equal([layers["layers"].has(Labels.LAYER_GYROSCOPE), layers["horizon"]], [false, false], "no horizon")
	gyro.free()
	video.free()


# The picture of the sample, the depth of the gateway, and the layer on.
func _with_depth() -> VideoPanel:
	var video := VideoPanel.new()
	video.set_available(Labels.LAYER_DEPTH, true)
	video.set_available(Labels.LAYER_INFRARED, true)
	video._buttons[Labels.LAYER_DEPTH].button_pressed = true
	video.show_picture(PictureDecoder.decode(Fixtures.bytes("sample.jpg")))
	video.show_depth(PictureDecoder.decode(Fixtures.bytes("sample_depth.jpg")))
	video.refresh_depth(PictureState.LIVE, 40.0, ENDS)
	return video


func test_the_depth_lies_over_the_picture_with_its_legend() -> void:
	var video := VideoPanel.new()
	check_equal(_refreshed(video, HEARD_MS)["legend"], [], "no legend without the layer")
	video.free()
	video = _with_depth()
	var said := _refreshed(video, HEARD_MS)
	check_equal([said["depth"], said["legend"]], [true, ["0.30 m", "4.00 m", ""]], "on")
	check(said["note"].contains("not aligned"), "the note says so")
	check_equal(video._overlay._depth_opacity, 0.6, "opacity at first")
	check_equal(video._overlay._picture, Vector2(64, 48), "in the place of the colour picture")
	video._opacity.value = 25.0
	_refreshed(video, HEARD_MS)
	check_equal([video._overlay._depth_opacity, video._opacity_label.text], [0.25, "25 %"], "opacity")
	video._buttons[Labels.LAYER_DEPTH].button_pressed = false
	said = _refreshed(video, HEARD_MS)
	check_equal([said["depth"], said["legend"]], [false, []], "off")
	check(video.depth_texture == null, "nothing is kept to be shown later")
	video.free()


# The note is about the obstacles as well, so it does not wait for the layer.
func test_the_note_says_whether_the_depth_is_aligned() -> void:
	var aligned := ENDS.merged({"aligned_to": "colour"})
	var video := VideoPanel.new()
	video.refresh_depth(PictureState.NO_DATA, NAN, ENDS)
	check(video._note.text.contains(Labels.NOTE_OVER_COLOUR), "an older gateway, or with the alignment off")
	video.refresh_depth(PictureState.NO_DATA, NAN, aligned)
	check(video._note.text.contains(Labels.NOTE_ALIGNED), "the obstacles alone")
	video.free()
	video = _with_depth()
	video.refresh_depth(PictureState.LIVE, 40.0, aligned)
	check(video._note.text.contains(Labels.NOTE_ALIGNED), "with the depth over the colour picture")
	check(video._note.text.contains(Labels.NOTE_HORIZON), "the horizon is as rough as before")
	video.arrange(false, false, true, 1400.0)
	check_equal(video._note.text, Labels.NOTE_SHORT_ALIGNED, "in one line")
	video._buttons[Labels.LAYER_INFRARED].button_pressed = true
	check_equal(video._note.text, Labels.NOTE_SHORT_INFRARED_APART, "over an infrared of an older gateway, in one line")
	check(video._note.tooltip_text.contains(Labels.NOTE_INFRARED_APART), "and whole")
	video.refresh_depth(PictureState.LIVE, 40.0, {"aligned_to": "infrared"})
	check_equal(video._note.text, Labels.NOTE_SHORT_INFRARED, "aligned to something else is not to the colour")
	video.free()


# Depth and obstacles lie on the infrared picture when both are as their lens saw them, and when both are laid
# over the colour one. With one of each they do not.
func test_the_note_over_the_infrared_says_what_lies_on_it() -> void:
	var video := _with_depth()
	video._buttons[Labels.LAYER_INFRARED].button_pressed = true
	for case: Array in [
		["", "", Labels.NOTE_INFRARED, PictureOverlay.INFRARED_FIELD_OF_VIEW_DEGREES],
		["colour", "colour", Labels.NOTE_INFRARED_ALIGNED, PictureOverlay.FIELD_OF_VIEW_DEGREES],
		["colour", "", Labels.NOTE_INFRARED_APART, PictureOverlay.INFRARED_FIELD_OF_VIEW_DEGREES],
		["", "colour", Labels.NOTE_INFRARED_APART, PictureOverlay.FIELD_OF_VIEW_DEGREES],
	]:
		video.refresh_depth(PictureState.LIVE, 40.0, {"aligned_to": case[0]})
		video.refresh_infrared({"aligned_to": case[1]})
		var which := "depth to '%s', infrared to '%s'" % [case[0], case[1]]
		check(video._note.text.begins_with(case[2]), which)
		check_equal(video._overlay.field_of_view, case[3], "the lens of the horizon: " + which)
	check(Labels.NOTE_INFRARED_ALIGNED.contains("Violet"), "a hole is explained")
	check(not Labels.NOTE_INFRARED_ALIGNED.contains("approximate"), "and nothing is called rough that is not")
	video._buttons[Labels.LAYER_INFRARED].button_pressed = false
	check(not video._note.text.contains("Violet"), "the colour picture has no holes")
	check_equal(video._overlay.field_of_view, PictureOverlay.FIELD_OF_VIEW_DEGREES, "nor another lens")
	video.free()


func test_old_depth_is_not_shown_as_live() -> void:
	var video := _with_depth()
	video.refresh_depth(PictureState.NOT_LIVE, 1500.0, ENDS)
	var said := _refreshed(video, HEARD_MS)
	check_equal([said["depth"], said["legend"][2]], [false, "NOT LIVE · 1.50 s"], "too old")
	video.refresh_depth(PictureState.NO_DATA, NAN, {})
	said = _refreshed(video, HEARD_MS)
	check_equal([said["depth"], said["legend"]], [false, [NOTHING, NOTHING, "NO DATA"]], "none, and no ends")
	video.refresh_depth(PictureState.LIVE, 40.0, ENDS)
	check_equal(_refreshed(video, HEARD_MS)["depth"], true, "live again")
	check_equal(_refreshed(video, HEARD_MS, PictureState.NOT_LIVE)["depth"], false, "not over an old picture")
	video.free()


func test_the_infrared_takes_the_place_of_the_colour() -> void:
	var video := _with_depth()
	video._buttons[Labels.LAYER_INFRARED].button_pressed = true
	check(video.picture_texture == null, "the colour picture is gone at once")
	video.show_picture(PictureDecoder.decode(Fixtures.bytes("sample_infrared.jpg")))
	video.refresh_depth(PictureState.LIVE, 40.0, ENDS)
	var said := _refreshed(video, HEARD_MS)
	check(said["caption"].contains("32×24"), said["caption"])
	check_equal(said["depth"], true, "the depth lies over it")
	check(said["note"].contains("instead of the colour one") and said["note"].contains("pixel on pixel"), "the note")
	check_equal(video._overlay.field_of_view, PictureOverlay.INFRARED_FIELD_OF_VIEW_DEGREES, "the lens of the horizon")
	video._buttons[Labels.LAYER_INFRARED].button_pressed = false
	check(video.picture_texture == null, "and it goes with its layer")
	check_equal(video._overlay.field_of_view, PictureOverlay.FIELD_OF_VIEW_DEGREES, "the lens of the colour picture")
	video.free()


# Between two sizes, and between grey and colour, which the decoder gives in two formats.
func test_the_depth_can_change_its_size() -> void:
	var video := _with_depth()
	for name in ["sample.jpg", "sample_infrared.jpg", "sample_depth.jpg", "sample_depth.jpg"]:
		var image := PictureDecoder.decode(Fixtures.bytes(name))
		video.show_depth(image)
		check_equal(Vector2i(video.depth_texture.get_size()), image.get_size(), name)
		check_equal(video.depth_texture.get_format(), image.get_format(), name)
	video.free()


# The recorded sample runs from near to far, and has no data in its lower left quarter.
func test_the_legend_has_the_colours_of_the_picture() -> void:
	var image := PictureDecoder.decode(Fixtures.bytes("sample_depth.jpg"))
	var ramp := Gradient.new()
	ramp.offsets = PackedFloat32Array(Palette.DEPTH_STOPS)
	ramp.colors = PackedColorArray(Palette.DEPTH_RAMP)
	for column in [1, 8, 16, 23, 30]:
		var got := image.get_pixel(column, 4)
		var expected := ramp.sample(column / 31.0)
		var difference := maxf(absf(got.r - expected.r), maxf(absf(got.g - expected.g), absf(got.b - expected.b)))
		check(difference < JPEG_TOLERANCE, "column %d is %s, expected %s" % [column, got, expected])
	check(image.get_pixel(4, 20).get_luminance() < 0.05, "no data is black")
	check_equal(Palette.DEPTH_NO_DATA, Color.BLACK, "in the legend too")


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


func test_the_model_says_what_it_shows() -> void:
	var robot := RobotPanel.new()
	robot.refresh(HEARD_MS)
	check_equal([robot.shown()["model"], robot.shown()["degrees"]], [Labels.NO_DATA, {}], "nothing came")
	check_equal(robot._view._picture.modulate, Color.WHITE, "in full light: the words say that it is not live")
	robot.take_joints(_data("joints"), HEARD_MS)
	robot.take_status(_data("status"), HEARD_MS)
	robot.refresh(HEARD_MS)
	check_equal([robot.shown()["model"], robot.shown()["degrees"]["R_back_tibia_jnt"]], ["", 0.0], "the pose as commanded")
	robot.refresh(OLD_MS)
	check_equal([robot.shown()["model"], robot.shown()["degrees"].size()], [Labels.NOT_LIVE, 18], "the last pose")
	check_equal(robot._view._picture.modulate, Color.WHITE, "and still in full light")
	robot.take_status({"joint_command_age_s": -1.0}, OLD_MS)
	robot.refresh(OLD_MS)
	check_equal([robot.shown()["model"], robot.shown()["degrees"]], [Labels.NO_DATA, {}], "never commanded")
	var skeleton: Skeleton3D = robot._view._skeleton
	for bone: int in robot._view._bones.values():
		check(skeleton.get_bone_pose_rotation(bone).is_equal_approx(skeleton.get_bone_rest(bone).basis.get_rotation_quaternion()),
				"%s is back at rest" % skeleton.get_bone_name(bone))
	robot.free()


func test_a_small_video_keeps_every_layer() -> void:
	var video := VideoPanel.new()
	video.arrange(false, false, true, 1400.0)
	for layer in VideoPanel.LAYERS:
		video.set_available(layer, true)
		check(not video._buttons[layer].disabled and video._buttons[layer].visible, "%s can be pressed" % layer)
	check(not video._note.text.contains("\n") and video._note.tooltip_text.contains(Labels.NOTE_HORIZON), "one line, and the whole behind it")
	video._buttons[Labels.LAYER_DEPTH].button_pressed = true
	check(video._legend.visible and video._opacity.editable, "with the scale of the depth")
	check_equal(video._note.text, Labels.NOTE_SHORT_DEPTH, "note")
	video.arrange(false, false, false, 1400.0)
	check(video._note.text.contains(Labels.NOTE_DEPTH_OVER_COLOUR) and video._note.tooltip_text.is_empty(), "large again")
	video.free()


func test_a_layer_drawn_in_a_panel_that_is_left_out_cannot_be_pressed() -> void:
	var video := VideoPanel.new()
	var path: Button = video._buttons[Labels.LAYER_PATH]
	video.set_available(Labels.LAYER_PATH, true)
	video.set_in_layout([Labels.LAYER_PATH], false)
	check_equal([path.disabled, path.tooltip_text], [true, Labels.LAYER_NOT_IN_LAYOUT], "left out")
	video.set_available(Labels.LAYER_PATH, false)
	video.set_in_layout([Labels.LAYER_PATH], true)
	check_equal([path.disabled, path.tooltip_text], [true, Labels.LAYER_NOT_AVAILABLE], "there, and nothing comes")
	video.set_available(Labels.LAYER_PATH, true)
	check_equal([path.disabled, path.tooltip_text], [false, ""], "there")
	video.free()


func test_essential_telemetry_is_what_is_measured() -> void:
	var telemetry := TelemetryPanel.new()
	telemetry.arrange(false, true)
	check_equal([telemetry._state.visible, telemetry._servo_cycle.visible, telemetry._camera.visible], [true, true, true], "kept")
	check_equal([telemetry._battery.visible, telemetry._network.visible, telemetry._cpu.visible], [false, false, false], "n/a")
	telemetry.arrange(false, false)
	check(telemetry._battery.visible and telemetry._battery_graph.visible, "all of it again")
	telemetry.free()

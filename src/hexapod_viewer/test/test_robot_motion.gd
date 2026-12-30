extends "res://test/suite.gd"
## The 3D robot goes over the ground as its walk does. walk_recorded.jsonl is what the gateway sent, and
## when, while the real gait, model, bridge and dashboard nodes walked by a scripted joypad.

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const Labels := preload("res://labels.gd")
const Orbit := preload("res://orbit.gd")
const RobotModel := preload("res://robot_model.gd")
const RobotMotion := preload("res://robot_motion.gd")
const RobotPanel := preload("res://robot_panel.gd")
const RobotView := preload("res://robot_view.gd")
const ServoActivation := preload("res://servo_activation.gd")
const Urdf := preload("res://test/urdf.gd")
const WalkPlace := preload("res://walk_place.gd")
const WalkView := preload("res://walk_view.gd")

const RECORDED := "res://test/walk_recorded.jsonl"
const LEGS_LUA := "../hexapod_model/config/legs.lua"
## Of a foot that stands, from the first picture of its stand to the last.
const MOST_SLIDE_M := 0.004
const MOST_ABOVE_GROUND_M := 0.003
const PICTURE_MS := 16
const NOW_MS := 5000


func _gait(changes := {}) -> Dictionary:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("gait.json"))["data"].duplicate()
	data.merge({"base_x": 0.0, "base_y": 0.0, "base_yaw": 0.0, "body_z": 0.0, "body_roll": 0.0, "body_pitch": 0.0, "body_yaw": 0.0}, true)
	data.merge(changes, true)
	return data


func _rest() -> Dictionary:
	var degrees := {}
	for joint in RobotModel.joints():
		degrees[joint] = 90.0
	return degrees


static func _recorded() -> Array:
	var messages := []
	for line in FileAccess.get_file_as_string(RECORDED).split("\n", false):
		messages.append(JSON.parse_string(line))
	return messages


## The walk has x ahead, y left and z up.
func test_the_axes_of_the_base() -> void:
	var place := WalkPlace.of(_gait({"base_x": 2.0, "base_y": 1.0, "base_yaw": PI / 2}))
	var ground := WalkPlace.ground(place)
	check(ground.origin.is_equal_approx(Vector3(2, 0, -1)), "ahead and to the left: %s" % ground.origin)
	check((ground.basis * Vector3.RIGHT).is_equal_approx(Vector3.FORWARD), "turned to the left, ahead is where left was")
	check(WalkPlace.of(_gait({"base_x": null})).is_empty(), "half a place is none")


## As hexapod_msgs/GaitState says: up, x ahead, y left, z up.
func test_the_axes_of_the_body() -> void:
	var body := func(changes: Dictionary) -> Transform3D: return WalkPlace.body(WalkPlace.of(_gait(changes)))
	var hips := RobotModel.HIPS
	check(body.call({}).is_equal_approx(Transform3D.IDENTITY), "at rest it stands as it was exported")
	check((body.call({"body_z": 0.03}) * hips).is_equal_approx(hips + Vector3.UP * 0.03), "up")
	var rolled: Transform3D = body.call({"body_roll": 0.1})
	check((rolled * (hips + Vector3.FORWARD * 0.1)).y > hips.y + 0.005, "roll about ahead lifts the left side")
	var pitched: Transform3D = body.call({"body_pitch": 0.1})
	check((pitched * (hips + Vector3.RIGHT * 0.1)).y < hips.y - 0.005, "pitch about left lowers the front")
	var twisted: Transform3D = body.call({"body_yaw": 0.1})
	check((twisted * (hips + Vector3.RIGHT * 0.1)).z < hips.z - 0.005, "yaw turns to the left")
	for move: Transform3D in [rolled, pitched, twisted]:
		check((move * WalkPlace.PIVOT).is_equal_approx(WalkPlace.PIVOT), "each turns about the pivot")


func test_the_pivot_is_that_of_the_solver() -> void:
	var legs := FileAccess.get_file_as_string(ProjectSettings.globalize_path("res://").path_join(LEGS_LUA))
	var line := RegEx.create_from_string("pivot_z\\s*=\\s*(-?[0-9.]+)").search(legs)
	check(line != null, "pivot_z of legs.lua")
	var pivot := RobotModel.HIPS + Vector3.UP * (line.get_string(1).to_float() if line != null else NAN)
	check(WalkPlace.PIVOT.is_equal_approx(pivot), "%s, legs.lua has %s" % [WalkPlace.PIVOT, pivot])


## In the words of hexapod_msgs/GaitState: first by body_roll about x, then by body_yaw about z, then by
## body_pitch about y, and the axes are those of the base throughout.
func test_the_order_of_the_turns_is_that_of_the_solver() -> void:
	var out := Vector3(0.1, 0.02, 0.05)
	var turned := out.rotated(Vector3.RIGHT, 0.3).rotated(Vector3.UP, 0.4).rotated(Vector3.FORWARD, 0.5)
	var body := WalkPlace.body(WalkPlace.of(_gait({"body_roll": 0.3, "body_yaw": 0.4, "body_pitch": 0.5, "body_z": 0.01})))
	var expected := WalkPlace.PIVOT + turned + Vector3.UP * 0.01
	check((body * (WalkPlace.PIVOT + out)).is_equal_approx(expected), "%s, expected %s" % [body * (WalkPlace.PIVOT + out), expected])


func test_a_foot_is_where_the_urdf_has_it() -> void:
	var urdf := Urdf.new()
	for angles: Array in [[90, 90, 90], [120, 60, 130], [60, 150, 20]]:
		for leg in ServoActivation.LEGS:
			var degrees := {}
			for part in 3:
				degrees[RobotModel.joint_of(leg, ServoActivation.PARTS[part])] = float(angles[part])
			var expected := RobotModel.HIPS + urdf.leg(leg, angles.map(func(a: float) -> float: return deg_to_rad(a - 90.0)))[2]
			var foot := RobotModel.foot_of(leg, degrees)
			check(foot.distance_to(expected) < 0.0015, "%s at %s: %s, the URDF has %s" % [leg, angles, foot, expected])


## The one that matters: what is drawn, in the pictures between the messages too.
func test_a_foot_that_stands_does_not_slide() -> void:
	var panel := RobotPanel.new()
	var view: RobotView = panel._view
	var messages := _recorded()
	check(messages.size() > 200, "a recording")
	var next := 0
	var now_ms := 0
	var stands: Array = [{}, {}, {}, {}, {}, {}]
	var slid := 0.0
	var off_ground := 0.0
	var steps := 0
	var way := 0.0
	var furthest_body := 0.0
	var last := Vector3.ZERO
	while next < messages.size():
		now_ms += PICTURE_MS
		while next < messages.size() and messages[next]["at_ms"] <= now_ms:
			_give(panel, messages[next]["topic"], messages[next]["data"], now_ms)
			next += 1
		if now_ms % (PICTURE_MS * 6) == 0:
			_give(panel, "status", {"joint_command_age_s": 0.0}, now_ms)
			panel.refresh(now_ms)
		panel.move(now_ms, PICTURE_MS / 1000.0)
		if view._shown_degrees.is_empty() or not panel._motion.frame(now_ms)["place"].has("feet"):
			continue
		var place: Dictionary = panel._motion.frame(now_ms)["place"]
		furthest_body = maxf(furthest_body, absf(place["roll"]) + absf(place["pitch"]) + absf(place["twist"]))
		way += last.distance_to(view._place)
		last = view._place
		for i in 6:
			if place["lifted"][i] or place["feet"][i].y > 0.0005:
				stands[i] = {}
				continue
			var foot: Vector3 = view._model.transform * RobotModel.foot_of(ServoActivation.LEGS[i], view._shown_degrees)
			off_ground = maxf(off_ground, absf(foot.y))
			if stands[i].is_empty():
				stands[i] = {"at": foot}
				steps += 1
			slid = maxf(slid, Vector2(foot.x - stands[i]["at"].x, foot.z - stands[i]["at"].z).length())
	print("test_robot_motion: %d stands on %.2f m, most slide %.1f mm, most off the ground %.1f mm, turns %.2f rad"
			% [steps, way, slid * 1000, off_ground * 1000, furthest_body])
	check(steps > 20 and way > 0.3 and furthest_body > 0.1, "it walked, and moved its body")
	check(slid < MOST_SLIDE_M, "a foot slid %.1f mm" % (slid * 1000))
	check(off_ground < MOST_ABOVE_GROUND_M, "a foot stood %.1f mm off the ground" % (off_ground * 1000))
	panel.free()


func _give(panel: RobotPanel, topic: String, data: Dictionary, now_ms: int) -> void:
	match topic:
		"gait":
			panel.take_gait(data, now_ms)
		"joints":
			panel.take_joints(data, now_ms)
		"motion":
			panel.take_motion(data, now_ms)
		"pose_source":
			panel.take_source(data, now_ms)
		"track":
			panel.take_track(data, now_ms)
		"status":
			panel.take_status(data, now_ms)


func _motion(source: Variant, is_armed: bool, now_ms := NOW_MS) -> RobotMotion:
	var motion := RobotMotion.new()
	motion.take_motion({"enabled": is_armed}, now_ms)
	if source != null:
		motion.take_source({"text": source}, now_ms)
	return motion


func test_the_body_moves_only_with_the_poses_of_the_walk() -> void:
	for source: Variant in ["maya", "none", null, "walk"]:
		var motion := _motion(source, true)
		motion.take_gait(_gait({"base_x": 0.05, "body_z": 0.03, "body_roll": 0.1}), NOW_MS)
		motion.step(_rest(), NOW_MS)
		var place: Dictionary = motion.frame(NOW_MS + RobotMotion.DELAY_MS)["place"]
		check_equal([place["up"], place["roll"]], [0.03, 0.1] if source == "walk" else [0.0, 0.0], "body with poses from %s" % source)
		check_equal(place["base"], Vector2(0.05, 0.0), "and the ground is that of the steps")
	var old := _motion("walk", true, NOW_MS - RobotMotion.BRIDGE_LIMIT_MS)
	old.take_gait(_gait({"body_z": 0.03}), NOW_MS)
	old.step(_rest(), NOW_MS)
	check_equal(old.frame(NOW_MS)["place"]["up"], 0.0, "a source that fell silent is none")


func test_a_stopped_robot_stays_while_the_walk_goes_on() -> void:
	var motion := _motion("walk", true)
	motion.take_gait(_gait({"base_x": 0.0, "walking": true}), NOW_MS)
	motion.step(_rest(), NOW_MS)
	check(not motion.is_apart(), "armed")
	motion.take_motion({"enabled": false}, NOW_MS)
	for i in range(1, 11):
		motion.take_gait(_gait({"base_x": 0.02 * i, "walking": true}), NOW_MS + 66 * i)
		motion.step(_rest(), NOW_MS + 66 * i)
	check_equal(motion.frame(NOW_MS + 2000)["place"]["base"], Vector2.ZERO, "its legs stand still, and so does it")
	check(motion.is_apart(), "and that is said")


## Back at zero: there at once, without a place in between.
func test_a_count_that_starts_again_is_no_sweep() -> void:
	var panel := RobotPanel.new()
	var view: RobotView = panel._view
	for i in 40:
		panel.take_motion({"enabled": true}, NOW_MS + 66 * i)
		panel.take_gait(_gait({"base_x": 1.0 + 0.01 * i}), NOW_MS + 66 * i)
	var at_ms := NOW_MS + 66 * 40 + RobotMotion.DELAY_MS
	panel.take_motion({"enabled": true}, at_ms)
	for i in 100:
		panel.move(at_ms, 0.1)
	check(absf(view._place.x - 1.39) < 0.001, "it walked: %s" % view._place)
	check(view._orbit.centre.is_equal_approx(view._place), "and the camera went along")
	var seen := {}
	for i in 12:
		panel.take_gait(_gait(), at_ms + 66 * i)
		for picture in 4:
			panel.move(at_ms + 66 * i + 16 * picture, 0.016)
			seen["%.2f" % view._place.x] = true
			seen["%.2f" % view._orbit.centre.x] = true
	check_equal(seen.keys(), ["1.39", "0.00"], "where the robot and the camera were")
	panel.free()


func test_without_a_walk_the_robot_stays_where_it_is() -> void:
	var panel := RobotPanel.new()
	panel.refresh(NOW_MS)
	check_equal(panel.shown()["place"], {"at": Vector3.ZERO, "said": Labels.NO_DATA}, "nothing came")
	panel.take_motion({"enabled": true}, NOW_MS)
	panel.take_gait(_gait({"base_x": 0.5}), NOW_MS)
	panel.refresh(NOW_MS)
	check_equal(panel.shown()["place"]["said"], Labels.PLACE_COUNTED, "it says where the place is from")
	panel.refresh(NOW_MS + 5000)
	panel.move(NOW_MS + 10000, 1.0)
	check_equal(panel.shown()["place"], {"at": Vector3(0.5, 0, 0), "said": Labels.NO_DATA}, "silent, and still there")
	check(not panel._view.ground._marks.visible, "no foot is marked on the ground")
	panel.free()


func test_the_camera_follows_with_the_turn_and_distance_of_the_user() -> void:
	var view := RobotView.new()
	view._orbit.drag(Vector2(50, 20))
	view._orbit.zoom(1.3)
	var before := view._camera.transform
	var place := WalkPlace.HOME.duplicate()
	place["base"] = Vector2(0.05, 0.02)
	view.show_place(place, 0, 0.05)
	var part := view._orbit.centre.x
	check(part > 0.0 and part < 0.05, "a part of the way at once: %s" % part)
	for i in 100:
		view.show_place(place, 0, 0.05)
	view._look()
	check(view._orbit.centre == Vector3(0.05, 0, -0.02), "and there in the end")
	check(view._camera.transform.basis.is_equal_approx(view._orbit.view().basis), "as the user turned it")
	check(before.basis.get_euler() != view._orbit.view().basis.get_euler(), "which is not as it opened")
	view._follow.button_pressed = false
	place["base"] = Vector2(0.09, 0.02)
	view.show_place(place, 1, 1.0)
	check_equal(view._orbit.centre, Vector3(0.05, 0, -0.02), "it stays when it is told to, also at a jump")
	view.reset_view()
	check_equal(view._orbit.centre, Vector3(0.09, 0, -0.02), "and the button finds the robot again")
	view.free()


func test_the_ground_goes_past() -> void:
	var view := RobotView.new()
	var place := WalkPlace.HOME.duplicate()
	place["base"] = Vector2(3.02, -7.0)
	view.show_place(place, 1, 0.0)
	var grid: Vector3 = view.ground._grid.position
	check(grid.distance_to(view._place) < 0.1, "the grid is around the robot")
	check(is_equal_approx(grid.x, 3.0) and is_equal_approx(grid.z, 7.0), "and its lines are where they were: %s" % grid)
	view.show_track(PackedVector2Array([Vector2.ZERO, Vector2(1, 0), Vector2(1, 2)]))
	var box: AABB = view.ground._track.mesh.get_aabb()
	check(box.grow(0.01).encloses(AABB(Vector3(0, 0, -2), Vector3(1, 0, 2))), "ahead is x, left is -z: %s" % box)
	view.show_track(PackedVector2Array())
	check(view.ground._track.mesh == null, "no track")
	view.take_studio_light(0.0)
	check(view._viewport.get_node("Walls").position == view._place, "the dark walls are around the camera, wherever it went")
	view.free()

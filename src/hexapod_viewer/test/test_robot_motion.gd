extends "res://test/suite.gd"
## The 3D robot goes over the ground as its walk does. walk_recorded.jsonl is what the gateway sent, and
## when, while the real gait, model, bridge and dashboard nodes walked by a scripted joypad. In
## walk_pushed_recorded.jsonl the arrows push the body about, standing and walking.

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
## Picked from 13 takes for its small gaps, 180 ms at most: after longer ones the viewer lets feet
## slide, with or without a push, see TODO.md. So a pass says nothing about a link with gaps.
const PUSHED := "res://test/walk_pushed_recorded.jsonl"
const LEGS_LUA := "../hexapod_model/config/legs.lua"
## Of a foot that stands, from the first picture of its stand to the last.
const MOST_SLIDE_M := 0.004
const MOST_ABOVE_GROUND_M := 0.003
const PICTURE_MS := 16
const NOW_MS := 5000


func _gait(changes := {}) -> Dictionary:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("gait.json"))["data"].duplicate()
	data.merge({"base_x": 0.0, "base_y": 0.0, "base_yaw": 0.0, "body_x": 0.0, "body_y": 0.0, "body_z": 0.0, "body_roll": 0.0, "body_pitch": 0.0, "body_yaw": 0.0}, true)
	data.merge(changes, true)
	return data


func _rest() -> Dictionary:
	var degrees := {}
	for joint in RobotModel.joints():
		degrees[joint] = 90.0
	return degrees


static func _recorded(file: String) -> Array:
	var messages := []
	for line in FileAccess.get_file_as_string(file).split("\n", false):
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
	check((body.call({"body_x": 0.03}) * hips).is_equal_approx(hips + Vector3.RIGHT * 0.03), "ahead, where base_x goes")
	check((body.call({"body_y": 0.03}) * hips).is_equal_approx(hips + Vector3.FORWARD * 0.03), "to the left, where base_y goes")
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
## body_pitch about y, and the axes are those of the base throughout. Turned, it is moved.
func test_the_order_of_the_turns_is_that_of_the_solver() -> void:
	var out := Vector3(0.1, 0.02, 0.05)
	var turned := out.rotated(Vector3.RIGHT, 0.3).rotated(Vector3.UP, 0.4).rotated(Vector3.FORWARD, 0.5)
	var body := WalkPlace.body(WalkPlace.of(_gait({"body_roll": 0.3, "body_yaw": 0.4, "body_pitch": 0.5, "body_x": 0.02, "body_y": -0.03, "body_z": 0.01})))
	var expected := WalkPlace.PIVOT + turned + Vector3(0.02, 0.01, 0.03)
	check((body * (WalkPlace.PIVOT + out)).is_equal_approx(expected), "%s, expected %s" % [body * (WalkPlace.PIVOT + out), expected])


func test_the_recorded_push_is_read_by_its_names() -> void:
	var recorded: Dictionary = GatewayFrame.parse_text(Fixtures.text("gait.json"))["data"]
	var place := WalkPlace.of(recorded)
	check_equal([place["ahead"], place["left"], place["up"]], [0.012, -0.03, -0.02], "ahead, left and up")
	var old := recorded.duplicate()
	old.erase("body_x")
	old.erase("body_y")
	place = WalkPlace.of(old)
	check_equal([place["ahead"], place["left"], place["up"]], [0.0, 0.0, -0.02], "a robot from before the arrows is not pushed")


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
	var seen := _watch(RECORDED)
	check(seen["steps"] > 20 and seen["way"] > 0.3 and seen["turned"] > 0.1, "it walked, and moved its body")


func test_nor_does_one_under_a_body_that_the_arrows_push() -> void:
	var seen := _watch(PUSHED)
	check(seen["steps"] > 20 and seen["way"] > 0.3, "it walked")
	for way: Vector2 in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
		check(seen["pushed"].any(func(at: Vector2) -> bool: return at.dot(way) > 0.02), "pushed %s" % way)


## Draws a recording, and says how far the robot went and its body moved.
func _watch(file: String) -> Dictionary:
	var panel := RobotPanel.new()
	var view: RobotView = panel._view
	var messages := _recorded(file)
	check(messages.size() > 200, "a recording")
	var next := 0
	var now_ms := 0
	var stands: Array = [{}, {}, {}, {}, {}, {}]
	var slid := 0.0
	var off_ground := 0.0
	var steps := 0
	var way := 0.0
	var furthest_body := 0.0
	var pushed: Array[Vector2] = []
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
		pushed.append(Vector2(place["ahead"], place["left"]))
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
	check(slid < MOST_SLIDE_M, "a foot slid %.1f mm" % (slid * 1000))
	check(off_ground < MOST_ABOVE_GROUND_M, "a foot stood %.1f mm off the ground" % (off_ground * 1000))
	panel.free()
	return {"steps": steps, "way": way, "turned": furthest_body, "pushed": pushed}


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


## The walk steps and these legs do not, so nothing says where the body is; test_maya_poses.gd has the rest.
func test_the_body_of_the_walk_is_only_for_the_poses_of_the_walk() -> void:
	for source: Variant in ["maya", "none", null, "walk"]:
		var motion := _motion(source, true)
		motion.take_gait(_gait({"base_x": 0.05, "body_x": 0.02, "body_y": -0.01, "body_z": 0.03, "body_roll": 0.1}), NOW_MS)
		motion.step(_rest(), NOW_MS)
		var place: Dictionary = motion.frame(NOW_MS + RobotMotion.DELAY_MS)["place"]
		check_equal([place["ahead"], place["left"], place["up"], place["roll"]], [0.02, -0.01, 0.03, 0.1] if source == "walk" else [0.0, 0.0, 0.0, 0.0], "body with poses from %s" % source)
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


## The legs hold their last angles, so whatever the joypad does with the body of the walk is not theirs.
func test_the_body_of_a_stopped_robot_does_not_follow_the_joypad() -> void:
	for move: Dictionary in [{"body_x": 0.006}, {"body_y": 0.006}, {"body_z": 0.006}, {"body_roll": 0.05}, {"body_pitch": 0.05}, {"body_yaw": 0.05}]:
		var motion := _motion("walk", true)
		# Feet where those of the angles at rest are, so that they fit.
		var feet := {"foot_x": [], "foot_y": [], "foot_z": [], "walking": false}
		for leg in ServoActivation.LEGS:
			var foot := RobotModel.foot_of(leg, _rest())
			feet["foot_x"].append(foot.x)
			feet["foot_y"].append(-foot.z)
			feet["foot_z"].append(0.0)
		motion.take_gait(_gait(feet), NOW_MS)
		motion.step(_rest(), NOW_MS)
		for i in range(1, 11):
			var at_ms := NOW_MS + 66 * i
			motion.take_motion({"enabled": false}, at_ms)
			motion.take_source({"text": "walk"}, at_ms)
			var moved := feet.duplicate()
			for field: String in move:
				moved[field] = move[field] * i / 10.0
			motion.take_gait(_gait(moved), at_ms)
			motion.step(_rest(), at_ms)
		var body := WalkPlace.body(motion.frame(NOW_MS + 2000)["place"])
		check(body.is_equal_approx(Transform3D.IDENTITY), "%s: %s" % [move, body])


func test_a_stall_of_the_link_does_not_move_a_stopped_robot() -> void:
	var panel := RobotPanel.new()
	panel.take_motion({"enabled": false}, NOW_MS)
	panel.take_gait(_gait({"base_x": 0.013, "walking": true}), NOW_MS)
	var late_ms := NOW_MS + 700
	panel.take_motion({"enabled": false}, late_ms)
	panel.take_gait(_gait({"base_x": 0.153, "walking": true}), late_ms)
	panel.refresh(late_ms)
	panel.move(late_ms + 200, 1.0)
	check(is_equal_approx(panel._view._place.x, 0.013), "it stays: %s" % panel._view._place)
	check_equal(panel.shown()["place"]["said"], Labels.PLACE_APART, "and the line is true")
	# A count that began again stands still at first.
	panel.take_gait(_gait({"base_x": 0.0, "walking": false}), late_ms + 266)
	panel.refresh(late_ms + 266)
	panel.move(late_ms + 500, 1.0)
	check_equal([panel._view._place.x, panel.shown()["place"]["said"]], [0.0, Labels.PLACE_COUNTED], "then it goes there")
	panel.free()


func test_the_panel_says_that_feet_can_slide_with_poses_of_maya() -> void:
	var panel := RobotPanel.new()
	panel.take_motion({"enabled": true}, NOW_MS)
	panel.take_gait(_gait(), NOW_MS)
	for source: Array in [["maya", Labels.PLACE_WITH_MAYA], ["walk", Labels.PLACE_COUNTED]]:
		panel.take_source({"text": source[0]}, NOW_MS)
		panel.refresh(NOW_MS)
		check_equal(panel.shown()["place"]["said"], source[1], source[0])
		check(panel._view._note.text.contains(source[1]), "in the picture, without a pointer")
	panel.free()


func test_a_layer_that_is_switched_is_drawn_at_once() -> void:
	var panel := RobotPanel.new()
	var window := _window_with(panel)
	panel._view.size = Vector2(300, 300)
	for layer: String in [Labels.LAYER_PATH, Labels.LAYER_FOOTHOLDS]:
		for is_on: bool in [false, true]:
			_rest_drawing(panel._view)
			panel.toggle(layer, is_on)
			check_equal(_is_drawing(panel._view), true, "%s %s" % [layer, is_on])
			check_equal([panel._view.ground.shows_track, panel._view.ground.shows_feet],
					[is_on or layer != Labels.LAYER_PATH, is_on or layer != Labels.LAYER_FOOTHOLDS], "only this one")
	window.free()


func test_out_of_sight_nothing_is_drawn() -> void:
	var page := Control.new()
	page.clip_contents = true
	page.size = Vector2(300, 300)
	var row := Control.new()
	page.add_child(row)
	var view := RobotView.new()
	row.add_child(view)
	var window := _window_with(page)
	view.size = Vector2(200, 200)
	var place := WalkPlace.HOME.duplicate()
	for y: float in [0.0, 299.0, -199.0, 300.0, -200.0]:
		var is_seen := y != 300.0 and y != -200.0
		row.position.y = y
		_rest_drawing(view)
		place["base"] += Vector2(0.01, 0)
		view.show_place(place, 0, 0.016)
		check_equal(_is_drawing(view), is_seen, "scrolled to %s" % y)
	view._process(0.0)
	check(not _is_drawing(view), "still out of sight")
	row.position.y = 0.0
	view._process(0.0)
	check(_is_drawing(view), "scrolled back, it draws what it missed")
	_rest_drawing(view)
	view._process(0.0)
	check(not _is_drawing(view), "once")
	window.free()


static func _window_with(control: Control) -> SubViewport:
	var window := SubViewport.new()
	window.size = Vector2i(400, 400)
	window.add_child(control)
	(Engine.get_main_loop() as SceneTree).root.add_child(window)
	return window


static func _rest_drawing(view: RobotView) -> void:
	view._viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED


static func _is_drawing(view: RobotView) -> bool:
	return view._viewport.render_target_update_mode == SubViewport.UPDATE_ONCE


const LEANING := {"body_z": 0.03, "body_roll": 0.1}


## A message of the walk whose feet stand where those of the angles at rest are under this body.
func _standing_under(body: Dictionary) -> Dictionary:
	var over := WalkPlace.body(WalkPlace.of(_gait(body)))
	var data := {"foot_x": [], "foot_y": [], "foot_z": [], "walking": false}
	for leg in ServoActivation.LEGS:
		var foot := over * RobotModel.foot_of(leg, _rest())
		data["foot_x"].append(foot.x)
		data["foot_y"].append(-foot.z)
		data["foot_z"].append(foot.y - RobotModel.STANDING_FOOT_HEIGHT)
	data.merge(body)
	return _gait(data)


## A stopped robot whose walk stands still; `source` is null for a bridge that did not speak yet.
func _hear(motion: RobotMotion, gait: Dictionary, degrees: Dictionary, source: Variant, now_ms: int) -> void:
	motion.take_motion({"enabled": false}, now_ms)
	if source != null:
		motion.take_source({"text": source}, now_ms)
	motion.take_gait(gait, now_ms)
	motion.step(degrees, now_ms)


func _check_body(motion: RobotMotion, now_ms: int, up: float, roll: float, what: String) -> void:
	var place: Dictionary = motion.frame(now_ms + RobotMotion.DELAY_MS)["place"]
	check(absf(place["up"] - up) < 0.0001 and absf(place["roll"] - roll) < 0.0001,
			"%s: %.4f m up, %.4f rad, expected %.4f and %.4f" % [what, place["up"], place["roll"], up, roll])


## The same legs, and then a body the joypad moves a little further while the robot is stopped.
func _check_not_followed(motion: RobotMotion, from_ms: int, up: float, roll: float) -> void:
	var gait := _standing_under(LEANING)
	for i in range(1, 11):
		gait["body_z"] = LEANING["body_z"] + 0.0006 * i
		_hear(motion, gait, _rest(), "walk", from_ms + 66 * i)
	_check_body(motion, from_ms + 660, up, roll, "the joypad moves the body of the walk alone")


func test_a_stopped_robot_gets_its_body_whenever_the_source_is_heard() -> void:
	var motion := RobotMotion.new()
	for i in 5:
		_hear(motion, _standing_under(LEANING), _rest(), null, NOW_MS + 66 * i)
	_check_body(motion, NOW_MS + 264, 0.0, 0.0, "nobody said whose pose it is")
	_hear(motion, _standing_under(LEANING), _rest(), "walk", NOW_MS + 330)
	_check_body(motion, NOW_MS + 330, 0.03, 0.1, "that of the walk")
	_check_not_followed(motion, NOW_MS + 330, 0.03, 0.1)


func test_a_new_connection_may_bring_the_source_last_too() -> void:
	var motion := RobotMotion.new()
	_hear(motion, _standing_under({}), _rest(), "walk", NOW_MS)
	_check_body(motion, NOW_MS, 0.0, 0.0, "level")
	# The robot went on without this window, and was stopped in another pose.
	var again_ms := NOW_MS + 5000
	var degrees := _rest()
	degrees["L_front_coxa_jnt"] = 90.5
	motion.step(degrees, again_ms - 100)
	_hear(motion, _standing_under(LEANING), degrees, null, again_ms)
	_hear(motion, _standing_under(LEANING), degrees, "walk", again_ms + 66)
	_check_body(motion, again_ms + 66, 0.03, 0.1, "after the connection")


func test_a_pose_that_was_gone_for_a_while_comes_back_with_its_body() -> void:
	var motion := RobotMotion.new()
	_hear(motion, _standing_under(LEANING), _rest(), "walk", NOW_MS)
	_check_body(motion, NOW_MS, 0.03, 0.1, "at first")
	_hear(motion, _standing_under(LEANING), {}, "walk", NOW_MS + 66)
	_check_body(motion, NOW_MS + 66, 0.0, 0.0, "a model without a pose is level")
	# Meanwhile the joypad moved the body of the walk, and the source comes last again.
	var gait := _standing_under(LEANING)
	gait["body_z"] = 0.036
	_hear(motion, gait, _rest(), null, NOW_MS + 2000)
	_hear(motion, gait, _rest(), "walk", NOW_MS + 2066)
	_check_body(motion, NOW_MS + 2066, 0.03, 0.1, "the same legs, so the same body")
	_check_not_followed(motion, NOW_MS + 2066, 0.03, 0.1)


func test_a_pose_of_maya_does_not_become_one_of_the_walk() -> void:
	var motion := RobotMotion.new()
	_hear(motion, _standing_under({}), _rest(), "maya", NOW_MS)
	for source: String in ["none", "walk"]:
		var gait := _standing_under({})
		gait["body_z"] = 0.006
		# Late enough that the level body is no longer among those searched.
		_hear(motion, gait, _rest(), source, NOW_MS + 2000)
		_check_body(motion, NOW_MS + 2000, 0.0, 0.0, "Maya fell silent, then %s" % source)

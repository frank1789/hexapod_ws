extends "res://test/suite.gd"

const Orbit := preload("res://orbit.gd")
const RobotView := preload("res://robot_view.gd")


func test_it_opens_from_behind_with_ahead_going_up() -> void:
	var orbit := Orbit.new()
	var from_camera := orbit.view().affine_inverse()
	check(from_camera.basis.x.z < 0.0, "x of the model, ahead, goes away from the viewer")
	check((from_camera * Vector3(0.1, 0, 0)).y > (from_camera * Vector3(-0.1, 0, 0)).y, "and up on the screen")
	check((from_camera * Vector3(0, 0, -0.1)).x < (from_camera * Vector3(0, 0, 0.1)).x, "left is left")
	check(absf((from_camera * Orbit.TARGET).x) < 0.0001, "the robot is in the middle")


func test_the_model_follows_the_pointer() -> void:
	var orbit := Orbit.new()
	var near := Orbit.TARGET + orbit.view().basis.z * 0.1
	var before := orbit.view().affine_inverse() * near
	orbit.drag(Vector2(20, 0))
	check((orbit.view().affine_inverse() * near).x > before.x, "to the right")
	orbit.reset()
	orbit.drag(Vector2(0, 20))
	check((orbit.view().affine_inverse() * near).y < before.y, "down")


func test_it_stays_above_the_ground_and_in_reach() -> void:
	var orbit := Orbit.new()
	orbit.drag(Vector2(0, -10000))
	check(orbit.view().origin.y > 0.0, "above the ground")
	orbit.drag(Vector2(100000, 10000))
	check(orbit.view().is_finite() and orbit.height_degrees < 90.0, "not over the top")
	orbit.zoom(1000.0)
	check_equal(orbit.distance, Orbit.NEAREST, "near")
	for times: float in [0.0, -1.0, NAN, INF]:
		orbit.zoom(times)
	check_equal(orbit.distance, Orbit.NEAREST, "no number is no zoom")
	orbit.zoom(0.0001)
	check_equal(orbit.distance, Orbit.FURTHEST, "far")
	orbit.reset()
	check(orbit.view().is_equal_approx(Orbit.new().view()), "and back")


func test_a_narrow_place_sees_the_whole_width() -> void:
	check_equal(Orbit.field_of_view(Vector2(800, 400)), Orbit.VIEW_DEGREES, "wide")
	var high := Orbit.field_of_view(Vector2(200, 400))
	check(is_equal_approx(tan(deg_to_rad(high / 2)) / 2, tan(deg_to_rad(Orbit.WIDTH_DEGREES / 2))), "high")
	check_equal(Orbit.field_of_view(Vector2.ZERO), Orbit.VIEW_DEGREES, "nothing yet")


func test_fingers_and_the_wheel() -> void:
	var view := RobotView.new()
	var orbit: Orbit = view._orbit
	_touch(view, 0, Vector2(100, 100))
	_drag(view, 0, Vector2(110, 100), Vector2(10, 0))
	check(orbit.turn_degrees != Orbit.HOME_TURN_DEGREES, "one finger turns")
	var turned := orbit.turn_degrees
	_touch(view, 1, Vector2(210, 100))
	_drag(view, 1, Vector2(310, 100), Vector2(100, 0))
	check(is_equal_approx(orbit.distance, Orbit.HOME_DISTANCE / 2), "twice as far apart is twice as near")
	check_equal(orbit.turn_degrees, turned, "two fingers do not turn")
	_touch(view, 1, Vector2(310, 100), false)
	_drag(view, 0, Vector2(120, 100), Vector2(10, 0))
	check(orbit.turn_degrees != turned, "one again")
	view.reset_view()
	check_equal([orbit.turn_degrees, orbit.distance], [Orbit.HOME_TURN_DEGREES, Orbit.HOME_DISTANCE], "reset")
	var wheel := InputEventMouseButton.new()
	wheel.button_index = MOUSE_BUTTON_WHEEL_UP
	wheel.pressed = true
	check(view._turn_with(wheel) and orbit.distance < Orbit.HOME_DISTANCE, "the wheel")
	view.free()


func test_keys_and_a_mouse_that_only_passes_are_left_alone() -> void:
	var view := RobotView.new()
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	check(not view._turn_with(key), "the space bar stops the robot and nothing else")
	check(not view._turn_with(InputEventMouseMotion.new()), "no button is held")
	check_equal(view.focus_mode, Control.FOCUS_NONE, "it never has the keyboard")
	var inside := view.find_children("*", "Control", true, false)
	check(inside.has(view._reset), "what is inside was looked at")
	for control: Control in inside:
		check_equal(control.focus_mode, Control.FOCUS_NONE, "nor has %s \"%s\" inside it" % [control.get_class(), control.get("text")])
	var copy := InputEventMouseMotion.new()
	copy.device = InputEvent.DEVICE_ID_EMULATION
	copy.button_mask = MOUSE_BUTTON_MASK_LEFT
	copy.relative = Vector2(50, 0)
	view._turn_with(copy)
	check_equal(view._orbit.turn_degrees, Orbit.HOME_TURN_DEGREES, "a finger does not count twice")
	view.free()


func _touch(view: RobotView, finger: int, at: Vector2, is_pressed := true) -> void:
	var event := InputEventScreenTouch.new()
	event.index = finger
	event.position = at
	event.pressed = is_pressed
	view._turn_with(event)


func _drag(view: RobotView, finger: int, to: Vector2, by: Vector2) -> void:
	var event := InputEventScreenDrag.new()
	event.index = finger
	event.position = to
	event.relative = by
	view._turn_with(event)

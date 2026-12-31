extends "res://test/suite.gd"
## The button by what a person does to it. Every event takes the way of the engine, from Input through
## the window to the control under it, because what reaches a control is what went wrong before.

const HoldButton := preload("res://hold_button.gd")

const ON_BUTTON := Vector2(50, 50)
const ELSEWHERE := Vector2(400, 300)

var _page: Control
var _button: HoldButton
var _told := []


func test_one_tap_is_one_press() -> void:
	_open()
	check(Input.is_emulating_mouse_from_touch(), "as the project has it: the engine makes a click of the tap too")
	_touch(0, ON_BUTTON, true)
	check_equal(_told, ["down"], "down")
	_touch(0, ON_BUTTON, false)
	check_equal(_told, ["down", "lifted"], "and up")
	_mouse(ON_BUTTON, true)
	_mouse(ON_BUTTON, false)
	_enter(true)
	_enter(false)
	check_equal(_told, ["down", "lifted", "down", "lifted", "down", "lifted"], "a click and a key after it")
	_told.clear()
	_page.get_tree().root.propagate_notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
	check_equal(_told, [], "nothing is left of them to break off")
	_close()


func test_a_second_finger_presses_while_the_first_is_elsewhere() -> void:
	_open()
	_touch(0, ELSEWHERE, true)
	check_equal(_told, [], "the thumb on the page")
	_touch(1, ON_BUTTON, true)
	check_equal(_told, ["down"], "at once")
	_touch(1, ON_BUTTON, false)
	_touch(0, ELSEWHERE, false)
	check_equal(_told, ["down", "lifted"], "and nothing of the thumb")
	_close()


func test_a_press_ends_only_with_what_began_it() -> void:
	_open()
	_enter(true)
	_mouse(ON_BUTTON, true)
	_enter(false)
	check_equal(_told, ["down", "down"], "the key, with the mouse button still down")
	_mouse(ON_BUTTON, false)
	check_equal(_told, ["down", "down", "lifted"], "the mouse")
	_told.clear()
	_touch(0, ON_BUTTON, true)
	_touch(1, ELSEWHERE, true)
	_touch(1, ELSEWHERE, false)
	check_equal(_told, ["down"], "another finger beside it")
	_touch(1, ON_BUTTON, true)
	_touch(0, ON_BUTTON, false)
	check_equal(_told, ["down", "down"], "the first one of two on it: the second holds it now")
	_touch(1, ON_BUTTON, false)
	check_equal(_told, ["down", "down", "lifted"], "once for both")
	_told.clear()
	_touch(0, ON_BUTTON, true)
	_mouse(ON_BUTTON, true)
	_touch(0, ON_BUTTON, false)
	check_equal(_told, ["down", "down"], "the finger, with the mouse button still down")
	_mouse(ON_BUTTON, false)
	check_equal(_told, ["down", "down"], "nor the mouse: with the finger the engine let go of the pointer, and its release does not come")
	_mouse(ON_BUTTON, true)
	_mouse(ON_BUTTON, false)
	check_equal(_told, ["down", "down", "down", "lifted"], "the next click is whole again")
	_close()


func test_the_mouse_presses_while_a_finger_is_elsewhere() -> void:
	_open()
	_touch(0, ELSEWHERE, true)
	_mouse(ON_BUTTON, true)
	check_equal(_told, ["down"], "at once")
	_mouse(ON_BUTTON, false)
	_touch(0, ELSEWHERE, false)
	check_equal(_told, ["down", "lifted"], "and up")
	_close()


func test_a_press_that_is_cancelled_or_slides_off_is_no_lift() -> void:
	_open()
	for index in [0, 1]:
		if index == 1:
			_touch(0, ELSEWHERE, true)
		_touch(index, ON_BUTTON, true)
		_touch(index, ELSEWHERE, false)
		check_equal(_told, ["down", "slid off"], "finger %d slid off" % index)
		_told.clear()
		_touch(index, ON_BUTTON, true)
		_touch(index, ON_BUTTON, false, true)
		check_equal(_told, ["down", "broken off"], "finger %d cancelled" % index)
		_told.clear()
	_touch(0, ELSEWHERE, false)
	_touch(0, ON_BUTTON, true)
	_page.get_tree().root.propagate_notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
	_touch(0, ON_BUTTON, false)
	check_equal(_told, ["down", "broken off"], "the window lost the keyboard, once and no lift after it")
	_close()


# A window lost the release: the next press counts all the same.
func test_a_press_without_an_end_keeps_none_back() -> void:
	_open()
	_enter(true)
	_touch(0, ON_BUTTON, true)
	_touch(1, ON_BUTTON, true)
	_mouse(ON_BUTTON, true)
	check_equal(_told, ["down", "down", "down", "down"], "each of them")
	for index in [0, 1]:
		_touch(index, ON_BUTTON, false)
	_mouse(ON_BUTTON, false)
	_enter(false)
	check(_told.count("lifted") <= 1, "never more than one end: %s" % [_told])
	_close()


# Of the page of a browser, which says which fingers it takes.
func test_a_cancel_of_the_page_ends_only_its_own_fingers() -> void:
	_open()
	_touch(3, ON_BUTTON, true)
	_button._cancel_touches([_TouchEvent.new([7])])
	check_equal(_told, ["down"], "another finger")
	_button._cancel_touches([_TouchEvent.new([7, 3])])
	_touch(3, ON_BUTTON, false)
	check_equal(_told, ["down", "broken off"], "this one, and the release the engine makes of it is nothing")
	_close()


class _TouchEvent:
	var changedTouches: _TouchList

	func _init(identifiers: Array) -> void:
		changedTouches = _TouchList.new()
		changedTouches.identifiers = identifiers
		changedTouches.length = float(identifiers.size())


class _TouchList:
	var identifiers := []
	var length := 0.0

	func item(index: int) -> Dictionary:
		return {"identifier": float(identifiers[index])}


func _open() -> void:
	_page = Control.new()
	_page.size = Vector2(600, 500)
	_button = HoldButton.new()
	_button.size = Vector2(100, 100)
	_page.add_child(_button)
	Engine.get_main_loop().root.add_child(_page)
	_button.grab_focus()
	_button.came_down.connect(func() -> void: _told.append("down"))
	_button.lifted.connect(func() -> void: _told.append("lifted"))
	_button.slid_off.connect(func() -> void: _told.append("slid off"))
	_button.broken_off.connect(func() -> void: _told.append("broken off"))


func _close() -> void:
	_page.free()


func _touch(index: int, at: Vector2, is_down: bool, is_cancelled := false) -> void:
	var touch := InputEventScreenTouch.new()
	touch.index = index
	touch.position = at
	touch.pressed = is_down
	touch.canceled = is_cancelled
	_send(touch)


func _mouse(at: Vector2, is_down: bool) -> void:
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.position = at
	click.global_position = at
	click.pressed = is_down
	_send(click)


func _enter(is_down: bool) -> void:
	var key := InputEventKey.new()
	key.keycode = KEY_ENTER
	key.pressed = is_down
	_send(key)


func _send(event: InputEvent) -> void:
	Input.parse_input_event(event)
	Input.flush_buffered_events()

extends "res://test/suite.gd"
## The command strip by itself: what it asks for, and what it says of the robot.

const CommandPanel := preload("res://command_panel.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const GatewayLink := preload("res://gateway_link.gd")
const Labels := preload("res://labels.gd")

const HEARD_MS := 10000
const NOTHING := Labels.NOT_AVAILABLE


func test_it_is_off_and_says_why() -> void:
	var panel := CommandPanel.new()
	check_equal(_off(panel, false, {}), Labels.COMMANDS_NEED_A_CONNECTION, "no connection")
	check_equal(_off(panel, true, _commands("hello_without_commands")), Labels.COMMANDS_UNKNOWN_TO_GATEWAY, "an old gateway")
	check(_off(panel, true, _commands("hello_commands_off")).contains("switched off"), "commands off")
	check(_off(panel, true, _commands("hello_to_strangers")).contains("Tailscale"), "a strange address")
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var said := panel.shown()
	check_equal([said["can_stop"], said["can_arm"], said["can_walk"], said["why_not"]], [true, true, true, ""], "on")
	panel.free()


func test_the_bounds_are_those_of_the_robot() -> void:
	var panel := CommandPanel.new()
	var commands := _commands("hello")
	panel.refresh(HEARD_MS, true, commands)
	check_equal([panel._speed.min_value, panel._speed.max_value], [0.05, 2.0], "speed")
	check_equal(panel._gait.item_count, 3, "gaits")
	commands["types"]["gait_settings"] = {"name": "gait_settings", "gaits": ["hop"], "speed_min": 1.0, "speed_max": 3.0}
	panel.refresh(HEARD_MS, true, commands)
	check_equal([panel._speed.min_value, panel._speed.max_value, panel._gait.item_count], [1.0, 3.0, 1], "of another robot")
	commands["types"]["gait_settings"] = {"name": "gait_settings"}
	panel.refresh(HEARD_MS, true, commands)
	check_equal([panel.shown()["can_walk"], panel.shown()["can_stop"]], [false, true], "without bounds no walk, but a stop")
	panel.free()


func test_every_control_asks_for_its_command() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._stop.pressed.emit()
	panel._arm.pressed.emit()
	panel._gait.item_selected.emit(2)
	_slide(panel, 0.5)
	panel._servo.item_selected.emit(0)
	panel._servo.item_selected.emit(2)
	check_equal(asked, [
		["stop", {}], ["arm", {}], ["gait_settings", {"gait": "wave"}], ["gait_settings", {"speed": 0.5}],
		["servo_speed", {"interval_ms": 0}], ["servo_speed", {"interval_ms": 200}],
	], "asked")
	panel.free()


func test_a_drag_asks_once_when_it_ends() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._speed.drag_started.emit()
	for speed: float in [0.5, 0.7, 1.5]:
		_slide(panel, speed)
		panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([asked, panel.shown()["speed"]], [[], "×1.50"], "while it is dragged")
	panel._speed.drag_ended.emit(true)
	check_equal(asked, [["gait_settings", {"speed": 1.5}]], "at the end")
	panel.free()


func test_the_space_bar_stops() -> void:
	var panel := _on()
	var asked := _record(panel)
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	check(panel._stop_on_key(key), "taken, so that it presses no button as well")
	key.echo = true
	check(panel._stop_on_key(key), "held down: taken")
	key.echo = false
	key.pressed = false
	check(panel._stop_on_key(key), "let go: taken")
	key.pressed = true
	key.keycode = KEY_ENTER
	check(not panel._stop_on_key(key), "another key")
	check_equal(asked, [["stop", {}]], "asked once")
	panel.free()


func test_a_wish_is_not_shown_as_a_fact() -> void:
	var panel := _on()
	check_equal([panel.shown()["robot"], panel.shown()["gait"]], ["robot n/a", NOTHING], "the robot said nothing")
	panel.take_motion({"enabled": false}, HEARD_MS)
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var before := panel.shown()
	check_equal([before["robot"], before["gait"], before["speed"]], ["robot stopped", "wave", "×0.50"], "what it said")
	panel._gait.select(0)
	_slide(panel, 2.0)
	panel._arm.pressed.emit()
	panel.note_asked("arm", 1)
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": "armed"})
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var after := panel.shown()
	check_equal([after["robot"], after["gait"], after["speed"]], ["robot stopped", "wave", "×0.50"], "until it says otherwise")
	panel.take_motion({"enabled": true}, HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(panel.shown()["robot"], "robot armed", "now it does")
	panel.refresh(HEARD_MS + CommandPanel.ARMED_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["robot"], "robot n/a", "not from memory")
	panel.free()


func test_what_became_of_a_command_is_said() -> void:
	var panel := _on()
	panel.note_asked("arm", 1)
	check_equal(panel.shown()["other"], "arm: asked…", "on its way")
	panel.take_answer(_refused(9))
	check_equal(panel.shown()["other"], "arm: asked…", "the answer to something else")
	panel.take_answer(_refused(1))
	check_equal(panel.shown()["other"], "arm: REFUSED, the robot said no (no valid pose is arriving)", "refused")
	panel.note_asked("servo_speed", GatewayLink.NOT_SENT)
	check_equal(panel.shown()["other"], "servo speed: NOT SENT", "not sent")
	panel.free()


func test_the_answer_to_a_stop_is_not_pushed_away() -> void:
	var panel := _on()
	panel.note_asked("stop", 1)
	panel.note_asked("gait_settings", 2)
	panel.take_answer({"id": 1, "is_accepted": false, "reason": "no_answer", "detail": ""})
	panel.take_answer({"id": 2, "is_accepted": true, "reason": "", "detail": ""})
	check_equal(panel.shown()["stop"], "stop: REFUSED, the robot did not confirm it", "stop")
	check_equal(panel.shown()["other"], "walk: accepted", "walk")
	panel.free()


func test_a_lost_connection_leaves_nothing_behind() -> void:
	var panel := _on()
	panel.take_motion({"enabled": true}, HEARD_MS)
	panel.take_gait(_gait(), HEARD_MS)
	panel.note_asked("stop", 1)
	panel.refresh(HEARD_MS, false, {})
	check_equal(panel.shown()["stop"], "stop: NO ANSWER, the connection was lost", "the stop that hung")
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([panel.shown()["robot"], panel.shown()["gait"]], ["robot n/a", NOTHING], "the next may be another robot")
	panel.free()


func _on() -> CommandPanel:
	var panel := CommandPanel.new()
	panel.refresh(HEARD_MS, true, _commands("hello"))
	return panel


# A slider outside a window keeps its signal to itself.
func _slide(panel: CommandPanel, speed: float) -> void:
	panel._speed.value = speed
	panel._speed.value_changed.emit(speed)


func _record(panel: CommandPanel) -> Array:
	var asked := []
	panel.asked.connect(func(command: String, fields: Dictionary) -> void: asked.append([command, fields]))
	return asked


# Why it is off, after seeing that all of it is.
func _off(panel: CommandPanel, is_connected: bool, commands: Dictionary) -> String:
	panel.refresh(HEARD_MS, is_connected, commands)
	var said := panel.shown()
	check_equal([said["can_stop"], said["can_arm"], said["can_walk"]], [false, false, false], "off: " + said["why_not"])
	return said["why_not"]


func _commands(hello: String) -> Dictionary:
	return GatewayFrame.commands_of(GatewayFrame.parse_text(Fixtures.text(hello + ".json")))


func _gait() -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text("gait.json"))["data"]


func _refused(id: int) -> Dictionary:
	return {"id": id, "is_accepted": false, "reason": "robot_refused", "detail": "no valid pose is arriving"}

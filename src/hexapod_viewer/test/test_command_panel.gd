extends "res://test/suite.gd"
## The command strip by itself: what it asks for, and what it says of the robot.

const AgedValue := preload("res://aged_value.gd")
const CommandPanel := preload("res://command_panel.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const GatewayLink := preload("res://gateway_link.gd")
const Labels := preload("res://labels.gd")

const HEARD_MS := 10000
const FRESH_MS := 5.0
const TICKET := "13835058055282163713"
const TICKET_LIFE_MS := 1000
const NOTHING := Labels.NOT_AVAILABLE


func test_it_is_off_and_says_why() -> void:
	var panel := CommandPanel.new()
	check_equal(_off(panel, false, {}), Labels.COMMANDS_NEED_A_CONNECTION, "no connection")
	check_equal(_off(panel, true, _commands("hello_without_commands")), Labels.COMMANDS_UNKNOWN_TO_GATEWAY, "an old gateway")
	check(_off(panel, true, _commands("hello_commands_off")).contains("switched off"), "commands off")
	check(_off(panel, true, _commands("hello_to_strangers")).contains("Tailscale"), "a strange address")
	panel.take_ticket(_ticket(TICKET), HEARD_MS)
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
	panel._arm.pressed.emit()
	panel._stop.pressed.emit()
	panel._gait.item_selected.emit(2)
	_slide(panel, 0.5)
	_slide(panel, 0.08, panel._step_length)
	_slide(panel, 0.04, panel._step_height)
	panel._servo.item_selected.emit(0)
	panel._servo.item_selected.emit(2)
	check_equal(asked, [
		["arm", {"ticket": TICKET}], ["stop", {}], ["gait_settings", {"gait": "wave"}], ["gait_settings", {"speed": 0.5}],
		["gait_settings", {"step_length": 0.08}], ["gait_settings", {"step_height": 0.04}],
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


func test_the_step_is_what_the_robot_says_and_not_what_was_asked() -> void:
	var panel := _on()
	check_equal(_step(panel), [NOTHING, NOTHING, false], "the robot said nothing")
	check_equal(panel._step_length.tooltip_text, Labels.STEP_RANGE_UNKNOWN, "and why it cannot be moved")
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(_step(panel), ["60 mm", "30 mm", true], "what it said")
	check_equal(panel._step_length.tooltip_text, Labels.STEP_LENGTH_TOOLTIP, "what it is")
	_slide(panel, 0.08, panel._step_length)
	_slide(panel, 0.05, panel._step_height)
	panel.note_asked("gait_settings", 1, HEARD_MS)
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": ""})
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(_step(panel), ["60 mm", "30 mm", true], "until it says otherwise")
	check_equal([panel._step_length.value, panel._step_height.value], [0.06, 0.03], "the sliders too")
	var walk := _gait()
	walk["step_length"] = 0.08
	panel.take_gait(walk, HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(_step(panel), ["80 mm", "30 mm", true], "now it does")
	panel.free()


func test_the_range_of_the_step_is_the_one_the_robot_gives() -> void:
	var panel := _on()
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([panel._step_length.min_value, panel._step_length.max_value], [0.02, 0.1], "length")
	check_equal([panel._step_height.min_value, panel._step_height.max_value], [0.02, 0.05], "height")
	var asked := _record(panel)
	panel._step_length.value = 0.1
	check_equal(panel._step_length.value, 0.1, "the end itself, and nothing beyond it")
	var walk := _gait()
	walk["step_length_max"] = 0.12
	panel.take_gait(walk, HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(panel._step_length.max_value, 0.12, "of another configuration")
	check_equal(asked.filter(func(entry: Array) -> bool: return entry[1].has("step_height")), [], "a new range asks for nothing")
	for odd: Variant in [null, "0.1", 0.02, 0.01]:
		walk["step_length_max"] = odd
		panel.take_gait(walk, HEARD_MS)
		panel.refresh(HEARD_MS, true, _commands("hello"))
		check_equal([panel._step_length.editable, panel._step_height.editable], [false, true], "a range up to %s" % [odd])
		check_equal(panel.shown()["why_not"], Labels.CANNOT_STEP % Labels.STEP_RANGE_UNKNOWN, "and why")
		check_equal(panel.shown()["step_length"], "60 mm", "what it walks with is known all the same")
	panel.free()


func test_a_silent_walk_shows_no_step() -> void:
	var panel := _on()
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS + AgedValue.LIMIT_MS - 1, true, _commands("hello"))
	check_equal(_step(panel), ["60 mm", "30 mm", true], "in time")
	panel.refresh(HEARD_MS + AgedValue.LIMIT_MS, true, _commands("hello"))
	check_equal(_step(panel), [Labels.NO_DATA, Labels.NO_DATA, false], "it spoke, and fell silent")
	panel.refresh(HEARD_MS, false, {})
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(_step(panel), [NOTHING, NOTHING, false], "another connection, perhaps another robot")
	panel.free()


# It would refuse the whole frame as malformed, so it is not asked.
func test_a_gateway_from_before_the_step_is_not_asked_for_one() -> void:
	var panel := _on()
	var before := _commands("hello")
	before["types"]["gait_settings"].erase("fields")
	var walk := _gait()
	for key in ["step_length", "step_height", "step_length_min", "step_length_max", "step_height_min", "step_height_max"]:
		walk.erase(key)
	panel.take_gait(walk, HEARD_MS)
	panel.refresh(HEARD_MS, true, before)
	check_equal(_step(panel), [NOTHING, NOTHING, false], "off")
	check_equal(panel.shown()["why_not"], Labels.CANNOT_STEP % Labels.STEP_NOT_OFFERED, "and why")
	check(panel.shown()["can_walk"], "the rest works")
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, before)
	check_equal(_step(panel), ["60 mm", "30 mm", false], "shown, and not offered")
	panel.free()


func test_a_step_is_dragged_like_the_speed() -> void:
	var panel := _on()
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var asked := _record(panel)
	panel._step_length.drag_started.emit()
	for length: float in [0.07, 0.08, 0.1]:
		_slide(panel, length, panel._step_length)
		panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([asked, _step(panel)], [[], ["100 mm", "30 mm", true]], "while it is dragged")
	panel._step_length.drag_ended.emit(true)
	check_equal(asked, [["gait_settings", {"step_length": 0.1}]], "at the end")
	panel._step_height.drag_started.emit()
	panel.refresh(HEARD_MS + AgedValue.LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["step_height"], Labels.NO_DATA, "the robot fell silent in the middle of a drag")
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


# The engine gives it to a focused button and to the entry of an open list as well.
func test_the_space_bar_does_nothing_but_stop() -> void:
	var panel := CommandPanel.new()
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	for action: StringName in [&"ui_accept", &"ui_select"]:
		check(not InputMap.event_is_action(key, action), "%s by its key" % action)
	key.keycode = KEY_ENTER
	check(InputMap.event_is_action(key, &"ui_accept"), "Enter still picks")
	panel.free()


func test_a_stop_without_a_word_becomes_an_alarm() -> void:
	var panel := _on()
	var due := HEARD_MS + CommandPanel.ANSWER_LIMIT_MS
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel.note_asked("stop", 1, HEARD_MS)
	panel.refresh(due - 1, true, _commands("hello"))
	check_equal([panel.shown()["stop"], panel.shown()["alarm"]], ["stop: asked…", ""], "in time")
	# The link still counts as connected.
	panel.refresh(due, true, _commands("hello"))
	check_equal([panel.shown()["stop"], panel.shown()["alarm"]],
			["stop: no answer yet", Labels.STOP_NOT_CONFIRMED], "too late")
	panel.note_asked("stop", 2, due)
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "pressing again does not hide it")
	panel.take_answer({"id": 2, "is_accepted": true, "reason": "", "detail": "stopped"})
	panel.take_motion({"enabled": true}, due, FRESH_MS)
	panel.refresh(due, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "the robot still says that it is armed")
	var later := due + CommandPanel.REPORT_MARGIN_MS + int(FRESH_MS)
	panel.take_motion({"enabled": false}, later, FRESH_MS)
	panel.refresh(later + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], "", "the robot says that it is stopped")
	panel.free()


# Whether it waited in a buffer or was on its way when the button was pressed.
func test_a_report_from_before_the_stop_does_not_end_the_alarm() -> void:
	var panel := _on()
	var due := HEARD_MS + CommandPanel.ANSWER_LIMIT_MS
	panel.note_asked("stop", 1, HEARD_MS)
	panel.refresh(due, true, _commands("hello"))
	for age_ms: float in [due - HEARD_MS + 200.0, float(due - HEARD_MS), NAN]:
		panel.take_motion({"enabled": false}, due, age_ms)
		check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "%.0f ms old" % age_ms)
	panel.take_motion({"enabled": false}, due, float(due - HEARD_MS - CommandPanel.REPORT_MARGIN_MS))
	check_equal(panel.shown()["alarm"], "", "from after it")
	panel.free()


func test_a_report_confirms_only_the_stops_before_it() -> void:
	var panel := _on()
	var second := HEARD_MS + CommandPanel.REPORT_MARGIN_MS
	panel.note_asked("stop", 1, HEARD_MS)
	panel.note_asked("stop", 2, second)
	panel.take_motion({"enabled": false}, second, 0.0)
	panel.refresh(HEARD_MS + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], "", "the first was confirmed")
	panel.refresh(second + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "the second was not")
	panel.free()


func test_pressing_stop_again_does_not_put_the_alarm_off() -> void:
	var panel := _on()
	panel.note_asked("stop", 1, HEARD_MS)
	panel.note_asked("stop", 2, HEARD_MS + CommandPanel.ANSWER_LIMIT_MS - 1)
	panel.refresh(HEARD_MS + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "counted from the first")
	panel.free()


func test_a_stop_that_was_accepted_wants_the_word_of_the_robot() -> void:
	var panel := _on()
	panel.note_asked("stop", 1, HEARD_MS)
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": "stopped"})
	panel.refresh(HEARD_MS + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "it said nothing")
	panel.free()


func test_a_stop_that_was_not_sent_is_an_alarm_at_once() -> void:
	var panel := _on()
	panel.note_asked("stop", GatewayLink.NOT_SENT, HEARD_MS)
	check_equal([panel.shown()["stop"], panel.shown()["alarm"]], ["stop: NOT SENT", Labels.STOP_NOT_CONFIRMED], "said")
	panel.free()


func test_another_command_without_a_word_says_so() -> void:
	var panel := _on()
	panel.note_asked("arm", 1, HEARD_MS)
	panel.refresh(HEARD_MS + CommandPanel.ANSWER_LIMIT_MS, true, _commands("hello"))
	check_equal([panel.shown()["other"], panel.shown()["alarm"]], ["arm: no answer yet", ""], "late")
	panel.take_answer(_refused(1))
	check(panel.shown()["other"].contains("REFUSED"), "its answer is shown when it comes")
	panel.free()


func test_a_wish_is_not_shown_as_a_fact() -> void:
	var panel := _on()
	check_equal([panel.shown()["robot"], panel.shown()["gait"]], ["robot n/a", NOTHING], "the robot said nothing")
	panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var before := panel.shown()
	check_equal([before["robot"], before["gait"], before["speed"]], ["robot stopped", "wave", "×0.50"], "what it said")
	panel._gait.select(0)
	_slide(panel, 2.0)
	panel._arm.pressed.emit()
	panel.note_asked("arm", 1, HEARD_MS)
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": "armed"})
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var after := panel.shown()
	check_equal([after["robot"], after["gait"], after["speed"]], ["robot stopped", "wave", "×0.50"], "until it says otherwise")
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(panel.shown()["robot"], "robot armed", "now it does")
	panel.refresh(HEARD_MS + CommandPanel.ARMED_LIMIT_MS, true, _commands("hello"))
	check_equal(panel.shown()["robot"], "robot n/a", "not from memory")
	panel.free()


func test_what_became_of_a_command_is_said() -> void:
	var panel := _on()
	panel.note_asked("arm", 1, HEARD_MS)
	check_equal(panel.shown()["other"], "arm: asked…", "on its way")
	panel.take_answer(_refused(9))
	check_equal(panel.shown()["other"], "arm: asked…", "the answer to something else")
	panel.take_answer(_refused(1))
	check_equal(panel.shown()["other"], "arm: REFUSED, the robot said no (no valid pose is arriving)", "refused")
	panel.note_asked("servo_speed", GatewayLink.NOT_SENT, HEARD_MS)
	check_equal(panel.shown()["other"], "servo speed: NOT SENT", "not sent")
	panel.free()


func test_the_answer_to_a_stop_is_not_pushed_away() -> void:
	var panel := _on()
	panel.note_asked("stop", 1, HEARD_MS)
	panel.note_asked("gait_settings", 2, HEARD_MS)
	panel.take_answer({"id": 1, "is_accepted": false, "reason": "no_answer", "detail": ""})
	panel.take_answer({"id": 2, "is_accepted": true, "reason": "", "detail": ""})
	check_equal(panel.shown()["stop"], "stop: REFUSED, the robot did not confirm it", "stop")
	check_equal(panel.shown()["other"], "walk: accepted", "walk")
	panel.free()


func test_a_lost_connection_leaves_nothing_behind() -> void:
	var panel := _on()
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel.take_gait(_gait(), HEARD_MS)
	panel.note_asked("stop", 1, HEARD_MS)
	panel.refresh(HEARD_MS, false, {})
	check_equal(panel.shown()["stop"], "stop: NO ANSWER, the connection was lost", "the stop that hung")
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "and the alarm, without waiting")
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([panel.shown()["robot"], panel.shown()["gait"]], ["robot n/a", NOTHING], "the next may be another robot")
	check_equal(panel.shown()["alarm"], Labels.STOP_NOT_CONFIRMED, "a new connection is no confirmation")
	panel.free()


func test_an_arm_carries_the_ticket_held_at_the_press() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._arm.pressed.emit()
	panel.take_ticket(_ticket("8"), HEARD_MS)
	check_equal(asked, [["arm", {"ticket": TICKET}]], "the one of then")
	panel._arm.pressed.emit()
	check_equal(asked.back(), ["arm", {"ticket": "8"}], "the one of now")
	panel.free()


func test_without_a_ticket_no_arm_is_sent() -> void:
	var panel := CommandPanel.new()
	var asked := _record(panel)
	for odd: Dictionary in [{}, {"ticket": 7.0, "valid_ms": 1000.0}, {"ticket": "", "valid_ms": 1000.0}, {"ticket": "7"}]:
		panel.take_ticket(odd, HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var said := panel.shown()
	check_equal([said["can_stop"], said["can_arm"], said["why_not"]],
			[true, false, Labels.CANNOT_ARM % Labels.NO_TICKET], "off, and why")
	panel._arm.pressed.emit()
	check_equal([asked, panel.shown()["other"]], [[], "arm: NOT SENT, " + Labels.NO_TICKET], "pressed all the same")
	panel.free()


func test_a_ticket_does_not_outlast_the_silence_of_the_bridge() -> void:
	var panel := _on()
	panel.refresh(HEARD_MS + TICKET_LIFE_MS - 1, true, _commands("hello"))
	check(panel.shown()["can_arm"], "in time")
	panel.refresh(HEARD_MS + TICKET_LIFE_MS, true, _commands("hello"))
	check(not panel.shown()["can_arm"], "too late")
	panel.free()


# The gateway may still be sending the old one: the stop is not there yet.
func test_a_stop_ends_the_ticket_that_was_held() -> void:
	var by_hand := func(panel: CommandPanel) -> void: panel.stop()
	var by_somebody_else := func(panel: CommandPanel) -> void:
		panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
		check_equal(_can_arm(panel), true, "armed")
		panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	var by_the_link := func(panel: CommandPanel) -> void: panel.refresh(HEARD_MS, false, {})
	for case: Array in [["own", by_hand], ["of the joypad", by_somebody_else], ["lost connection", by_the_link]]:
		var panel := _on()
		check_equal(_can_arm(panel), true, "before")
		case[1].call(panel)
		check_equal(_can_arm(panel), false, "dropped: " + case[0])
		panel.take_ticket(_ticket(TICKET), HEARD_MS)
		check_equal(_can_arm(panel), false, "the same again: " + case[0])
		panel.take_ticket(_ticket("8"), HEARD_MS)
		check_equal(_can_arm(panel), true, "a fresh one: " + case[0])
		panel.free()


# A robot at rest says so ten times a second.
func test_a_robot_that_stays_stopped_ends_no_ticket() -> void:
	var panel := _on()
	for report in 2:
		panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	check_equal(_can_arm(panel), true, "still held")
	panel.free()


func _can_arm(panel: CommandPanel) -> bool:
	panel.refresh(HEARD_MS, true, _commands("hello"))
	return panel.shown()["can_arm"]


func _ticket(number: String) -> Dictionary:
	return {"ticket": number, "valid_ms": float(TICKET_LIFE_MS)}


func _on() -> CommandPanel:
	var panel := CommandPanel.new()
	panel.take_ticket(_ticket(TICKET), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	return panel


# A slider outside a window keeps its signal to itself.
func _slide(panel: CommandPanel, value: float, slider: HSlider = panel._speed) -> void:
	slider.set_block_signals(true)
	slider.value = value
	slider.set_block_signals(false)
	slider.value_changed.emit(value)


func _step(panel: CommandPanel) -> Array:
	var said := panel.shown()
	return [said["step_length"], said["step_height"], said["can_step"]]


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

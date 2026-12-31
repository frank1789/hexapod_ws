extends "res://test/suite.gd"
## The command strip by itself: what it asks for, and what it says of the robot.

const AgedValue := preload("res://aged_value.gd")
const ArmOrStop := preload("res://arm_or_stop.gd")
const CommandPanel := preload("res://command_panel.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const GatewayLink := preload("res://gateway_link.gd")
const Labels := preload("res://labels.gd")
const WalkRequests := preload("res://walk_requests.gd")
const WalkSlider := preload("res://walk_slider.gd")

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
	_stay_stopped(panel, HEARD_MS)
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
	_press(panel)
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	_press(panel)
	panel._gait.item_selected.emit(2)
	for slid: Array in [[0.5, panel._speed], [0.08, panel._step_length], [0.04, panel._step_height]]:
		_slide(panel, slid[0], slid[1])
		slid[1].drag_ended.emit(true)
	panel._servo.item_selected.emit(0)
	panel._servo.item_selected.emit(2)
	check_equal(asked, [
		["arm", {"ticket": TICKET}], ["stop", {}], ["gait_settings", {"gait": "wave"}], ["gait_settings", {"speed": 0.5}],
		["gait_settings", {"step_length": 0.08}], ["gait_settings", {"step_height": 0.04}],
		["servo_speed", {"interval_ms": 0}], ["servo_speed", {"interval_ms": 200}],
	], "asked")
	panel.free()


func test_a_drag_asks_while_it_goes_on_and_ends_with_the_last() -> void:
	var panel := _walking()
	var asked := _record(panel)
	panel._speed.drag_started.emit()
	var now_ms := HEARD_MS
	for speed: float in [0.55, 0.6, 0.65, 0.7]:
		_slide(panel, speed)
		now_ms += 50
		panel.send_due(now_ms)
	check_equal(asked, [["gait_settings", {"speed": 0.55}], ["gait_settings", {"speed": 0.65}]],
			"at once, and 125 ms later what is chosen by then")
	panel._speed.drag_ended.emit(true)
	check_equal(asked.back(), ["gait_settings", {"speed": 0.7}], "the last, without waiting")
	panel._speed.drag_ended.emit(true)
	panel.send_due(now_ms + 5000)
	check_equal(asked.size(), 3, "and nothing after it")
	panel.free()


func test_a_drag_shows_the_hand_and_the_robot_apart() -> void:
	var panel := _walking()
	_answer_all(panel)
	panel._step_length.drag_started.emit()
	_slide(panel, 0.08, panel._step_length)
	check_equal([panel._step_length.value, panel.shown()["step_length"], panel.shown()["step_length_asked"]],
			[0.08, "60 mm", "→ 80 mm"], "at once, and the robot did not say so yet")
	panel.refresh(HEARD_MS + 100, true, _commands("hello"))
	check_equal([panel._step_length.value, panel.shown()["step_length"]], [0.08, "60 mm"], "nothing takes it from the hand")
	_hear(panel, {"step_length": 0.07}, HEARD_MS + 150)
	check_equal([panel._step_length.value, panel.shown()["step_length"], panel.shown()["step_length_asked"]],
			[0.08, "70 mm", "→ 80 mm"], "the robot follows, without a refresh")
	panel._step_length.drag_ended.emit(true)
	panel.refresh(HEARD_MS + 200, true, _commands("hello"))
	check_equal([panel._step_length.value, panel.shown()["step_length_asked"]], [0.08, "→ 80 mm"], "it does not jump back")
	_hear(panel, {"step_length": 0.08}, HEARD_MS + 250)
	check_equal([panel._step_length.value, panel.shown()["step_length"], panel.shown()["step_length_asked"]],
			[0.08, "80 mm", ""], "the robot says the same")
	_hear(panel, {"step_length": 0.05}, HEARD_MS + 300)
	check_equal([panel._step_length.value, panel.shown()["step_length"]], [0.05, "50 mm"], "somebody else changed it")
	panel.free()


func test_a_wish_that_does_not_come_true_goes_back_to_the_robot() -> void:
	for how: String in ["time", "refused", "not sent", "lost"]:
		var panel := _walking()
		_answer_all(panel, "out_of_range" if how == "refused" else "", GatewayLink.NOT_SENT if how == "not sent" else 1)
		panel._step_height.drag_started.emit()
		_slide(panel, 0.05, panel._step_height)
		panel._step_height.drag_ended.emit(true)
		var now_ms := HEARD_MS + (WalkSlider.WISH_LIMIT_MS if how == "time" else 1)
		if how == "time":
			_hear(panel, {}, now_ms - 1)
			check_equal(panel.shown()["step_height_asked"], "→ 50 mm", "in time")
		elif how == "lost":
			panel.refresh(now_ms, false, {})
		_hear(panel, {}, now_ms)
		panel.refresh(now_ms, true, _commands("hello"))
		check_equal([panel._step_height.value, panel.shown()["step_height"], panel.shown()["step_height_asked"]],
				[0.03, "30 mm", ""], how)
		panel.free()


# The one that is on its way can still pass through the number that was chosen last.
func test_a_number_from_the_past_ends_no_wish() -> void:
	var panel := _walking()
	panel._speed.drag_started.emit()
	_slide(panel, 0.8)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.8})
	_slide(panel, 0.5)
	panel._speed.drag_ended.emit(true)
	panel.note_asked("gait_settings", 2, HEARD_MS, {"speed": 0.5})
	_hear(panel, {"speed": 0.5}, HEARD_MS + 10)
	_hear(panel, {"speed": 0.8}, HEARD_MS + 60)
	check_equal([panel._speed.value, panel.shown()["speed"], panel.shown()["speed_asked"]], [0.5, "×0.80", "→ ×0.50"], "still asked")
	for id in [1, 2]:
		panel.take_answer({"id": id, "is_accepted": true, "reason": "", "detail": ""})
	_hear(panel, {"speed": 0.5}, HEARD_MS + 120)
	check_equal([panel.shown()["speed"], panel.shown()["speed_asked"]], ["×0.50", ""], "come true")
	panel.free()


func test_a_drag_does_not_flicker_and_a_refusal_for_haste_is_no_news() -> void:
	var panel := _walking()
	panel._speed.drag_started.emit()
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.6})
	check_equal(panel.shown()["other"], "walk: asked…", "the first")
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": ""})
	_slide(panel, 0.65)
	panel.send_due(HEARD_MS + 200)
	panel.note_asked("gait_settings", 2, HEARD_MS, {"speed": 0.65})
	check_equal(panel.shown()["other"], "walk: accepted", "what was said of the last one stays")
	var asked := _record(panel)
	panel.take_answer({"id": 2, "is_accepted": false, "reason": "rate_limited", "detail": ""})
	check_equal(panel.shown()["other"], "walk: accepted", "nobody needs to know")
	panel.send_due(HEARD_MS + 1000)
	check_equal(asked, [["gait_settings", {"speed": 0.65}]], "it goes again")
	panel.note_asked("gait_settings", 3, HEARD_MS, {"speed": 0.65})
	panel.take_answer({"id": 3, "is_accepted": false, "reason": "robot_unreachable", "detail": ""})
	check(panel.shown()["other"].contains("REFUSED"), "this one is news")
	panel.free()


func test_the_reset_asks_for_the_numbers_of_the_robot_and_leaves_the_gait() -> void:
	var panel := _walking()
	panel.take_defaults(_defaults(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal([panel.shown()["can_reset"], panel.shown()["why_not"]], [true, ""], "on")
	var asked := _record(panel)
	# In the middle of a drag of another finger, whose value waits.
	_slide(panel, 0.6)
	_slide(panel, 0.65)
	panel._reset.pressed.emit()
	check_equal(asked.back(), ["gait_settings", {"speed": 1.0, "step_length": 0.0875, "step_height": 0.0325}],
			"one command, not rounded, and no gait")
	panel.send_due(HEARD_MS + 1000)
	check_equal(asked.size(), 2, "what waited is gone")
	check_equal([panel.shown()["step_length"], panel.shown()["step_length_asked"], panel.shown()["speed_asked"]],
			["60 mm", "→ 88 mm", "→ ×1.00"], "asked for, and not said to be in use")
	panel.free()


func test_without_the_numbers_of_the_robot_there_is_no_reset() -> void:
	var panel := _walking()
	var asked := _record(panel)
	check_equal([panel.shown()["can_reset"], panel._reset.tooltip_text], [false, Labels.DEFAULTS_UNKNOWN], "none came")
	check_equal(panel.shown()["why_not"], "", "they come once a second, and the walk was heard just now")
	for after_ms: int in [CommandPanel.DEFAULTS_DUE_MS - 1, CommandPanel.DEFAULTS_DUE_MS]:
		_hear(panel, {}, HEARD_MS + after_ms)
		panel.take_motion({"enabled": true}, HEARD_MS + after_ms, FRESH_MS)
		panel.refresh(HEARD_MS + after_ms, true, _commands("hello"))
		check_equal(panel.shown()["why_not"].is_empty(), after_ms < CommandPanel.DEFAULTS_DUE_MS, "after %d ms" % after_ms)
	check_equal(panel.shown()["why_not"], Labels.CANNOT_RESET % Labels.DEFAULTS_UNKNOWN, "and why, without a pointer")
	for field: String in ["speed", "step_length", "step_height"]:
		for odd: Variant in [null, "0.1", 0.0, -1.0]:
			panel.take_defaults(_defaults().merged({field: odd}, true), HEARD_MS)
			panel.refresh(HEARD_MS, true, _commands("hello"))
			check(not panel.shown()["can_reset"], "%s is %s" % [field, odd])
	panel._reset.pressed.emit()
	check_equal(asked, [], "pressed all the same")
	panel.take_defaults(_defaults(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check(panel.shown()["can_reset"], "they came")
	_hear(panel, {}, HEARD_MS + AgedValue.LIMIT_MS)
	panel.refresh(HEARD_MS + AgedValue.LIMIT_MS, true, _commands("hello"))
	check(not panel.shown()["can_reset"], "the robot does not repeat them any more")
	panel.take_defaults(_defaults(), HEARD_MS)
	panel.refresh(HEARD_MS, false, {})
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check(not panel.shown()["can_reset"], "another connection, perhaps another robot")
	panel.take_defaults(_defaults(), HEARD_MS)
	var before := _commands("hello")
	before["types"]["gait_settings"].erase("fields")
	panel.refresh(HEARD_MS, true, before)
	check(not panel.shown()["can_reset"], "a gateway from before the step")
	panel.free()


func test_a_page_that_slept_sends_nothing_old() -> void:
	var panel := _walking()
	var asked := _record(panel)
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.6})
	_slide(panel, 0.65)
	panel.send_due(HEARD_MS + 60000)
	check_equal([asked.size(), panel.shown()["other"], panel.shown()["speed_asked"]], [1, "walk: NOT SENT", ""], "dropped, and said")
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
	check_equal([panel.shown()["step_length_asked"], panel.shown()["step_height_asked"]], ["→ 80 mm", "→ 50 mm"], "asked, and apart")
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


func test_a_walk_that_falls_silent_ends_the_drag() -> void:
	var panel := _walking()
	panel._step_height.drag_started.emit()
	_slide(panel, 0.04, panel._step_height)
	panel.refresh(HEARD_MS + AgedValue.LIMIT_MS, true, _commands("hello"))
	check_equal([panel.shown()["step_height"], panel.shown()["step_height_asked"]], [Labels.NO_DATA, ""], "no number, and no wish")
	panel.free()


func test_the_space_bar_stops() -> void:
	var panel := _on()
	var asked := _record(panel)
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	var hear := func() -> bool:
		panel._on_window_input(key)
		return panel._is_stop_key(key)
	check(hear.call(), "taken, so that it presses no button as well")
	key.echo = true
	check(hear.call(), "held down: taken")
	key.echo = false
	key.pressed = false
	check(hear.call(), "let go: taken")
	key.pressed = true
	key.keycode = KEY_ENTER
	check(not hear.call(), "another key")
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
	check_equal([panel.shown()["arm"], panel.shown()["alarm"]], ["arm: no answer yet", ""], "late")
	panel.take_answer(_refused(1))
	check(panel.shown()["arm"].contains("REFUSED"), "its answer is shown when it comes")
	panel.free()


func test_a_wish_is_not_shown_as_a_fact() -> void:
	var panel := CommandPanel.new()
	panel.refresh(HEARD_MS - 2 * ArmOrStop.SETTLED_MS, true, _commands("hello"))
	check_equal([panel.shown()["robot"], panel.shown()["gait"]], ["robot n/a", NOTHING], "the robot said nothing")
	_stay_stopped(panel, HEARD_MS)
	panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	panel.take_gait(_gait(), HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	var before := panel.shown()
	check_equal([before["robot"], before["gait"], before["speed"]], ["robot stopped", "wave", "×0.50"], "what it said")
	panel._gait.select(0)
	_slide(panel, 2.0)
	_press(panel)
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
	check_equal(panel.shown()["arm"], "arm: asked…", "on its way")
	panel.take_answer(_refused(9))
	check_equal(panel.shown()["arm"], "arm: asked…", "the answer to something else")
	panel.take_answer(_refused(1))
	check_equal(panel.shown()["arm"], "arm: REFUSED, the robot said no (no valid pose is arriving)", "refused")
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


func test_an_arm_carries_the_ticket_held_as_the_finger_came_down() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._button.came_down.emit()
	check_equal(asked, [], "not before the finger lifts")
	panel.take_ticket(_ticket("8"), HEARD_MS)
	_lift(panel)
	check_equal(asked, [["arm", {"ticket": TICKET}]], "the one of then")
	_stay_stopped(panel, HEARD_MS + 3000, "8")
	_press(panel)
	check_equal(asked.back(), ["arm", {"ticket": "8"}], "the one of now")
	panel.free()


func test_the_button_says_what_a_press_does() -> void:
	var panel := CommandPanel.new()
	check_equal(panel.shown()["button"], "STOP · space bar", "nobody said anything")
	for step in ArmOrStop.SETTLED_MS / 100 + 1:
		panel.refresh(HEARD_MS + step * 100, true, _commands("hello"))
		panel.take_ticket(_ticket(TICKET), HEARD_MS + step * 100)
	check_equal([panel.shown()["button"], panel.shown()["why_not"]],
			["STOP · space bar", Labels.CANNOT_ARM % Labels.STATE_UNKNOWN], "the robot never said what it is, and why")
	_stay_stopped(panel, HEARD_MS + 5000)
	check_equal([panel.shown()["button"], panel._button.theme_type_variation, panel.shown()["can_stop"]],
			["START", &"Arm", true], "stopped, and the space bar still stops")
	panel.take_motion({"enabled": true}, HEARD_MS + 5000, FRESH_MS)
	check_equal([panel.shown()["button"], panel._button.theme_type_variation], ["STOP · space bar", &"Stop"],
			"armed, without a refresh")
	check(not panel.shown()["can_arm"], "no arm")
	panel.free()


func test_an_arm_is_not_offered_on_a_state_nobody_measured() -> void:
	var late := func(panel: CommandPanel) -> void:
		panel.take_ticket(_ticket(TICKET), HEARD_MS + CommandPanel.ARMED_LIMIT_MS)
		panel.refresh(HEARD_MS + CommandPanel.ARMED_LIMIT_MS, true, _commands("hello"))
	var held_up := func(panel: CommandPanel) -> void:
		panel.take_motion({"enabled": false}, HEARD_MS, CommandPanel.ARMED_LIMIT_MS)
	var without_a_time := func(panel: CommandPanel) -> void: panel.take_motion({"enabled": false}, HEARD_MS, NAN)
	var odd := func(panel: CommandPanel) -> void: panel.take_motion({"enabled": "no"}, HEARD_MS, FRESH_MS)
	var lost := func(panel: CommandPanel) -> void: panel.refresh(HEARD_MS, false, {})
	var only_stop := func(panel: CommandPanel) -> void:
		var commands := _commands("hello")
		commands["types"].erase("arm")
		panel.refresh(HEARD_MS, true, commands)
	for case: Array in [["fell silent", late], ["held up on the way", held_up], ["without a time", without_a_time],
			["no state", odd], ["no connection", lost], ["the gateway takes no arm", only_stop]]:
		var panel := _on()
		check_equal(panel.shown()["button"], "START", "before: " + case[0])
		case[1].call(panel)
		check_equal([panel.shown()["button"], panel.shown()["can_arm"]], ["STOP · space bar", false], case[0])
		check_equal(panel.shown()["can_stop"], case[0] != "no connection", "a stop goes as long as there is a link: " + case[0])
		panel.free()


# Pressed twice in a hurry, or just as somebody else stopped the robot.
func test_the_tap_after_a_stop_does_not_arm() -> void:
	for is_own: bool in [true, false]:
		var panel := _on()
		var asked := _record(panel)
		panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
		if is_own:
			_press(panel)
			panel.note_asked("stop", 1, HEARD_MS)
		for after_ms in [100, 200, 300, 600, 900]:
			var now_ms: int = HEARD_MS + after_ms
			panel.take_motion({"enabled": false}, now_ms, 0.0)
			panel.take_ticket(_ticket("8"), now_ms)
			panel.refresh(now_ms, true, _commands("hello"))
			_press(panel)
		check(asked.all(func(entry: Array) -> bool: return entry[0] == "stop"), "only stops: %s" % [asked])
		check_equal(asked.size(), 6 if is_own else 5, "and every one of them went out")
		panel.free()


# Enter presses whatever has the focus.
func test_the_button_lets_go_of_the_keyboard_when_it_turns_to_arm() -> void:
	var panel := _on()
	Engine.get_main_loop().root.add_child(panel)
	panel.stop()
	check(panel._button.has_focus(), "after a stop Enter stops")
	_stay_stopped(panel, HEARD_MS + 3000, "8")
	check_equal([panel.shown()["button"], panel._button.has_focus()], ["START", false], "and does not arm")
	panel.free()


# On a slow link the robot moves long before the window hears of it.
func test_the_tap_after_an_arm_stops() -> void:
	var panel := _on()
	var asked := _record(panel)
	_press(panel)
	check_equal(panel.shown()["button"], "STOP · space bar", "as the arm goes out")
	panel.note_asked("arm", 1, HEARD_MS)
	_press(panel)
	check_equal(asked, [["arm", {"ticket": TICKET}], ["stop", {}]], "before the answer and before the robot says a word")
	panel.free()


# From here to the button on the way of the engine, see test_hold_button.gd.
func test_fingers_on_the_real_way_to_the_button() -> void:
	var panel := _on()
	var asked := _record(panel)
	Engine.get_main_loop().root.add_child(panel)
	panel.size = Vector2(900, 300)
	panel.propagate_notification(Container.NOTIFICATION_SORT_CHILDREN)
	var button := panel._button.get_global_rect().get_center()
	var beside := Vector2(850, 280)
	check(panel._button.get_global_rect().encloses(Rect2(button, Vector2.ONE)) and not panel._button.get_global_rect().has_point(beside), "laid out")
	_finger(0, button, true)
	_finger(0, button, false)
	check_equal(asked, [["arm", {"ticket": TICKET}]], "one tap on ARM is one arm, and no stop")
	_finger(0, button, true)
	_finger(0, button, false)
	check_equal(asked.slice(1), [["stop", {}]], "one tap on STOP is one stop")
	asked.clear()
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	_finger(0, beside, true)
	_finger(1, button, true)
	check_equal(asked, [["stop", {}]], "the other thumb, with one resting beside it")
	_finger(1, button, false)
	_finger(0, beside, false)
	asked.clear()
	_stay_stopped(panel, HEARD_MS + 3000, "8")
	_finger(0, button, true)
	_finger(1, button, true)
	_finger(0, button, false)
	check_equal(asked, [], "two on ARM: the newest holds it")
	_finger(1, button, false)
	check_equal(asked, [["arm", {"ticket": "8"}]], "and arms once")
	_finger(0, button, true)
	_finger(1, button, true)
	check_equal(asked.slice(1), [["stop", {}], ["stop", {}]], "each finger on STOP stops")
	for index in 2:
		_finger(index, button, false)
	check_equal(asked.size(), 3, "and nothing more")
	asked.clear()
	_stay_stopped(panel, HEARD_MS + 6000, "9")
	_finger(0, button, true)
	panel.take_motion({"enabled": true}, HEARD_MS + 6000, FRESH_MS)
	_finger(1, button, true)
	for index in 2:
		_finger(index, button, false)
	check_equal(asked, [["stop", {}]], "one held an arm that was overtaken, the other stops")
	panel.free()


# An open list has the focus, and the engine hands it every touch: the one on the button closes it and is gone.
func test_a_finger_on_stop_stops_while_a_list_is_open() -> void:
	var page := Control.new()
	var before := OptionButton.new()
	var panel := _on()
	var after := OptionButton.new()
	for list: OptionButton in [before, after]:
		list.add_item("an entry")
		list.position = Vector2(700, 400)
	for child: Control in [before, panel, after]:
		page.add_child(child)
	var asked := _record(panel)
	var button := _lay_out(page, panel)
	var beside := Vector2(850, 580)
	var root: Window = Engine.get_main_loop().root
	check(root.gui_embed_subwindows, "as the project has it: a list is a window inside this one")
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	for list: OptionButton in [before, panel._gait, panel._servo, after]:
		var name := "list %d" % [before, panel._gait, panel._servo, after].find(list)
		if list == panel._gait and list.item_count == 0:
			list.add_item("ripple")
		# One thumb on the page, and the finger that opened the list comes back for STOP.
		_finger(0, beside, true)
		list.show_popup()
		var popup := list.get_popup()
		check(popup.is_embedded() and popup.has_focus(), name + " has the focus")
		check(not Rect2(popup.position, popup.size).has_point(button), name + " leaves the button in sight")
		_finger(1, button, true)
		check_equal(asked, [["stop", {}]], name + ", a thumb on the page: once, as it comes down")
		_finger(1, button, false)
		_finger(0, beside, false)
		check_equal(asked.size(), 1, name + ": nothing as they lift")
		popup.hide()
		asked.clear()
		# The first finger still holds the list itself.
		list.show_popup()
		_finger(0, Vector2(popup.position) + Vector2(popup.size) / 2, true)
		asked.clear()
		_finger(1, button, true)
		check_equal(asked, [["stop", {}]], name + ", a finger on the list: once")
		_finger(1, button, false)
		popup.hide()
		_finger(0, beside, false)
		check_equal(asked.size(), 1, name + ": nothing more")
		asked.clear()
		# These two take the focus from the list by themselves. They must not count twice.
		for by_mouse: bool in [true, false]:
			list.show_popup()
			if by_mouse:
				_mouse(button, true)
				_mouse(button, false)
			else:
				_finger(0, button, true)
				_finger(0, button, false)
			check_equal(asked, [["stop", {}]], "%s, %s: once" % [name, "the mouse" if by_mouse else "a single finger"])
			popup.hide()
			asked.clear()
		# The mouse, with a finger on the list.
		list.show_popup()
		_finger(0, Vector2(popup.position) + Vector2(popup.size) / 2, true)
		_mouse(button, true)
		_mouse(button, false)
		check_equal(asked, [["stop", {}]], name + ", the mouse with a finger on the list: once")
		popup.hide()
		_finger(0, beside, false)
		asked.clear()
	page.free()


func test_a_finger_beside_an_open_list_does_nothing_else() -> void:
	var page := Control.new()
	var panel := _on()
	page.add_child(panel)
	var asked := _record(panel)
	var button := _lay_out(page, panel)
	var beside := Vector2(850, 580)
	var popup := panel._servo.get_popup()
	check_equal(panel.shown()["button"], "START", "offered")
	_finger(0, beside, true)
	panel._servo.show_popup()
	_finger(1, button, true)
	popup.hide()
	_finger(1, button, false)
	check_equal(asked, [], "on ARM: it closed the list, and arms nothing")
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel._servo.show_popup()
	_finger(1, Vector2(600, 550), true)
	_finger(1, Vector2(600, 550), false)
	check_equal(asked, [], "beside STOP")
	check(popup.visible, "where the engine deals with it, after this")
	_finger(1, button, true)
	check_equal(asked, [["stop", {}]], "on STOP")
	_finger(1, button, false)
	asked.clear()
	# What the engine makes for a tooltip.
	var tooltip := PopupPanel.new()
	tooltip.unfocusable = true
	tooltip.popup_window = false
	tooltip.mouse_passthrough = true
	var words := Control.new()
	words.custom_minimum_size = Vector2(40, 20)
	tooltip.add_child(words)
	page.add_child(tooltip)
	tooltip.popup(Rect2i(Vector2i(button) - Vector2i(20, 10), Vector2i(40, 20)))
	check(Rect2(tooltip.position, tooltip.size).has_point(button), "it lies over the button")
	_rest_anew(beside)
	panel._servo.show_popup()
	_finger(1, button, true)
	check_equal(asked, [["stop", {}]], "on STOP, under its tooltip")
	tooltip.hide()
	_finger(1, button, false)
	asked.clear()
	# The engine hides the first one only at the end of the frame.
	_rest_anew(beside)
	panel._servo.show_popup()
	panel._gait.add_item("ripple")
	panel._gait.show_popup()
	_finger(1, button, true)
	check_equal(asked, [["stop", {}]], "on STOP, with two lists opened in one frame")
	asked.clear()
	_stay_stopped(panel, HEARD_MS + 3000, "8")
	check_equal(panel.shown()["button"], "START", "it changed under the finger")
	popup.hide()
	_finger(1, button, false)
	check_equal(asked, [], "whose lift arms nothing")
	panel.take_motion({"enabled": true}, HEARD_MS + 3000, FRESH_MS)
	_rest_anew(beside)
	panel._servo.show_popup()
	popup.position = Vector2i(button) - popup.size / 2
	_finger(1, button, true)
	_finger(1, button, false)
	check_equal(asked, [], "an entry that covers the button is what was meant")
	popup.hide()
	_rest_anew(beside)
	panel._servo.show_popup()
	panel.refresh(HEARD_MS + 3000, false, {})
	_finger(1, button, true)
	_finger(1, button, false)
	check_equal(asked, [], "a button that is off")
	check(popup.visible, "and closes nothing")
	popup.hide()
	_finger(0, beside, false)
	page.free()


# The menu of the address is made when somebody asks for it, long after the strip.
func test_a_menu_that_is_made_later_keeps_no_stop_back() -> void:
	var page := Control.new()
	var panel := _on()
	page.add_child(panel)
	var address := LineEdit.new()
	address.position = Vector2(600, 400)
	page.add_child(address)
	var asked := _record(panel)
	var button := _lay_out(page, panel)
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	var menu := address.get_menu()
	var windows := [menu]
	for index in menu.item_count:
		if menu.get_item_submenu_node(index) != null:
			windows.append(menu.get_item_submenu_node(index))
	check(windows.size() > 1, "it has menus of its own")
	_finger(0, Vector2(850, 580), true)
	for window: PopupMenu in windows:
		_rest_anew(Vector2(850, 580))
		menu.popup(Rect2i(600, 400, 10, 10))
		if window != menu:
			window.popup(Rect2i(700, 400, 10, 10))
		check(window.has_focus(), "it has the focus")
		_finger(1, button, true)
		_finger(1, button, false)
		check_equal(asked, [["stop", {}]], "a finger on STOP: once")
		_space()
		check_equal(asked, [["stop", {}], ["stop", {}]], "the space bar: once")
		asked.clear()
		window.hide()
		menu.hide()
	_finger(0, Vector2(850, 580), false)
	page.free()


# A sharp screen packs two of its pixels into one of the page, and a panel may move to another place.
func test_the_place_of_a_finger_beside_a_list_is_that_of_the_page() -> void:
	var page := Control.new()
	var panel := _on()
	page.add_child(panel)
	var asked := _record(panel)
	var button := _lay_out(page, panel)
	page.remove_child(panel)
	_space()
	check_equal(asked, [], "a strip that is not in the window hears nothing")
	page.add_child(panel)
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	var root: Window = Engine.get_main_loop().root
	root.size = Vector2i(1800, 1200)
	root.content_scale_factor = 2.0
	_finger(0, Vector2(1200, 1000), true)
	panel._servo.show_popup()
	check(panel._servo.get_popup().has_focus(), "open")
	var above := Vector2(button.x, panel._button.get_global_rect().position.y + 3)
	_finger(1, above, true)
	_finger(1, above, false)
	check_equal(asked, [], "where the button would be without it")
	check(panel._servo.get_popup().visible, "and nothing closed")
	var right := Vector2(panel._button.get_global_rect().end.x + 40, button.y * 2.0)
	_finger(1, right, true)
	_finger(1, right, false)
	check_equal(asked, [["stop", {}]], "where it is, once also after it left the tree and came back")
	panel._servo.get_popup().hide()
	_finger(0, Vector2(1200, 1000), false)
	root.content_scale_factor = 1.0
	page.free()


func test_no_second_arm_is_offered_while_the_first_is_not_answered() -> void:
	for is_answered: bool in [true, false]:
		var panel := _on()
		_press(panel)
		panel.note_asked("arm", 1, HEARD_MS)
		var until_ms := 1200 if is_answered else CommandPanel.ANSWER_LIMIT_MS
		var offered_after := NAN
		for after_ms in range(0, 6000, 100):
			if is_answered and after_ms == until_ms:
				panel.take_answer(_refused(1))
			panel.take_motion({"enabled": false}, HEARD_MS + after_ms, 0.0)
			panel.take_ticket(_ticket("8"), HEARD_MS + after_ms)
			panel.refresh(HEARD_MS + after_ms, true, _commands("hello"))
			if panel.shown()["can_arm"] and is_nan(offered_after):
				offered_after = after_ms
		check_equal(offered_after, float(until_ms + ArmOrStop.SETTLED_MS), "settled anew after it, answered: %s" % is_answered)
		panel.free()


# With events, in the way they come to the button.
func test_every_press_on_stop_stops_whatever_became_of_the_one_before() -> void:
	var panel := _on()
	panel._button.size = CommandPanel.BUTTON_SIZE
	var asked := _record(panel)
	panel._button._gui_input(_enter(true))
	# It is released in another window, and the robot is not heard any more.
	panel.refresh(HEARD_MS + CommandPanel.ARMED_LIMIT_MS, true, _commands("hello"))
	for time in 2:
		panel._button._gui_input(_click(true))
		panel._button._gui_input(_click(false))
	check_equal(asked, [["stop", {}], ["stop", {}]], "every one, and no arm of the Enter")
	panel._button._gui_input(_enter(true))
	panel._button._gui_input(_enter(true))
	check_equal(asked.size(), 4, "nor does a key that was never let go keep one back")
	panel.free()


func test_only_a_lift_on_the_button_arms() -> void:
	var cancelled := _click(false)
	cancelled.canceled = true
	var made_up := _click(false)
	made_up.device = -2
	var to_window := func(panel: CommandPanel) -> void: panel._button.notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
	var to_focus := func(panel: CommandPanel) -> void: panel._button.notification(Control.NOTIFICATION_FOCUS_EXIT)
	var by := func(event: InputEvent) -> Callable: return func(panel: CommandPanel) -> void: panel._button._gui_input(event)
	var not_sent := "arm: NOT SENT, " + Labels.BROKEN_OFF
	for case: Array in [["lifted", by.call(_click(false)), 1, ""], ["slid off", by.call(_click(false, Vector2(-5, 5))), 0, ""],
			["cancelled", by.call(cancelled), 0, not_sent], ["made up by the engine", by.call(made_up), 0, not_sent],
			["the window lost the keyboard", to_window, 0, not_sent], ["the button did", to_focus, 0, not_sent]]:
		var panel := _on()
		panel._button.size = CommandPanel.BUTTON_SIZE
		var asked := _record(panel)
		panel._button._gui_input(_click(true))
		case[1].call(panel)
		check_equal([asked.size(), panel.shown()["arm"]], [case[2], case[3]], case[0])
		panel._button._gui_input(_click(false))
		check_equal(asked.size(), case[2], "nothing is left of it: " + case[0])
		panel.free()


func test_a_link_lost_under_the_finger_ends_the_arm() -> void:
	var panel := _on()
	panel._button.size = CommandPanel.BUTTON_SIZE
	var asked := _record(panel)
	panel._button._gui_input(_click(true))
	panel.refresh(HEARD_MS, false, {})
	panel._button._gui_input(_click(false))
	panel._button._gui_input(_click(true))
	check_equal([asked, panel.shown()["arm"]], [[], "arm: NOT SENT, " + Labels.OVERTAKEN], "said, and the button is off")
	panel.free()


func test_losing_the_window_without_a_press_says_nothing() -> void:
	var panel := _on()
	panel._button.notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
	check_equal(panel.shown()["arm"], "", "nothing was kept back")
	panel.free()


func test_one_report_alone_never_offers_an_arm() -> void:
	check(CommandPanel.ARMED_LIMIT_MS <= ArmOrStop.SETTLED_MS, "it is out of date before it has settled")
	var panel := CommandPanel.new()
	panel.take_motion({"enabled": false}, HEARD_MS, 0.0)
	for after_ms in range(0, 3000, 10):
		panel.take_ticket(_ticket(TICKET), HEARD_MS + after_ms)
		panel.refresh(HEARD_MS + after_ms, true, _commands("hello"))
		if panel.shown()["can_arm"]:
			check(false, "an arm after %d ms" % after_ms)
			break
	panel.free()


func test_stop_works_as_soon_as_the_gateway_said_hello() -> void:
	var panel := CommandPanel.new()
	var asked := _record(panel)
	panel.take_commands(_commands("hello"))
	_press(panel)
	check_equal([panel._button.disabled, asked], [false, [["stop", {}]]], "without a refresh")
	panel.take_commands({})
	check(panel._button.disabled, "and is off with the link")
	panel.free()


func test_no_arm_is_offered_while_a_stop_is_not_confirmed() -> void:
	var panel := _on()
	panel.note_asked("stop", 1, HEARD_MS)
	panel.stop()
	panel.refresh(HEARD_MS, true, _commands("hello"))
	check_equal(panel.shown()["why_not"], "", "the ticket that ended with it is not missed yet")
	for after_ms in range(0, 3000, 100):
		# Each of them says how it was before the stop.
		panel.take_motion({"enabled": false}, HEARD_MS + after_ms, float(after_ms) if after_ms < 900 else 899.0)
		if after_ms < 900 + CommandPanel.REPORT_MARGIN_MS:
			panel.take_ticket(_ticket("8"), HEARD_MS + after_ms)
			panel.refresh(HEARD_MS + after_ms, true, _commands("hello"))
			check(not panel.shown()["can_arm"], "%d ms after the stop" % after_ms)
	panel.free()


func test_a_press_means_what_the_button_said_when_it_began() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel._button.came_down.emit()
	check_equal(asked, [["stop", {}]], "a stop does not wait for the finger to lift")
	_stay_stopped(panel, HEARD_MS + 3000, "8")
	check_equal(panel.shown()["button"], "START", "the word changed under the finger")
	_lift(panel)
	check_equal(asked, [["stop", {}]], "and it lifts from what was a stop")
	panel._button.came_down.emit()
	panel.take_motion({"enabled": true}, HEARD_MS + 3000, FRESH_MS)
	check_equal(panel.shown()["button"], "STOP · space bar", "somebody else armed it")
	_lift(panel)
	check_equal(asked, [["stop", {}]], "neither an arm nor a stop")
	check_equal(panel.shown()["arm"], "arm: NOT SENT, " + Labels.OVERTAKEN, "and why")
	panel.free()


func test_a_stop_under_the_finger_ends_the_arm() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._button.came_down.emit()
	panel.stop()
	_lift(panel)
	check_equal(asked, [["stop", {}]], "the space bar during the press")
	panel.free()


func test_a_finger_that_slid_off_does_not_arm() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel._button.came_down.emit()
	panel._button.slid_off.emit()
	panel._button.lifted.emit()
	check_equal(asked, [], "nothing is left of that press")
	panel.free()


func test_a_stop_does_not_wait_for_a_walk_change() -> void:
	var panel := _walking()
	var asked := _record(panel)
	panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
	panel._speed.drag_started.emit()
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.6})
	_slide(panel, 0.65)
	for time in 3:
		_press(panel)
	check_equal(asked.slice(1), [["stop", {}], ["stop", {}], ["stop", {}]], "each at once, while a change waits")
	panel.free()


func test_the_answer_to_an_arm_is_not_lost_to_a_walk_change() -> void:
	var panel := _walking()
	panel.note_asked("arm", 1, HEARD_MS)
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 2, HEARD_MS, {"speed": 0.6})
	_slide(panel, 0.65)
	panel.send_due(HEARD_MS + 60000)
	check_equal(panel.shown()["other"], "walk: NOT SENT", "the change was dropped")
	panel.take_answer(_refused(1))
	check(panel.shown()["arm"].contains("no valid pose is arriving"), "and the arm is still answered")
	panel.free()


func test_a_dropped_walk_change_leaves_the_answer_of_the_servos() -> void:
	var panel := _walking()
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.6})
	_slide(panel, 0.65)
	panel.note_asked("servo_speed", 2, HEARD_MS)
	panel.send_due(HEARD_MS + 60000)
	panel.take_answer(_refused(2))
	check(panel.shown()["other"].begins_with("servo speed: REFUSED"), "said")
	panel.free()


func test_a_stop_takes_the_old_word_about_an_arm_away() -> void:
	var panel := _on()
	panel.note_asked("arm", 1, HEARD_MS)
	panel.note_asked("stop", 2, HEARD_MS)
	check_equal(panel.shown()["arm"], "arm: asked…", "not while its answer is due")
	panel.take_answer({"id": 1, "is_accepted": true, "reason": "", "detail": "armed"})
	panel.note_asked("stop", 3, HEARD_MS)
	check_equal(panel.shown()["arm"], "", "it is over")
	panel.free()


# The next connection can be there before a refresh saw that the last one is gone.
func test_what_was_known_of_a_robot_is_forgotten_for_the_next() -> void:
	var panel := _walking()
	panel.take_defaults(_defaults(), HEARD_MS)
	var asked := _record(panel)
	# Late enough for the change that waits not to wait for an answer any more.
	var later_ms := HEARD_MS + WalkRequests.ANSWER_LIMIT_MS + 1
	_slide(panel, 0.6)
	panel.note_asked("gait_settings", 1, HEARD_MS, {"speed": 0.6})
	_slide(panel, 0.65)
	panel.note_asked("arm", 2, HEARD_MS)
	panel.forget()
	check(not panel.shown()["can_stop"], "nothing is offered until the next one says what it takes")
	asked.clear()
	panel.send_due(later_ms)
	panel.take_gait(_gait(), later_ms)
	panel.refresh(later_ms, true, _commands("hello"))
	panel._reset.pressed.emit()
	_press(panel)
	check_equal(asked, [["stop", {}]], "no change, no defaults and no arm of the one before")
	check_equal([panel.shown()["robot"], panel.shown()["speed_asked"]], ["robot n/a", ""], "and nothing shown of it")
	panel.take_answer({"id": 2, "is_accepted": true, "reason": "", "detail": "armed"})
	check_equal(panel.shown()["arm"], "arm: NO ANSWER, the connection was lost", "nor its answer")
	panel.free()


func test_without_a_ticket_no_arm_is_sent() -> void:
	var panel := CommandPanel.new()
	var asked := _record(panel)
	for step in range(0, 2001, 100):
		var now_ms: int = HEARD_MS + step
		for odd: Dictionary in [{}, {"ticket": 7.0, "valid_ms": 1000.0}, {"ticket": "", "valid_ms": 1000.0}, {"ticket": "7"}]:
			panel.take_ticket(odd, now_ms)
		panel.take_motion({"enabled": false}, now_ms, FRESH_MS)
		panel.refresh(now_ms, true, _commands("hello"))
	var said := panel.shown()
	check_equal([said["can_stop"], said["can_arm"], said["why_not"]],
			[true, false, Labels.CANNOT_ARM % Labels.NO_TICKET], "not offered, and why")
	_press(panel)
	check_equal(asked, [["stop", {}]], "the button is a stop")
	panel.free()


func test_a_ticket_does_not_outlast_the_silence_of_the_bridge() -> void:
	var panel := _on()
	for after_ms: int in [TICKET_LIFE_MS - 1, TICKET_LIFE_MS]:
		panel.take_motion({"enabled": false}, HEARD_MS + after_ms, FRESH_MS)
		panel.refresh(HEARD_MS + after_ms, true, _commands("hello"))
		check_equal(panel.shown()["can_arm"], after_ms < TICKET_LIFE_MS, "after %d ms" % after_ms)
	panel.free()


# It ended since the last refresh.
func test_a_ticket_that_just_ended_is_said_and_not_sent() -> void:
	var panel := _on()
	var asked := _record(panel)
	panel.send_due(HEARD_MS + TICKET_LIFE_MS)
	_press(panel)
	check_equal([asked, panel.shown()["arm"]], [[], "arm: NOT SENT, " + Labels.NO_TICKET], "said")
	panel.free()


# The gateway may still be sending the old one: the stop is not there yet.
func test_a_stop_ends_the_ticket_that_was_held() -> void:
	var by_hand := func(panel: CommandPanel) -> void: panel.stop()
	var by_somebody_else := func(panel: CommandPanel) -> void:
		panel.take_motion({"enabled": true}, HEARD_MS, FRESH_MS)
		panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	var by_the_link := func(panel: CommandPanel) -> void:
		panel.refresh(HEARD_MS, false, {})
		panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	for case: Array in [["own", by_hand], ["of the joypad", by_somebody_else], ["lost connection", by_the_link]]:
		var panel := _on()
		check_equal(_has_ticket(panel), true, "before")
		case[1].call(panel)
		check_equal(_has_ticket(panel), false, "dropped: " + case[0])
		panel.take_ticket(_ticket(TICKET), HEARD_MS)
		check_equal(_has_ticket(panel), false, "the same again: " + case[0])
		panel.take_ticket(_ticket("8"), HEARD_MS)
		check_equal(_has_ticket(panel), true, "a fresh one: " + case[0])
		panel.free()


# A robot at rest says so ten times a second.
func test_a_robot_that_stays_stopped_ends_no_ticket() -> void:
	var panel := _on()
	for report in 2:
		panel.take_motion({"enabled": false}, HEARD_MS, FRESH_MS)
	check_equal([_has_ticket(panel), panel.shown()["can_arm"]], [true, true], "still held")
	panel.free()


# Of a robot that says that it is stopped.
func _has_ticket(panel: CommandPanel) -> bool:
	panel.refresh(HEARD_MS, true, _commands("hello"))
	return panel.shown()["why_not"] != Labels.CANNOT_ARM % Labels.NO_TICKET


# test/check_commands.gd presses with a real mouse.
func _press(panel: CommandPanel) -> void:
	panel._button.came_down.emit()
	_lift(panel)


func _click(is_down: bool, at := Vector2(5, 5)) -> InputEventMouseButton:
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.position = at
	click.pressed = is_down
	return click


func _finger(index: int, at: Vector2, is_down: bool) -> void:
	var touch := InputEventScreenTouch.new()
	touch.index = index
	touch.position = at
	touch.pressed = is_down
	Input.parse_input_event(touch)
	Input.flush_buffered_events()


## When a list closes the engine forgets which finger it makes clicks of, and the next one that comes
## down would be that finger. It takes the focus from a list, which is not what these tests are about.
func _rest_anew(at: Vector2) -> void:
	_finger(0, at, false)
	_finger(0, at, true)


func _space() -> void:
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	Input.parse_input_event(key)
	Input.flush_buffered_events()


func _mouse(at: Vector2, is_down: bool) -> void:
	var click := _click(is_down, at)
	click.global_position = at
	Input.parse_input_event(click)
	Input.flush_buffered_events()


## In a page of 900 by 600, the strip in its upper half. Returns the middle of the button.
func _lay_out(page: Control, panel: CommandPanel) -> Vector2:
	page.size = Vector2(900, 600)
	Engine.get_main_loop().root.add_child(page)
	# The engine keeps a list inside its window, and that of a test is tiny.
	Engine.get_main_loop().root.size = Vector2i(900, 600)
	panel.size = Vector2(900, 300)
	panel.propagate_notification(Container.NOTIFICATION_SORT_CHILDREN)
	return panel._button.get_global_rect().get_center()


func _enter(is_down: bool) -> InputEventKey:
	var key := InputEventKey.new()
	key.keycode = KEY_ENTER
	key.pressed = is_down
	return key


func _lift(panel: CommandPanel) -> void:
	panel._button.lifted.emit()


# As a robot at rest does it, ten times a second, for long enough to be offered an arm at `until_ms`.
func _stay_stopped(panel: CommandPanel, until_ms: int, ticket := TICKET) -> void:
	for now_ms in range(until_ms - ArmOrStop.SETTLED_MS, until_ms + 1, 100):
		panel.take_motion({"enabled": false}, now_ms, 0.0)
		panel.take_ticket(_ticket(ticket), now_ms)
		panel.refresh(now_ms, true, _commands("hello"))


func _ticket(number: String) -> Dictionary:
	return {"ticket": number, "valid_ms": float(TICKET_LIFE_MS)}


# Connected to a robot that is stopped and can be armed.
func _on() -> CommandPanel:
	var panel := CommandPanel.new()
	_stay_stopped(panel, HEARD_MS)
	return panel


# Connected to a robot that says how it walks.
func _walking() -> CommandPanel:
	var panel := _on()
	_hear(panel, {}, HEARD_MS)
	panel.refresh(HEARD_MS, true, _commands("hello"))
	return panel


func _hear(panel: CommandPanel, changed: Dictionary, now_ms: int) -> void:
	panel.take_gait(_gait().merged(changed, true), now_ms)


func _defaults() -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text("gait_defaults.json"))["data"]


# As the window and the gateway do it: every command gets an id and an answer at once.
func _answer_all(panel: CommandPanel, refusal := "", id := 1) -> void:
	panel.asked.connect(func(command: String, fields: Dictionary) -> void:
		panel.note_asked(command, id, panel._now_ms, fields)
		panel.take_answer({"id": id, "is_accepted": refusal.is_empty(), "reason": refusal, "detail": ""}))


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

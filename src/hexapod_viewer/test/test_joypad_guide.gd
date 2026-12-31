extends "res://test/suite.gd"

const Controls := preload("res://joypad_controls.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const JoypadGuide := preload("res://joypad_guide.gd")
const JoypadIcon := preload("res://joypad_icon.gd")
const JoypadLayout := preload("res://joypad_layout.gd")
const Labels := preload("res://labels.gd")

const HEARD_MS := 1000
const OLD_MS := HEARD_MS + 1000


func _data(feed: String) -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text(feed + ".json"))["data"]


## A field that is added to joypad/state, and so to the recorded frame, fails here until the guide has it.
func test_every_control_of_the_joypad_has_one_row() -> void:
	var fields := []
	for control: String in Controls.CONTROLS:
		fields.append_array(Controls.CONTROLS[control]["fields"])
	fields.sort()
	var sent := _data("joypad").keys()
	sent.sort()
	check_equal(fields, sent, "the fields of the rows, and those the robot sends")
	check_equal(Controls.CONTROLS.keys(), Labels.JOYPAD_CONTROLS.keys(), "each has its words, and no words are left over")
	var guide := JoypadGuide.new()
	check_equal(guide.shown()["rows"], JoypadLayout.in_order(), "and each is in the guide, as it lies on the pad")
	check_equal(guide.shown()["rows"].size(), Controls.CONTROLS.size(), "none twice, none left out")
	for control: String in Controls.CONTROLS:
		var said: Array = guide._words[control].map(func(label: Label) -> String: return label.text)
		check_equal(said, Labels.JOYPAD_CONTROLS[control], "words of %s" % control)
		check(not said[0].is_empty() and not said[1].is_empty(), "%s says something" % control)
	guide.free()


func test_each_button_lights_its_own_row() -> void:
	for control: String in Controls.CONTROLS:
		for field: String in Controls.CONTROLS[control]["fields"]:
			var guide := JoypadGuide.new()
			var data := _data("joypad")
			for other: String in data:
				data[other] = 0.0 if typeof(data[other]) == TYPE_FLOAT else false
			guide.take_joypad(data, HEARD_MS)
			check_equal(guide.shown()["lit"], [], "nothing is pressed")
			if control == "tilt":
				guide.free()
				continue  # No button, and lit for another reason: see the test of its symbol.
			data[field] = 1.0 if typeof(data[field]) == TYPE_FLOAT else true
			guide.take_joypad(data, HEARD_MS)
			check_equal(guide.shown()["lit"], [field], "only this one")
			check_equal(guide._icons[control].lit(), [field], "in the row of %s" % control)
			check_equal(guide._drawing._icons[control].lit(), [field], "and at its place on the drawing")
			guide.free()


func test_the_recorded_joypad() -> void:
	var guide := JoypadGuide.new()
	guide.refresh(HEARD_MS)
	check_equal(guide.shown()["joypad"], Labels.JOYPAD_OF_ROBOT % Labels.NO_DATA, "nobody said that there is one")
	check_equal(guide.shown()["buttons"], Labels.JOYPAD_BUTTONS % Labels.NO_DATA, "nor what it does")
	guide.take_joypad(_data("joypad"), HEARD_MS)
	guide.take_status(_data("status"), HEARD_MS)
	guide.take_gait(_data("gait"), HEARD_MS)
	guide.take_source(_data("pose_source"), HEARD_MS)
	guide.refresh(HEARD_MS)
	check_equal(guide.shown()["joypad"], Labels.JOYPAD_OF_ROBOT % Labels.JOYPAD_HEARD, "heard")
	check_equal(guide.shown()["buttons"], Labels.JOYPAD_BUTTONS % Labels.JOYPAD_LIVE, "live")
	check_equal(guide.shown()["lit"],
			["start", "left_x", "left_y", "triangle", "r2", "l1", "right_x", "right_y", "tilt_roll", "tilt_pitch", "r3"], "what was pressed")
	for icons: Dictionary in [guide._icons, guide._drawing._icons]:
		var lean: Vector2 = icons["left_stick"].lean()
		check(lean.x < 0.0 and lean.y < 0.0, "left and away is left and up: %s" % lean)
		check(lean.length() <= 1.0001, "and stays in the ring")
	guide.free()


func test_the_tilt_is_said_live_and_only_while_it_is_measured() -> void:
	var guide := JoypadGuide.new()
	var said := func(tilt: String, follows: String) -> void:
		guide.refresh(HEARD_MS)
		check_equal(guide.shown()["tilt"], Labels.JOYPAD_TILT % [tilt, follows], "tilt")
	said.call(Labels.NO_DATA, Labels.NO_DATA)
	guide.take_joypad(_data("joypad"), HEARD_MS)
	said.call("roll +8.6°, pitch -5.7°", Labels.NO_DATA)
	guide.take_gait(_data("gait"), HEARD_MS)
	said.call("roll +8.6°, pitch -5.7°", Labels.NO_DATA)
	guide.take_source({"text": "walk"}, HEARD_MS)
	said.call("roll +8.6°, pitch -5.7°", "yes")
	for source: String in ["maya", "none"]:
		guide.take_source({"text": source}, HEARD_MS)
		said.call("roll +8.6°, pitch -5.7°", "no")
	guide.take_source({"text": "walk"}, HEARD_MS)
	guide.take_gait({"tilt_from_joypad": false}, HEARD_MS)
	said.call("roll +8.6°, pitch -5.7°", "no")
	guide.take_gait({"tilt_from_joypad": "no"}, HEARD_MS)
	said.call("roll +8.6°, pitch -5.7°", Labels.NO_DATA)
	guide.take_joypad({"tilt_known": false, "tilt_roll": 0.3, "tilt_pitch": 0.3}, HEARD_MS)
	said.call(Labels.JOYPAD_NO_SENSOR, Labels.NO_DATA)
	check_equal(guide.shown()["lit"], [], "and nothing is drawn as leaning")
	guide.take_joypad({"start": true}, HEARD_MS)
	said.call(Labels.NO_DATA, Labels.NO_DATA)
	guide.take_joypad({"tilt_known": true, "tilt_roll": 0.3}, HEARD_MS)
	said.call(Labels.NO_DATA, Labels.NO_DATA)
	guide.take_joypad(_data("joypad"), HEARD_MS)
	guide.take_gait(_data("gait"), HEARD_MS)
	guide.refresh(OLD_MS)
	check_equal(guide.shown()["tilt"], Labels.JOYPAD_TILT % [Labels.NO_DATA, Labels.NO_DATA], "both fell silent")
	guide.free()


## Lit means that the body follows, not that the joypad leans.
func test_the_symbol_of_the_tilt_is_lit_only_while_the_body_follows() -> void:
	var guide := JoypadGuide.new()
	var check_lit := func(is_lit: bool, when: String) -> void:
		guide.refresh(HEARD_MS)
		for icon: JoypadIcon in [guide._icons["tilt"], guide._drawing._icons["tilt"]]:
			check_equal(icon.lit(), ["tilt_roll", "tilt_pitch"] if is_lit else [], when)
	check_lit.call(false, "nothing is heard")
	guide.take_joypad(_data("joypad"), HEARD_MS)
	check_lit.call(false, "the robot does not say")
	check_equal(guide._drawing._icons["tilt"].horizon().size(), 2, "but the horizon leans")
	guide.take_gait(_data("gait"), HEARD_MS)
	check_lit.call(false, "nor whose poses it follows")
	for source: String in ["maya", "none", "walk"]:
		guide.take_source({"text": source}, HEARD_MS)
		check_lit.call(source == "walk", source)
	guide.take_joypad({"tilt_known": true, "tilt_roll": 0.0, "tilt_pitch": 0.0}, HEARD_MS)
	check_lit.call(true, "a level joypad is followed too")
	guide.take_gait({"tilt_from_joypad": false}, HEARD_MS)
	check_lit.call(false, "switched off")
	guide.take_gait(_data("gait"), HEARD_MS)
	guide.take_joypad({"tilt_known": false, "tilt_roll": 0.3, "tilt_pitch": 0.3}, HEARD_MS)
	check_lit.call(false, "without a sensor")
	check_equal(guide._drawing._icons["tilt"].horizon().size(), 0, "and without a horizon")
	guide.take_joypad(_data("joypad"), HEARD_MS)
	guide.refresh(OLD_MS)
	check_equal(guide._drawing._icons["tilt"].lit(), [], "all fell silent")
	guide.free()


func test_the_horizon_leans_as_the_joypad() -> void:
	var icon := JoypadIcon.new("tilt")
	check(icon.horizon().is_empty(), "nothing is heard")
	icon.show_values({"tilt_known": 1.0, "tilt_roll": 0.0, "tilt_pitch": 0.0})
	var level := icon.horizon()
	check_equal(level[0].y, level[1].y, "level")
	icon.show_values({"tilt_known": 1.0, "tilt_roll": 0.3, "tilt_pitch": 0.0})
	check(icon.horizon()[0].y < icon.horizon()[1].y, "the left side up is up on the left")
	icon.show_values({"tilt_known": 1.0, "tilt_roll": 0.0, "tilt_pitch": 0.3})
	check(icon.horizon()[0].y > level[0].y, "the far side down brings it down")
	icon.show_values({"tilt_known": 0.0, "tilt_roll": 0.3, "tilt_pitch": 0.3})
	check(icon.horizon().is_empty(), "a level line would say that it is held level")
	icon.free()


## The last thing that was heard must not go on looking pressed.
func test_a_silent_joypad_presses_nothing() -> void:
	var guide := JoypadGuide.new()
	guide.take_joypad(_data("joypad"), HEARD_MS)
	guide.take_status(_data("status"), HEARD_MS)
	guide.refresh(OLD_MS)
	for icon: JoypadIcon in guide._icons.values() + guide._drawing._icons.values():
		check_equal(icon.lit(), [], "nor is a symbol lit")
	check_equal([guide.shown()["lit"], guide.shown()["buttons"]], [[], Labels.JOYPAD_BUTTONS % Labels.NO_DATA], "the feed went silent")
	check_equal(guide.shown()["joypad"], Labels.JOYPAD_OF_ROBOT % Labels.NO_DATA, "and the status too")
	for age_s: Variant in [-1.0, 1.0, 60.0, null, "0.1", NAN]:
		guide.take_status({"joypad_state_age_s": age_s}, OLD_MS)
		guide.refresh(OLD_MS)
		check_equal(guide.shown()["joypad"], Labels.JOYPAD_OF_ROBOT % Labels.NO_DATA, "age %s" % age_s)
	guide.free()


func test_a_field_that_is_no_value_is_not_shown() -> void:
	var guide := JoypadGuide.new()
	guide.take_joypad({"start": "yes", "l2": null, "r2": NAN, "l1": true}, HEARD_MS)
	check_equal(guide.shown()["lit"], ["l1"], "only what is a value")
	guide.free()


## Its buttons command nothing, so a click on one must leave the keyboard to STOP.
func test_nothing_in_it_takes_the_keyboard() -> void:
	var guide := JoypadGuide.new()
	var buttons := guide.find_children("*", "BaseButton", true, false)
	check_equal(buttons.size(), 1, "the one that closes it")
	for button: BaseButton in buttons:
		check_equal(button.focus_mode, Control.FOCUS_NONE, "focus")
		check(button.custom_minimum_size.x >= 44.0 and button.custom_minimum_size.y >= 44.0, "large enough for a finger")
	check(not guide.visible, "closed at first")
	guide.toggle()
	check(guide.visible, "open")
	buttons[0].pressed.emit()
	check(not guide.visible, "closed")
	guide.free()


## Without a source of poses the sticks move nothing, and the rows below would promise too much.
func test_it_says_whose_poses_move_the_robot() -> void:
	var guide := JoypadGuide.new()
	guide.refresh(HEARD_MS)
	check_equal(guide.shown()["poses"], Labels.JOYPAD_POSES % Labels.NO_DATA, "nobody said")
	for source: String in ["walk", "maya", "none"]:
		guide.take_source({"text": source}, HEARD_MS)
		guide.refresh(HEARD_MS)
		check_equal(guide.shown()["poses"], Labels.JOYPAD_POSES % Labels.JOYPAD_SOURCES[source], source)
	for data: Dictionary in [{"text": "blender"}, {"text": 1}, {}]:
		guide.take_source(data, HEARD_MS)
		guide.refresh(HEARD_MS)
		check_equal(guide.shown()["poses"], Labels.JOYPAD_POSES % Labels.NO_DATA, "%s" % data)
	guide.take_source({"text": "walk"}, HEARD_MS)
	guide.refresh(OLD_MS)
	check_equal(guide.shown()["poses"], Labels.JOYPAD_POSES % Labels.NO_DATA, "the bridge fell silent")
	guide.free()

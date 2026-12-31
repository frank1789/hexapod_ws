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
	guide.refresh(HEARD_MS)
	check_equal(guide.shown()["joypad"], Labels.JOYPAD_OF_ROBOT % Labels.JOYPAD_HEARD, "heard")
	check_equal(guide.shown()["buttons"], Labels.JOYPAD_BUTTONS % Labels.JOYPAD_LIVE, "live")
	check_equal(guide.shown()["lit"],
			["start", "left_x", "left_y", "triangle", "r2", "l1", "right_x", "right_y", "r3"], "what was pressed")
	for icons: Dictionary in [guide._icons, guide._drawing._icons]:
		var lean: Vector2 = icons["left_stick"].lean()
		check(lean.x < 0.0 and lean.y < 0.0, "left and away is left and up: %s" % lean)
		check(lean.length() <= 1.0001, "and stays in the ring")
	guide.free()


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

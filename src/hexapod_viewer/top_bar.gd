extends HFlowContainer
## The name, the clock of the robot, the state of the connection and of the sensors.

signal address_typed(typed: String)
signal layout_chosen(preset: String)
signal help_asked
signal log_asked

const Chip := preload("res://chip.gd")
const JoypadGuide := preload("res://joypad_guide.gd")
const Labels := preload("res://labels.gd")
const Layout := preload("res://layout.gd")
const Palette := preload("res://palette.gd")

const ADDRESS_WIDTH := 170.0
const INFRARED_COLOURS := {
	Labels.OK: Palette.GOOD, Labels.OFF: Palette.MUTED, Labels.NOT_AVAILABLE: Palette.MUTED,
}
const INFRARED_TOOLTIPS := {
	Labels.OFF: Labels.INFRARED_OFF_TOOLTIP, Labels.NOT_AVAILABLE: Labels.LAYER_NOT_AVAILABLE,
}

var _clock := Label.new()
var _link := Chip.new()
var _camera := Chip.new()
var _infrared := Chip.new()
var _imu := Chip.new()
var _servo := Chip.new()
var _address_row := HBoxContainer.new()
var _address := LineEdit.new()
var _page := ""
var _layouts := OptionButton.new()


func _init() -> void:
	add_theme_constant_override("h_separation", 10)
	add_theme_constant_override("v_separation", 8)
	var help := JoypadGuide.button(Labels.HELP, Labels.HELP_TOOLTIP, help_asked.emit)
	var log_button := JoypadGuide.button(Labels.LOG, Labels.LOG_TOOLTIP, log_asked.emit)
	log_button.remove_theme_font_size_override("font_size")
	var title := Label.new()
	title.theme_type_variation = &"Title"
	title.text = Labels.NAME
	_clock.theme_type_variation = &"Small"
	_clock.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_address.placeholder_text = Labels.ADDRESS_HINT
	_address.tooltip_text = Labels.ADDRESS_TOOLTIP
	_address.custom_minimum_size.x = ADDRESS_WIDTH
	_address.text_submitted.connect(func(typed: String) -> void: address_typed.emit(typed))
	var button := Button.new()
	button.text = Labels.CONNECT
	button.pressed.connect(func() -> void: address_typed.emit(_address.text))
	_address_row.add_child(_address)
	_address_row.add_child(button)
	_layouts.tooltip_text = Labels.LAYOUT_TOOLTIP
	for preset: String in Layout.PRESETS:
		_layouts.add_item(Labels.LAYOUT_NAMES[preset])
		_layouts.set_item_metadata(-1, preset)
	_layouts.item_selected.connect(func(index: int) -> void: layout_chosen.emit(_layouts.get_item_metadata(index)))
	var layout_row := HBoxContainer.new()
	layout_row.add_theme_constant_override("separation", 6)
	var layout_name := Label.new()
	layout_name.theme_type_variation = &"Small"
	layout_name.text = Labels.LAYOUT
	layout_row.add_child(layout_name)
	layout_row.add_child(_layouts)
	for child: Control in [help, log_button, title, _clock, layout_row, _address_row, _link, _camera, _infrared, _imu, _servo]:
		add_child(child)
	_servo.say(Labels.SERVO_NO_FEEDBACK, Palette.WARNING, true)
	_servo.tooltip_text = Labels.SERVO_TOOLTIP


## The list of the layouts, open or not: the space bar has to stop the robot there too.
func layouts() -> OptionButton:
	return _layouts


func show_layout(preset: String) -> void:
	_layouts.select(Layout.PRESETS.keys().find(preset))


## A page can read only the gateway it came from: that is named, and there is nothing to type.
func name_page(host: String) -> void:
	_page = Labels.GATEWAY % host
	_address_row.hide()


func address() -> String:
	return _address.text


func set_address(text_typed: String) -> void:
	_address.text = text_typed


func ask_again() -> void:
	_address.grab_focus()


func leave_address() -> void:
	_address.release_focus()


## `clock_ms` since 1970, or NAN; the rest as the chips are to say it.
func show_state(clock_ms: float, problem: String, is_connected: bool, camera: String, camera_is_live: bool,
		infrared: String, imu_is_live: bool) -> void:
	_clock.text = _page + Labels.ROS_TIME % (
			Labels.NOT_AVAILABLE if is_nan(clock_ms) or not is_connected
			else Labels.UTC % Time.get_time_string_from_unix_time(int(clock_ms / 1000.0)))
	if is_connected:
		_link.say(Labels.CONNECTED, Palette.GOOD)
	else:
		_link.say(Labels.CONNECTING if problem.is_empty() else "%s (%s)" % [Labels.CONNECTING, problem], Palette.WARNING)
	_camera.say(Labels.CAMERA % camera, Palette.GOOD if camera_is_live else Palette.WARNING)
	_infrared.say(Labels.INFRARED % infrared, INFRARED_COLOURS.get(infrared, Palette.WARNING))
	_infrared.tooltip_text = INFRARED_TOOLTIPS.get(infrared, "")
	_imu.say(Labels.IMU % (Labels.OK if imu_is_live else Labels.NO_DATA), Palette.GOOD if imu_is_live else Palette.MUTED)


## What the bar says, for a test.
func shown() -> Dictionary:
	return {
		"layout": _layouts.text, "link": _link.text(), "camera": _camera.text(), "infrared": _infrared.text(), "imu": _imu.text(),
		"clock": _clock.text,
	}

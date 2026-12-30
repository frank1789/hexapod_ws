extends PanelContainer
## What each control of the joypad does, with its picture, and what is pressed just now. It lies over
## the panels and below the strip of the commands, so that STOP stays in sight and in reach.

const AgedValue := preload("res://aged_value.gd")
const Controls := preload("res://joypad_controls.gd")
const JoypadIcon := preload("res://joypad_icon.gd")
const JoypadState := preload("res://joypad_state.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const RobotMotion := preload("res://robot_motion.gd")

const WIDTH := 480.0
## For a finger.
const BUTTON_SIZE := Vector2(44, 44)
const BUTTON_FONT_SIZE := 22

var _joypad := JoypadState.new()
var _heard := Label.new()
var _live := Label.new()
var _poses := Label.new()
var _source := AgedValue.new()
var _icons := {}
# Control -> [name, what it does].
var _words := {}


func _init() -> void:
	hide()
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	var heading := HBoxContainer.new()
	heading.add_theme_constant_override("separation", 10)
	var title := Label.new()
	title.theme_type_variation = &"Heading"
	title.text = Labels.JOYPAD
	title.size_flags_horizontal = SIZE_EXPAND_FILL
	heading.add_child(button(Labels.CLOSE, Labels.CLOSE_TOOLTIP, hide))
	heading.add_child(title)
	column.add_child(heading)
	for label: Label in [_heard, _live, _poses]:
		label.theme_type_variation = &"Small"
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		column.add_child(label)
	var rows := VBoxContainer.new()
	rows.size_flags_horizontal = SIZE_EXPAND_FILL
	rows.add_theme_constant_override("separation", 10)
	rows.add_child(_note(Labels.JOYPAD_NOTE))
	rows.add_child(_note(Labels.JOYPAD_POSES_NOTE))
	for control: String in Controls.CONTROLS:
		rows.add_child(_row(control))
	rows.add_child(_note(Labels.JOYPAD_BODY_NOTE))
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.size_flags_vertical = SIZE_EXPAND_FILL
	scroll.add_child(rows)
	column.add_child(scroll)
	add_child(column)


## A button of this window that commands nothing. A click on it must not take the keyboard from STOP.
static func button(words: String, tooltip: String, pressed: Callable) -> Button:
	var made := Button.new()
	made.text = words
	made.tooltip_text = tooltip
	made.custom_minimum_size = BUTTON_SIZE
	made.focus_mode = FOCUS_NONE
	made.add_theme_font_size_override("font_size", BUTTON_FONT_SIZE)
	made.add_theme_color_override("font_color", Palette.BRIGHT)
	made.pressed.connect(pressed)
	return made


func _row(control: String) -> Control:
	var icon := JoypadIcon.new(control)
	_icons[control] = icon
	var name_label := Label.new()
	name_label.text = Labels.JOYPAD_CONTROLS[control][0]
	var words := _note(Labels.JOYPAD_CONTROLS[control][1])
	_words[control] = [name_label, words]
	var said := VBoxContainer.new()
	said.size_flags_horizontal = SIZE_EXPAND_FILL
	said.add_theme_constant_override("separation", 0)
	said.add_child(name_label)
	said.add_child(words)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	row.add_child(icon)
	row.add_child(said)
	return row


static func _note(words: String) -> Label:
	var label := Label.new()
	label.theme_type_variation = &"Small"
	label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	label.text = words
	return label


func toggle() -> void:
	visible = not visible


## The whole width of a narrow window, and beside the panels in a wide one.
func arrange(is_narrow: bool) -> void:
	size_flags_horizontal = SIZE_FILL if is_narrow else SIZE_SHRINK_BEGIN
	custom_minimum_size.x = 0.0 if is_narrow else WIDTH


func take_joypad(data: Dictionary, now_ms: int) -> void:
	_joypad.take_joypad(data, now_ms)
	# At once: a short press may be gone with the next message.
	_show_buttons(now_ms)


func take_status(data: Dictionary, now_ms: int) -> void:
	_joypad.take_status(data, now_ms)


func take_source(data: Dictionary, now_ms: int) -> void:
	_source.take(JsonValues.text(data, "text"), now_ms)


func refresh(now_ms: int) -> void:
	_say(_heard, Labels.JOYPAD_OF_ROBOT, _joypad.is_heard(now_ms), Labels.JOYPAD_HEARD)
	_say(_live, Labels.JOYPAD_BUTTONS, _joypad.is_live(now_ms), Labels.JOYPAD_LIVE)
	var source: Variant = _source.fresh(now_ms, RobotMotion.BRIDGE_LIMIT_MS)
	_say(_poses, Labels.JOYPAD_POSES, source == RobotMotion.FROM_THE_WALK, Labels.JOYPAD_SOURCES[RobotMotion.FROM_THE_WALK])
	if source != RobotMotion.FROM_THE_WALK and Labels.JOYPAD_SOURCES.has(source):
		_poses.text = Labels.JOYPAD_POSES % Labels.JOYPAD_SOURCES[source]
	_show_buttons(now_ms)


static func _say(label: Label, words: String, is_so: bool, when_so: String) -> void:
	label.text = words % (when_so if is_so else Labels.NO_DATA)
	label.add_theme_color_override("font_color", Palette.GOOD if is_so else Palette.WARNING)


func _show_buttons(now_ms: int) -> void:
	var values := _joypad.values(now_ms)
	for icon: JoypadIcon in _icons.values():
		icon.show_values(values)


## What the guide says, for a test.
func shown() -> Dictionary:
	var lit := []
	for icon: JoypadIcon in _icons.values():
		lit.append_array(icon.lit())
	return {"open": visible, "joypad": _heard.text, "buttons": _live.text, "poses": _poses.text, "lit": lit, "rows": _icons.keys()}

extends PanelContainer
## The joypad, what each control of it does, and what is pressed just now. It lies over the panels and
## below the strip of the commands, so that STOP stays in sight and in reach.
##
## What a control does stands beside the drawing where that is wide enough. Otherwise the drawing has
## numbers, and a list below it has the words under the same ones.

const AgedValue := preload("res://aged_value.gd")
const JoypadDrawing := preload("res://joypad_drawing.gd")
const JoypadIcon := preload("res://joypad_icon.gd")
const JoypadLayout := preload("res://joypad_layout.gd")
const JoypadState := preload("res://joypad_state.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const RobotMotion := preload("res://robot_motion.gd")

## In a wide window, which is never narrower than this.
const WIDTH := 1100.0
## For the number of a row: two digits.
const NUMBER_WIDTH := 20.0
## For a finger.
const BUTTON_SIZE := Vector2(44, 44)
const BUTTON_FONT_SIZE := 22

var _joypad := JoypadState.new()
var _heard := Label.new()
var _live := Label.new()
var _poses := Label.new()
var _source := AgedValue.new()
var _tilt := Label.new()
var _follows := AgedValue.new()
var _drawing := JoypadDrawing.new()
var _rows := VBoxContainer.new()
# Of the rows, by control.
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
	# Whether the lights below mean anything stays in sight however far one scrolls.
	var said := VBoxContainer.new()
	said.size_flags_horizontal = SIZE_EXPAND_FILL
	said.add_theme_constant_override("separation", 0)
	said.add_child(title)
	said.add_child(_live)
	heading.add_child(button(Labels.CLOSE, Labels.CLOSE_TOOLTIP, hide))
	heading.add_child(said)
	column.add_child(heading)
	var page := VBoxContainer.new()
	page.size_flags_horizontal = SIZE_EXPAND_FILL
	page.add_theme_constant_override("separation", 10)
	for label: Label in [_live, _heard, _tilt, _poses]:
		label.theme_type_variation = &"Small"
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	page.add_child(_heard)
	page.add_child(_tilt)
	page.add_child(_poses)
	page.add_child(_drawing)
	_rows.add_theme_constant_override("separation", 10)
	for control: String in JoypadLayout.in_order():
		_rows.add_child(_row(control))
	page.add_child(_rows)
	for words: String in [Labels.JOYPAD_NOTE, Labels.JOYPAD_POSES_NOTE, Labels.JOYPAD_BODY_NOTE]:
		page.add_child(_note(words))
	_drawing.arranged.connect(func(has_words: bool) -> void:
		_rows.visible = not has_words
		# On a phone the drawing comes first, and what holds for the words stays above them.
		page.move_child(_drawing, 3 if has_words else 0))
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.size_flags_vertical = SIZE_EXPAND_FILL
	scroll.add_child(page)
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
	var number := Label.new()
	number.theme_type_variation = &"Small"
	number.text = str(JoypadLayout.number(control))
	number.custom_minimum_size = Vector2(NUMBER_WIDTH, JoypadIcon.SIDE)
	number.size_flags_vertical = SIZE_SHRINK_BEGIN
	number.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	number.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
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
	row.add_child(number)
	row.add_child(icon)
	row.add_child(said)
	return row


static func _note(words: String) -> Label:
	var label := Label.new()
	label.theme_type_variation = &"Note"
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


func take_gait(data: Dictionary, now_ms: int) -> void:
	var follows: Variant = data.get("tilt_from_joypad")
	_follows.take(follows if typeof(follows) == TYPE_BOOL else null, now_ms)


func refresh(now_ms: int) -> void:
	_say(_heard, Labels.JOYPAD_OF_ROBOT, _joypad.is_heard(now_ms), Labels.JOYPAD_HEARD)
	_say(_live, Labels.JOYPAD_BUTTONS, _joypad.is_live(now_ms), Labels.JOYPAD_LIVE)
	var source: Variant = _source.fresh(now_ms, RobotMotion.BRIDGE_LIMIT_MS)
	_say(_poses, Labels.JOYPAD_POSES, source == RobotMotion.FROM_THE_WALK, Labels.JOYPAD_SOURCES[RobotMotion.FROM_THE_WALK])
	if source != RobotMotion.FROM_THE_WALK and Labels.JOYPAD_SOURCES.has(source):
		_poses.text = Labels.JOYPAD_POSES % Labels.JOYPAD_SOURCES[source]
	_say_tilt(now_ms)
	_show_buttons(now_ms)


func _say_tilt(now_ms: int) -> void:
	var values := _joypad.values(now_ms)
	var has_angles: bool = values.get("tilt_known", 0.0) > 0.0 and values.has_all(["tilt_roll", "tilt_pitch"])
	var angles := Labels.NO_DATA
	if has_angles:
		angles = Labels.JOYPAD_TILT_ANGLES % [rad_to_deg(values["tilt_roll"]), rad_to_deg(values["tilt_pitch"])]
	elif values.get("tilt_known") == 0.0:
		angles = Labels.JOYPAD_NO_SENSOR
	var followed: Variant = _is_tilt_followed(now_ms)
	var said := Labels.NO_DATA
	if followed != null:
		said = Labels.YES if followed else Labels.NO
	_tilt.text = Labels.JOYPAD_TILT % [angles, said]
	_tilt.add_theme_color_override("font_color", Palette.GOOD if has_angles and followed != null else Palette.WARNING)


## By the word of the robot; null while it does not say. The body of a walk that the robot does not follow
## moves nothing.
func _is_tilt_followed(now_ms: int) -> Variant:
	var follows: Variant = _follows.fresh(now_ms, JoypadState.LIMIT_MS)
	var source: Variant = _source.fresh(now_ms, RobotMotion.BRIDGE_LIMIT_MS)
	if follows == null or (follows and not Labels.JOYPAD_SOURCES.has(source)):
		return null
	return follows and source == RobotMotion.FROM_THE_WALK


static func _say(label: Label, words: String, is_so: bool, when_so: String) -> void:
	label.text = words % (when_so if is_so else Labels.NO_DATA)
	label.add_theme_color_override("font_color", Palette.GOOD if is_so else Palette.WARNING)


func _show_buttons(now_ms: int) -> void:
	var values := _joypad.values(now_ms)
	var is_followed: bool = _is_tilt_followed(now_ms) == true
	_drawing.show_values(values, is_followed)
	for icon: JoypadIcon in _icons.values():
		icon.show_values(values)
		icon.show_followed(is_followed)


## What the guide says, for a test.
func shown() -> Dictionary:
	return {
		"open": visible, "joypad": _heard.text, "buttons": _live.text, "tilt": _tilt.text, "poses": _poses.text,
		"lit": _drawing.lit(), "rows": _icons.keys(),
	}

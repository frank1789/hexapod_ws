extends PanelContainer
## The strip a person commands the robot from: one button that arms or stops, the walk, the speed
## of the servos.
##
## It never shows a wish as a fact. The gait, the numbers of the walk and whether the robot is armed
## are what the robot last said. A slider goes with the hand and sends while it is dragged; what it
## asks for stands apart, after an arrow, until the robot says the same. What became of a command is
## written beside them. It stands above the part of the window that
## scrolls, so that the button is always in sight.

signal asked(command: String, fields: Dictionary)

const AgedValue := preload("res://aged_value.gd")
const ArmOrStop := preload("res://arm_or_stop.gd")
const Chip := preload("res://chip.gd")
const GatewayLink := preload("res://gateway_link.gd")
const HoldButton := preload("res://hold_button.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const WalkRequests := preload("res://walk_requests.gd")
const WalkSlider := preload("res://walk_slider.gd")

const STOP := ArmOrStop.STOP
const ARM := ArmOrStop.ARM
const GAIT := "gait_settings"
const SERVO := "servo_speed"
## Of the whole window, whatever has the focus. No address holds a space.
const STOP_KEY := KEY_SPACE

# Holds the longer of its two words, so that it keeps its size whichever it says.
const BUTTON_SIZE := Vector2(170, 46)
const STATE_WIDTH := 132.0
# A slider with both fits a window 375 wide, which a small phone has.
const NUMBER_WIDTH := 52.0
# Of what was asked for, kept free also when it is empty.
const ASKED_WIDTH := 60.0
const RESET_HEIGHT := 44.0
const ANSWER_WIDTH := 260.0
const SPEED_STEP := 0.05
# Metres, of the length and of the height; both are shown in millimetres.
const STEP_BY := 0.005
const MILLIMETRES_PER_METRE := 1000.0
const SPEED := "speed"
const STEP_LENGTH := "step_length"
const STEP_HEIGHT := "step_height"
# The bridge says it ten times a second, so it is not shown from memory. At most SETTLED_MS of
# arm_or_stop.gd, which says why.
const ARMED_LIMIT_MS := 1000
## How long after the first word of the walk its defaults are due, which the robot repeats once a second.
const DEFAULTS_DUE_MS := 1500
## Milliseconds between two motor writes; 0 is the robot's own. From the factory the robot
## goes no faster than its own, so only slower ones are offered.
const SERVO_INTERVALS_MS: Array[int] = [0, 100, 200, 500]
const NOTHING_CHOSEN := -1
## How long a command may stay without a word, by the clock of this window: a little more than
## answer_timeout_ms of the gateway, and far less than it takes to notice a dead link.
const ANSWER_LIMIT_MS := 1500
## How much later than a stop a report of the robot must seem to be, to be one from after it. The
## clock of the gateway is known but for the time its fastest frame was on the way, which is
## taken to be less than this. The robot reports ten times a second, so waiting for a later
## report ends long before ANSWER_LIMIT_MS.
const REPORT_MARGIN_MS := 500

var _button := HoldButton.new()
var _armed_chip := Chip.new()
var _gait := OptionButton.new()
var _speed := WalkSlider.new(Labels.TIMES, SPEED_STEP)
var _step_length := WalkSlider.new(Labels.MILLIMETRES, STEP_BY, MILLIMETRES_PER_METRE)
var _step_height := WalkSlider.new(Labels.MILLIMETRES, STEP_BY, MILLIMETRES_PER_METRE)
var _reset := Button.new()
var _servo := OptionButton.new()
var _why_not := Label.new()
var _stop_said := Label.new()
var _arm_said := Label.new()
var _other_said := Label.new()
var _alarm := Label.new()

var _choice := ArmOrStop.new()
# The commands the gateway takes here, see GatewayFrame.commands_of().
var _types := {}
var _armed := AgedValue.new()
var _walk := AgedValue.new()
# What the robot began to walk with, see take_defaults().
var _defaults := AgedValue.new()
var _requests := WalkRequests.new()
# The numbers of the walk: {field of gait_settings: its slider}.
var _sliders := {}
# Whether the robot spoke of its walk since the connection was made.
var _has_walked := false
# When it began to, or began again after a silence.
var _walk_began_ms := 0
# The bounds the controls were last made for.
var _bounds := {}
# The newest command of each label: {label: {id, command, name, asked_ms}}. An older answer is not shown.
var _waiting := {}
# When the stops were asked for after which the robot has not said yet that it is stopped.
var _unconfirmed_stops: Array[int] = []
# What the bridge hands out to arm with, see take_ticket().
var _ticket := AgedValue.new()
var _ticket_life_ms := 0
# The one that was held when the robot was stopped or the link was lost. It is not taken again.
var _spent_ticket := ""
var _was_armed := false
# Of the last refresh, for the button.
var _now_ms := 0


func _init() -> void:
	_keep_stop_key_for_stop()
	var row := HFlowContainer.new()
	row.add_theme_constant_override("h_separation", 12)
	row.add_theme_constant_override("v_separation", 8)
	_button.custom_minimum_size = BUTTON_SIZE
	# Not as high as the row, which grows with what is said at its end.
	_button.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	_button.came_down.connect(_on_button_down)
	_button.lifted.connect(_on_button_lifted)
	_button.slid_off.connect(_choice.let_go)
	_button.broken_off.connect(_on_button_broken_off)
	_look_like(STOP)
	# As wide for either word, so that nothing beside it moves when the robot arms.
	_armed_chip.custom_minimum_size.x = STATE_WIDTH
	_armed_chip.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_gait.tooltip_text = Labels.GAIT_TOOLTIP
	_gait.item_selected.connect(func(index: int) -> void: _change_walk({"gait": _gait.get_item_text(index)}, true))
	_speed.tooltip_text = Labels.WALK_SPEED_TOOLTIP
	_sliders = {SPEED: _speed, STEP_LENGTH: _step_length, STEP_HEIGHT: _step_height}
	for field: String in _sliders:
		var slider: WalkSlider = _sliders[field]
		slider.said.custom_minimum_size.x = NUMBER_WIDTH
		slider.asked.custom_minimum_size.x = ASKED_WIDTH
		slider.chosen.connect(func(number: float) -> void: _change_walk({field: number}))
		slider.let_go.connect(_send_the_last.bind(field))
	_reset.text = Labels.RESET_WALK
	_reset.custom_minimum_size.y = RESET_HEIGHT
	_reset.pressed.connect(_ask_to_reset)
	_servo.tooltip_text = Labels.SERVO_SPEED_TOOLTIP
	for interval in SERVO_INTERVALS_MS:
		_servo.add_item(Labels.SERVO_SPEED_OWN if interval == 0 else Labels.SERVO_SPEED_STEP % interval)
	_servo.item_selected.connect(func(index: int) -> void: asked.emit(SERVO, {"interval_ms": SERVO_INTERVALS_MS[index]}))
	var said := VBoxContainer.new()
	said.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	said.alignment = BoxContainer.ALIGNMENT_CENTER
	said.add_theme_constant_override("separation", 0)
	said.custom_minimum_size.x = ANSWER_WIDTH
	for label: Label in [_why_not, _stop_said, _arm_said, _other_said]:
		label.theme_type_variation = &"Small"
		label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		label.hide()
		said.add_child(label)
	_why_not.add_theme_color_override("font_color", Palette.WARNING)
	for child: Control in [
		_button, _armed_chip, _named(Labels.GAIT, [_gait]), _named(Labels.WALK_SPEED, [_speed, _speed.said, _speed.asked]),
		_named(Labels.STEP_LENGTH, [_step_length, _step_length.said, _step_length.asked]),
		_named(Labels.STEP_HEIGHT, [_step_height, _step_height.said, _step_height.asked]),
		_reset,
		_named(Labels.SERVO_SPEED, [_servo]), said,
	]:
		row.add_child(child)
	_alarm.text = Labels.STOP_NOT_CONFIRMED
	_alarm.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_alarm.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_alarm.add_theme_color_override("font_color", Palette.BACKGROUND)
	var fill := StyleBoxFlat.new()
	fill.bg_color = Palette.ALARM
	fill.set_content_margin_all(8)
	_alarm.add_theme_stylebox_override("normal", fill)
	_alarm.hide()
	var page := VBoxContainer.new()
	page.add_child(row)
	# Below the button, so that it stays where the hand is when it appears.
	page.add_child(_alarm)
	add_child(page)
	refresh(0, false, {})


## An open list or menu is a window inside this one. While it has the focus the engine hands it the
## keys and the touches, those beside it too, and nobody else hears of them. The window itself hears
## of everything, and first.
func _enter_tree() -> void:
	get_window().window_input.connect(_on_window_input)


func _exit_tree() -> void:
	get_window().window_input.disconnect(_on_window_input)


func _input(event: InputEvent) -> void:
	if _is_stop_key(event):
		get_viewport().set_input_as_handled()


## Always asks, whatever the robot is said to be doing.
func stop() -> void:
	_drop_ticket()
	_show_button()
	# So that Enter, pressed next, stops too and changes nothing. See _look_like() for later.
	if _button.is_inside_tree():
		_button.grab_focus()
	asked.emit(STOP, {})


## `age_ms` is how long ago the gateway sent it.
func take_motion(data: Dictionary, now_ms: int, age_ms: float) -> void:
	_now_ms = now_ms
	var is_armed: Variant = data.get("enabled")
	# One that waited on the way is as old as it is, and one of an unknown age says nothing.
	var is_known := typeof(is_armed) == TYPE_BOOL and is_finite(age_ms)
	_armed.take(is_armed if is_known else null, now_ms - maxi(0, int(age_ms)) if is_known else now_ms)
	if typeof(is_armed) == TYPE_BOOL:
		if is_armed:
			_choice.overtake()
		elif _was_armed:
			# Somebody else stopped it, with the joypad for one.
			_drop_ticket()
		_was_armed = is_armed
		if not is_armed:
			_confirm_stops(now_ms - age_ms)
	# At once, and not with the next refresh: a finger may be on its way.
	_show_button()


## An arm has to carry a ticket of the bridge, which ends every one it handed out at each stop:
## an arm that is held up on the way is refused after a stop. That holds only if the ticket is the
## one from the moment of the press, so none is made up, or kept beyond a stop or a connection.
func take_ticket(data: Dictionary, now_ms: int) -> void:
	var ticket := JsonValues.text(data, "ticket")
	var life_ms := JsonValues.number(data, "valid_ms")
	if ticket.is_empty() or ticket == _spent_ticket or not is_finite(life_ms):
		return
	_ticket.take(ticket, now_ms)
	_ticket_life_ms = int(life_ms)


func take_gait(data: Dictionary, now_ms: int) -> void:
	if not _has_walked or _walk.fresh(now_ms) == null:
		_walk_began_ms = now_ms
	_walk.take(data, now_ms)
	_has_walked = true
	# At once, and not with the next refresh: somebody may be looking what the slider does.
	_show_numbers(now_ms)


## What the walk began with, by its configuration. The robot repeats it, whatever was changed since.
func take_defaults(data: Dictionary, now_ms: int) -> void:
	var defaults := {}
	for field: String in _sliders:
		var number := JsonValues.number(data, field)
		if not is_finite(number) or number <= 0.0:
			return
		defaults[field] = number
	_defaults.take(defaults, now_ms)


## Send the change of the walk that waits, if it is time. Call once per rendered frame.
func send_due(now_ms: int, is_last := false) -> void:
	_now_ms = now_ms
	if _requests.drop_late(now_ms):
		_forget_wishes()
		_await_no_more(GAIT)
		_say(_label_of(GAIT), Labels.NOT_SENT % Labels.COMMAND_NAMES[GAIT], Palette.ALARM)
	if _requests.is_due(now_ms, is_last):
		asked.emit(GAIT, _requests.take(now_ms))


## A command was handed to the link, which gave it this id, or could not send it.
func note_asked(command: String, id: int, now_ms: int, fields := {}) -> void:
	if command == STOP:
		_unconfirmed_stops.append(now_ms)
		# What was said of an arm before it is over.
		if not _waiting.has(_arm_said):
			_arm_said.text = ""
			_arm_said.hide()
	var label := _label_of(command)
	var name: String = Labels.COMMAND_NAMES[command]
	if id == GatewayLink.NOT_SENT:
		_await_no_more(command)
		_say(label, Labels.NOT_SENT % name, Palette.ALARM)
		if command == GAIT:
			_forget_wishes()
		if command == STOP:
			_alarm.show()
	else:
		_waiting[label] = {"id": id, "command": command, "name": name, "asked_ms": now_ms}
		# Not eight times a second while a slider is dragged: what was said of the last one stays.
		if not (command == GAIT and _is_dragged() and label.text == Labels.ACCEPTED % name):
			_say(label, Labels.ASKED % name, Palette.MUTED)
		if command == GAIT:
			_requests.note_sent(fields, id, now_ms)


func take_answer(answer: Dictionary) -> void:
	if _requests.take_answer(answer):
		return
	for label: Label in _waiting:
		var waiting: Dictionary = _waiting[label]
		if waiting["id"] == answer["id"]:
			if answer["is_accepted"]:
				_say(label, Labels.ACCEPTED % waiting["name"], Palette.GOOD)
			else:
				_say(label, Labels.REFUSED % [waiting["name"], refusal_text(answer)], Palette.ALARM)
				if waiting["command"] == GAIT:
					_forget_wishes()
			_waiting.erase(label)
			return


## What the gateway takes. Call once per rendered frame, so that STOP works as soon as there is a hello.
func take_commands(commands: Dictionary) -> void:
	var types: Dictionary = commands.get("types", {})
	if types != _types:
		_types = types
		_show_button()


## `commands` as GatewayFrame.commands_of() has them.
func refresh(now_ms: int, is_connected: bool, commands: Dictionary) -> void:
	_now_ms = now_ms
	if not is_connected:
		forget()
	var types: Dictionary = commands.get("types", {})
	_types = types
	var problem := why_not(is_connected, commands)
	if problem.is_empty() and types.has(ARM):
		problem = _why_no_arm()
	var step_problem := _offer_steps(now_ms, types.get(GAIT, {}))
	# Before the robot spoke, and while it is silent, the number beside each slider says so.
	if problem.is_empty() and types.has(GAIT) and _walk.fresh(now_ms) != null and not step_problem.is_empty():
		problem = Labels.CANNOT_STEP % step_problem
	var reset_problem := _offer_reset(now_ms, types.get(GAIT, {}))
	if problem.is_empty() and types.has(GAIT) and _walk.fresh(now_ms) != null and not reset_problem.is_empty():
		problem = Labels.CANNOT_RESET % reset_problem
	_why_not.text = problem
	_why_not.visible = not problem.is_empty()
	_show_button()
	_servo.disabled = not types.has(SERVO)
	_watch_the_clock(now_ms)
	_take_bounds(types.get(GAIT, {}))
	_show_robot(now_ms, types.has(GAIT))


## Why nothing can be commanded; empty when something can.
static func why_not(is_connected: bool, commands: Dictionary) -> String:
	if not is_connected:
		return Labels.COMMANDS_NEED_A_CONNECTION
	if not commands["types"].is_empty():
		return ""
	var reason: String = commands["reason"]
	if reason.is_empty():
		return Labels.COMMANDS_UNKNOWN_TO_GATEWAY
	return Labels.COMMANDS_REFUSED % Labels.REFUSALS.get(reason, reason)


## Why a command was refused, with the words of the robot when there are any.
static func refusal_text(answer: Dictionary) -> String:
	var reason: String = Labels.REFUSALS.get(answer["reason"], answer["reason"])
	var detail: String = answer["detail"]
	return reason if detail.is_empty() else Labels.REFUSAL_WITH_DETAIL % [reason, detail]


func _named(caption: String, controls: Array) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	var name_label := Label.new()
	name_label.theme_type_variation = &"Small"
	name_label.text = caption
	row.add_child(name_label)
	for control: Control in controls:
		control.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(control)
	return row


## The engine lets the space bar press whatever has the focus, and pick the entry of an open
## list before this strip hears of it. Here it stops the robot and does nothing else; Enter
## still presses and picks.
static func _keep_stop_key_for_stop() -> void:
	for action in [&"ui_accept", &"ui_select"]:
		for event in InputMap.action_get_events(action):
			var key := event as InputEventKey
			if key != null and STOP_KEY in [key.keycode, key.physical_keycode]:
				InputMap.action_erase_event(action, event)


func _is_stop_key(event: InputEvent) -> bool:
	var key := event as InputEventKey
	return key != null and key.keycode == STOP_KEY and _types.has(STOP)


func _on_window_input(event: InputEvent) -> void:
	if _is_stop_key(event):
		if event.is_pressed() and not event.is_echo():
			stop()
		return
	var touch := event as InputEventScreenTouch
	var click := event as InputEventMouseButton
	if touch != null and touch.pressed:
		_clear_the_way_to_stop(touch.position)
	elif click != null and click.pressed and click.button_index == MOUSE_BUTTON_LEFT:
		_clear_the_way_to_stop(click.position)


## Close what is open before the engine hands out this press, so that the button gets it. Else a list
## keeps the touch of a second finger, and the click of a mouse while a finger holds the list. Only for
## STOP: an arm that a list swallows is no loss.
func _clear_the_way_to_stop(at: Vector2) -> void:
	if _button.disabled or _choice.shown != STOP or not _button.is_visible_in_tree():
		return
	var window := get_window()
	at = window.get_final_transform().affine_inverse() * at
	if not _button.get_global_rect().has_point(at):
		return
	# A tooltip takes nothing away.
	var open := window.get_embedded_subwindows().filter(func(inner: Window) -> bool: return not inner.mouse_passthrough)
	# The entry of a list that covers the button is what was meant.
	if open.any(func(inner: Window) -> bool: return Rect2(inner.position, inner.size).has_point(at)):
		return
	for inner: Window in open:
		inner.hide()


## A stop goes out here: it is the one that is in a hurry.
func _on_button_down() -> void:
	if _choice.press(_held_ticket()) == STOP:
		stop()


func _on_button_lifted() -> void:
	var outcome := _choice.let_go()
	if outcome == ArmOrStop.Outcome.NOTHING:
		return
	if outcome == ArmOrStop.Outcome.ARM and not _choice.ticket.is_empty():
		_choice.restart()
		asked.emit(ARM, {"ticket": _choice.ticket})
		_show_button()
		return
	_say_arm_not_sent(Labels.OVERTAKEN if outcome == ArmOrStop.Outcome.OVERTAKEN else Labels.NO_TICKET)


func _on_button_broken_off() -> void:
	if _choice.break_off():
		_say_arm_not_sent(Labels.BROKEN_OFF)


func _say_arm_not_sent(why: String) -> void:
	_await_no_more(ARM)
	_say(_arm_said, Labels.NOT_SENT_BECAUSE % [Labels.COMMAND_NAMES[ARM], why], Palette.ALARM)


## Whether an arm went out and its answer may still come. Not for ever: an entry that waits stays.
func _is_arm_pending() -> bool:
	return _waiting.has(_arm_said) and _now_ms - _waiting[_arm_said]["asked_ms"] < ANSWER_LIMIT_MS


## Let the button say what the robot is known to be. A stop the robot has not confirmed is no
## time to offer an arm, whatever a report from before it says, and neither is an arm on its way.
func _show_button() -> void:
	_choice.see(_types.has(ARM) and _is_stopped() and not _held_ticket().is_empty()
			and _unconfirmed_stops.is_empty() and not _is_arm_pending(), _now_ms)
	_button.disabled = _choice.shown == STOP and not _types.has(STOP)
	if _button.theme_type_variation != _look_of(_choice.shown):
		_look_like(_choice.shown)


static func _look_of(command: String) -> StringName:
	return &"Arm" if command == ARM else &"Stop"


func _look_like(command: String) -> void:
	_button.theme_type_variation = _look_of(command)
	_button.text = Labels.ARM if command == ARM else "%s · %s" % [Labels.STOP, Labels.STOP_KEY]
	_button.tooltip_text = Labels.ARM_TOOLTIP if command == ARM else Labels.STOP_TOOLTIP
	# Enter was about to stop. To arm with it, somebody has to come back to the button.
	if command == ARM and _button.is_inside_tree() and _button.has_focus():
		_button.release_focus()


## Only when the robot says so now.
func _is_stopped() -> bool:
	var armed: Variant = _armed.fresh(_now_ms, ARMED_LIMIT_MS)
	return typeof(armed) == TYPE_BOOL and not armed


## Why the button does not offer an arm, when that is not because the robot is armed.
func _why_no_arm() -> String:
	if _armed.fresh(_now_ms, ARMED_LIMIT_MS) == null:
		return Labels.CANNOT_ARM % Labels.STATE_UNKNOWN
	# Just after a stop the next ticket is on its way.
	if _is_stopped() and _held_ticket().is_empty() and _unconfirmed_stops.is_empty():
		return Labels.CANNOT_ARM % Labels.NO_TICKET
	return ""


## Empty when the bridge gave none, or not lately.
func _held_ticket() -> String:
	var ticket: Variant = _ticket.fresh(_now_ms, _ticket_life_ms)
	return "" if ticket == null else ticket


## An arm under a finger goes with it.
func _drop_ticket() -> void:
	_choice.overtake()
	var ticket := _held_ticket()
	if not ticket.is_empty():
		_spent_ticket = ticket
	_ticket = AgedValue.new()


## The robot said at `said_at_ms` that it is stopped. That ends the alarm about the stops before
## it, and nothing else does, not even an answer: only the robot knows.
func _confirm_stops(said_at_ms: float) -> void:
	# NAN confirms nothing.
	_unconfirmed_stops.assign(_unconfirmed_stops.filter(
			func(asked_ms: int) -> bool: return not said_at_ms - asked_ms >= REPORT_MARGIN_MS))
	if _unconfirmed_stops.is_empty():
		_alarm.hide()


## Independent of the link, which takes much longer to say that it is dead.
func _watch_the_clock(now_ms: int) -> void:
	if not _unconfirmed_stops.is_empty() and now_ms - _unconfirmed_stops[0] >= ANSWER_LIMIT_MS:
		_alarm.show()
	for label: Label in _waiting:
		if now_ms - _waiting[label]["asked_ms"] >= ANSWER_LIMIT_MS:
			_say(label, Labels.STILL_NO_ANSWER % _waiting[label]["name"], Palette.ALARM)


## The gaits and the bounds of the speed are those of the robot, not of this file.
func _take_bounds(bounds: Dictionary) -> void:
	if bounds == _bounds:
		return
	_bounds = bounds
	_gait.clear()
	for gait in JsonValues.texts(bounds, "gaits"):
		_gait.add_item(gait)
	_speed.take_range(JsonValues.number(bounds, "speed_min"), JsonValues.number(bounds, "speed_max"))


## Which steps may be chosen is what the robot says beside the one it takes, never this file.
## Returns why one of them cannot be, for a person; empty when both can. `offer` is what the
## gateway takes for the walk: one from before the step names no fields, and would refuse it.
func _offer_steps(now_ms: int, offer: Dictionary) -> String:
	var problem := ""
	var data := _walk_data(now_ms)
	var fields := JsonValues.texts(offer, "fields")
	for step: Array in [[_step_length, STEP_LENGTH, Labels.STEP_LENGTH_TOOLTIP],
			[_step_height, STEP_HEIGHT, Labels.STEP_HEIGHT_TOOLTIP]]:
		var slider: WalkSlider = step[0]
		var field: String = step[1]
		if fields.has(field):
			slider.take_range(JsonValues.number(data, field + "_min"), JsonValues.number(data, field + "_max"))
		else:
			slider.take_range(NAN, NAN)
		var why := ""
		if not slider.editable:
			why = Labels.STEP_RANGE_UNKNOWN if fields.has(field) else Labels.STEP_NOT_OFFERED
			problem = why
		slider.tooltip_text = step[2] if why.is_empty() else why
	return problem


## Off without the numbers of the robot, and when one of the sliders is: it is a change like theirs.
## Returns why, for a person; empty when it can be pressed, and while the numbers are not yet due.
func _offer_reset(now_ms: int, offer: Dictionary) -> String:
	var fields := JsonValues.texts(offer, "fields")
	var problem := ""
	if not _sliders.keys().all(func(field: String) -> bool: return fields.has(field)):
		problem = Labels.STEP_NOT_OFFERED
	elif not (_step_length.editable and _step_height.editable):
		problem = Labels.STEP_RANGE_UNKNOWN
	elif _defaults.fresh(now_ms) == null:
		problem = Labels.DEFAULTS_UNKNOWN
	_reset.disabled = not problem.is_empty()
	_reset.tooltip_text = Labels.RESET_WALK_TOOLTIP if problem.is_empty() else problem
	if problem == Labels.DEFAULTS_UNKNOWN and now_ms - _walk_began_ms < DEFAULTS_DUE_MS:
		return ""
	return problem


func _ask_to_reset() -> void:
	var defaults: Variant = _defaults.fresh(_now_ms)
	if defaults != null:
		_change_walk(defaults, true)


## `is_last`: nothing newer is about to follow.
func _change_walk(fields: Dictionary, is_last := false) -> void:
	for field: String in fields:
		if _sliders.has(field):
			_sliders[field].wish(fields[field], _now_ms)
	_requests.wish(fields, _now_ms)
	send_due(_now_ms, is_last)


## The slider stays where the hand left it, for as long as the robot may take from now on.
func _send_the_last(field: String) -> void:
	_sliders[field].keep_wish(_now_ms)
	send_due(_now_ms, true)


func _is_dragged() -> bool:
	return _sliders.values().any(func(slider: WalkSlider) -> bool: return slider.is_dragged())


func _forget_wishes() -> void:
	for slider: WalkSlider in _sliders.values():
		slider.forget_wish()


## What the robot last said of its walk; empty when that is too long ago.
func _walk_data(now_ms: int) -> Dictionary:
	var walk: Variant = _walk.fresh(now_ms)
	return {} if walk == null else walk


## What the robot says of itself, and no choice where it says nothing.
func _show_robot(now_ms: int, can_walk: bool) -> void:
	var armed: Variant = _armed.fresh(now_ms, ARMED_LIMIT_MS)
	if typeof(armed) == TYPE_BOOL:
		_armed_chip.say(Labels.ROBOT_IS % (Labels.ARMED if armed else Labels.STOPPED),
				Palette.WARNING if armed else Palette.GOOD, armed)
	else:
		_armed_chip.say(Labels.ROBOT_IS % Labels.NOT_AVAILABLE, Palette.MUTED)
	var data := _walk_data(now_ms)
	_gait.disabled = not can_walk or _gait.item_count == 0
	if not _gait.get_popup().visible:
		_gait.select(_index_of(JsonValues.text(data, "selected")))
		if _gait.selected == NOTHING_CHOSEN:
			_gait.text = Labels.NOT_AVAILABLE
	if not _servo.get_popup().visible:
		_servo.select(NOTHING_CHOSEN)
		_servo.text = Labels.SERVO_SPEED_CHOOSE
	_show_numbers(now_ms)


func _show_numbers(now_ms: int) -> void:
	var data := _walk_data(now_ms)
	var without := Labels.NO_DATA if _has_walked and data.is_empty() else Labels.NOT_AVAILABLE
	for field: String in _sliders:
		_sliders[field].show_robot(JsonValues.number(data, field), now_ms, _requests.is_settled(), without)


func _index_of(gait: String) -> int:
	for index in _gait.item_count:
		if _gait.get_item_text(index) == gait:
			return index
	return NOTHING_CHOSEN


## Another gateway may be the next one, with another robot behind it. Call it before going there: that
## one can be connected before a refresh sees that the last one is gone.
func forget() -> void:
	_types = {}
	_armed = AgedValue.new()
	_walk = AgedValue.new()
	_defaults = AgedValue.new()
	_requests.forget()
	_forget_wishes()
	_has_walked = false
	_was_armed = false
	_drop_ticket()
	# It stays after the next connection is there, until that robot says that it is stopped.
	if not _unconfirmed_stops.is_empty():
		_alarm.show()
	for label: Label in _waiting:
		_say(label, Labels.NEVER_ANSWERED % _waiting[label]["name"], Palette.ALARM)
	_waiting.clear()
	_show_button()


# A stop has a line of its own, and an arm: what became of them must not be pushed away by the
# changes of the walk, which a drag sends eight times a second.
func _label_of(command: String) -> Label:
	match command:
		STOP:
			return _stop_said
		ARM:
			return _arm_said
	return _other_said


## Another command of the same line keeps its place.
func _await_no_more(command: String) -> void:
	var label := _label_of(command)
	if _waiting.has(label) and _waiting[label]["command"] == command:
		_waiting.erase(label)


func _say(label: Label, text: String, colour: Color) -> void:
	label.text = text
	label.show()
	label.add_theme_color_override("font_color", colour)


## What the strip says, for a test.
func shown() -> Dictionary:
	return {
		"why_not": _why_not.text, "stop": _stop_said.text, "arm": _arm_said.text, "other": _other_said.text,
		"alarm": _alarm.text if _alarm.visible else "", "robot": _armed_chip.text(),
		"gait": _gait.text, "speed": _speed.said.text, "button": _button.text,
		"can_stop": _types.has(STOP), "can_arm": _choice.shown == ARM,
		"can_walk": not _gait.disabled and _speed.editable,
		"step_length": _step_length.said.text, "step_height": _step_height.said.text,
		"can_step": _step_length.editable and _step_height.editable,
		"speed_asked": _speed.asked.text, "step_length_asked": _step_length.asked.text,
		"step_height_asked": _step_height.asked.text, "can_reset": not _reset.disabled,
	}

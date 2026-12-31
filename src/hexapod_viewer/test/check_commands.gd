extends SceneTree
## Presses the buttons of the real window, without a display, against the real gateway, bridge
## and gait node, and quits with 0 once every command had its answer and the robot said what
## it does now. No pose is sent, so the bridge must refuse to arm. Started by check.sh.
##
##   godot --headless --path <project> --script res://test/check_commands.gd -- --server=127.0.0.1:8090
##
## With --stranger=yes the address may not command, and everything has to be refused.

const GatewayLink := preload("res://gateway_link.gd")
const Labels := preload("res://labels.gd")

const LIMIT_MS := 30000
const WAVE := 2
const SPEED := 0.5
const STEP_LENGTH := 0.06
const STEP_HEIGHT := 0.04

var _main: Node
var _is_stranger := OS.get_cmdline_user_args().has("--stranger=yes")
var _answers := []
var _asked := []
var _step := 0
var _deadline_ms := 0
var _is_dragging := false
# Where the button was when it said ARM.
var _button_at := Rect2()

# Each is what to do, and what must be shown or answered after it.
var _steps := []


func _initialize() -> void:
	_main = load("res://main.tscn").instantiate()
	root.add_child(_main)
	_main._link.answer_arrived.connect(func(answer: Dictionary) -> void: _answers.append(answer))
	_deadline_ms = Time.get_ticks_msec() + LIMIT_MS
	_steps = _steps_of_a_stranger() if _is_stranger else _steps_of_a_friend()


func _steps_of_a_friend() -> Array:
	return [
		[func() -> void: pass, func(said: Dictionary) -> bool:
			return said["can_stop"] and said["can_arm"] and said["can_reset"] and said["robot"] == "robot stopped" and said["gait"] == "ripple"],
		[func() -> void:
			_button_at = _main._commands._button.get_global_rect()
			_press_space(), func(said: Dictionary) -> bool:
			return said["stop"] == "stop: accepted" and said["button"] == "STOP · space bar"],
		# Twice in a hurry, on a robot that says by then that it is stopped.
		[func() -> void:
			_click()
			_click(), func(said: Dictionary) -> bool:
			return _asked == ["stop", "stop"] and said["stop"] == "stop: accepted" and _main._commands._button.get_global_rect() == _button_at],
		# With the ticket that comes after the stop. Enter must not press what was STOP a moment ago.
		[func() -> void: pass, func(said: Dictionary) -> bool:
			return said["can_arm"] and said["button"] == "START" and root.gui_get_focus_owner() == null \
					and _main._commands._button.get_global_rect() == _button_at],
		# A finger that slides off changes its mind; a window that loses the keyboard under it is no lift.
		[func() -> void:
			_point(true)
			_point(false, Vector2(0, 300)), func(said: Dictionary) -> bool: return _asked.is_empty() and said["arm"].is_empty()],
		[func() -> void:
			_point(true)
			root.propagate_notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
			_point(false), func(said: Dictionary) -> bool:
			return _asked.is_empty() and said["arm"] == "arm: NOT SENT, " + Labels.BROKEN_OFF],
		# The second tap comes before any answer to the arm.
		[func() -> void:
			_click()
			_click(), func(said: Dictionary) -> bool:
			return _asked == ["arm", "stop"] and said["stop"] == "stop: accepted" and said["arm"].contains("REFUSED")],
		# One thumb rests on the page and the other stops.
		[func() -> void:
			_finger(0, _main.size / 2, true)
			_finger(1, _middle(), true), func(said: Dictionary) -> bool:
			return _asked == ["stop"] and said["stop"] == "stop: accepted"],
		[func() -> void:
			_finger(1, _middle(), false)
			_finger(0, _main.size / 2, false), func(said: Dictionary) -> bool: return _asked.is_empty() and said["can_arm"]],
		[func() -> void:
			_finger(0, _middle(), true)
			_finger(0, _middle(), false), func(said: Dictionary) -> bool:
			return _asked == ["arm"] and said["arm"].contains("no valid pose is arriving")],
		# An Enter whose release went to another window keeps no stop back.
		[func() -> void:
			_main._commands._button.grab_focus()
			_press_enter()
			root.propagate_notification(Node.NOTIFICATION_WM_WINDOW_FOCUS_OUT)
			_click()
			_press_enter()
			_click(), func(_said: Dictionary) -> bool: return _asked == ["stop", "stop", "stop", "stop"]],
		[func() -> void: pass, func(said: Dictionary) -> bool: return said["can_arm"]],
		[func() -> void: _click(), func(said: Dictionary) -> bool:
			return _asked == ["arm"] and said["arm"].contains("no valid pose is arriving") and said["robot"] == "robot stopped"],
		[func() -> void: _main._commands._gait.item_selected.emit(WAVE), func(said: Dictionary) -> bool:
			return said["other"] == "walk: accepted" and said["gait"] == "wave"],
		[func() -> void: _main._commands._speed.value = SPEED, func(said: Dictionary) -> bool:
			return said["other"] == "walk: accepted" and said["speed"] == Labels.TIMES % SPEED],
		# The real walk at rest takes both at once, and says so.
		[func() -> void: _main._commands._step_length.value = STEP_LENGTH, func(said: Dictionary) -> bool:
			return said["other"] == "walk: accepted" and said["step_length"] == "60 mm" and said["step_height"] == "30 mm"],
		[func() -> void: _main._commands._step_height.value = STEP_HEIGHT, func(said: Dictionary) -> bool:
			return said["other"] == "walk: accepted" and said["step_length"] == "60 mm" and said["step_height"] == "40 mm"],
		[func() -> void: _send('{"type":"gait_settings","id":98,"step_length":0.15}'), func(said: Dictionary) -> bool:
			return _was_refused("out_of_range") and _answers.back()["detail"].contains("from 0.02 to 0.1 m") \
					and said["step_length"] == "60 mm"],
		[func() -> void: _press_space_on(_main._commands._step_length), func(said: Dictionary) -> bool:
			return _asked == ["stop"] and said["stop"] == "stop: accepted" and said["step_length"] == "60 mm"],
		# A finger that goes over the whole range: nothing refused on the way, and the last one counts.
		[func() -> void: _drag(_main._commands._step_length), func(said: Dictionary) -> bool:
			return not _is_dragging and _asked.size() > 2 \
					and _answers.all(func(answer: Dictionary) -> bool: return answer["is_accepted"]) \
					and said["other"] == "walk: accepted" and said["step_length"] == "20 mm" and said["step_length_asked"].is_empty()],
		# The robot itself says what it began with, and the gait stays.
		[func() -> void: _main._commands._reset.pressed.emit(), func(said: Dictionary) -> bool:
			return said["other"] == "walk: accepted" and said["step_length"] == "100 mm" and said["step_height"] == "30 mm" \
					and said["speed"] == Labels.TIMES % 1.0 and said["gait"] == "wave"],
		# Another address, whose gateway answers before a refresh sees that the last one is gone.
		[func() -> void: _go_there_again(), func(said: Dictionary) -> bool:
			return said["can_stop"] and said["can_reset"] and said["gait"] == "wave"],
		[func() -> void: _main._commands._servo.item_selected.emit(1), func(said: Dictionary) -> bool:
			return said["other"].contains("no hexapod_servomotor")],
		[func() -> void: _open(_main._commands._gait), func(_said: Dictionary) -> bool:
			return _main._commands._gait.get_popup().visible],
		[func() -> void: _press_space(), func(said: Dictionary) -> bool:
			_main._commands._gait.get_popup().hide()
			return _asked == ["stop"] and said["stop"] == "stop: accepted" and said["alarm"].is_empty()],
		[func() -> void: _open(_main._top_bar.layouts()), func(_said: Dictionary) -> bool:
			return _main._top_bar.layouts().get_popup().visible],
		[func() -> void: _press_space(), func(said: Dictionary) -> bool:
			return _asked == ["stop"] and said["stop"] == "stop: accepted" and said["alarm"].is_empty()],
		[func() -> void: _main._top_bar.layouts().get_popup().hide(), func(_said: Dictionary) -> bool:
			return _open_windows().is_empty()],
	] + _steps_with_a_window_open() + [
		[func() -> void: _send("garbage"), func(_said: Dictionary) -> bool: return _was_refused("malformed")],
		[func() -> void: _send('{"type":"joint_command","id":99}'), func(_said: Dictionary) -> bool:
			return _was_refused("unknown_command")],
		[func() -> void: _send('{"type":"goal","id":100}'), func(_said: Dictionary) -> bool:
			return _was_refused("not_implemented")],
	]


## Whatever window of the viewer is open and has the focus, a second finger on STOP stops, and so do the
## mouse and the space bar. The robot is not armed here, so each step ends before the button says ARM.
func _steps_with_a_window_open() -> Array:
	# The panels are there only once the window is ready, and this runs before.
	var show_log := func() -> void:
		if not _main._log.visible:
			_main._top_bar.log_asked.emit()
	var ways := {
		"gait": func() -> void: _main._commands._gait.show_popup(),
		"servos": func() -> void: _main._commands._servo.show_popup(),
		"layouts": func() -> void: _main._top_bar.layouts().show_popup(),
		"log level": func() -> void:
			show_log.call()
			_main._log._level.show_popup(),
		"log source": func() -> void:
			show_log.call()
			_main._log._source.show_popup(),
		"menu of the address": func() -> void: _main._top_bar._address.get_menu().popup(Rect2i(500, 300, 10, 10)),
	}
	var steps := []
	for way: String in ways:
		for by: String in ["finger", "mouse", "space"]:
			steps.append([func() -> void:
				_listen()
				_press_space()
				_asked.clear()
				_finger(0, _main.size * 0.9, true)
				ways[way].call()
				var had_focus := not _open_windows().is_empty()
				match by:
					"finger":
						_finger(1, _middle(), true)
						_finger(1, _middle(), false)
					"mouse":
						_click()
					"space":
						_press_space()
				_finger(0, _main.size * 0.9, false)
				print("check_commands: %s, %s: %s" % [way, by, _asked])
				if not had_focus or _asked != ["stop"]:
					_finish("%s open: %s, %s sent %s" % [way, had_focus, by, _asked])
				for window: Window in _open_windows():
					window.hide(), func(said: Dictionary) -> bool:
				return _asked == ["stop"] and said["stop"] == "stop: accepted" and _open_windows().is_empty()])
	# These two are no windows, and a tooltip takes nothing away. They stand here so that it stays so.
	steps.append([func() -> void:
		_main._log.hide()
		_main._top_bar.help_asked.emit()
		_press_space()
		_asked.clear()
		_finger(0, _main._guide.get_global_rect().get_center(), true)
		_finger(1, _middle(), true)
		_finger(1, _middle(), false)
		_finger(0, _main._guide.get_global_rect().get_center(), false), func(said: Dictionary) -> bool:
		return _main._guide.visible and _asked == ["stop"] and said["stop"] == "stop: accepted"])
	steps.append([func() -> void:
		_main._guide.hide()
		_press_space()
		_asked.clear()
		_move_to(_middle() + Vector2(3, 3)), func(_said: Dictionary) -> bool:
		return root.get_embedded_subwindows().any(func(window: Window) -> bool: return window.visible and window.mouse_passthrough)])
	steps.append([func() -> void:
		_press_space()
		_asked.clear()
		_finger(1, _middle(), true)
		_finger(1, _middle(), false), func(said: Dictionary) -> bool:
		return _asked == ["stop"] and said["stop"] == "stop: accepted"])
	return steps


func _open_windows() -> Array:
	return root.get_embedded_subwindows().filter(func(window: Window) -> bool: return window.visible and window.has_focus())


func _steps_of_a_stranger() -> Array:
	return [
		[func() -> void: pass, func(said: Dictionary) -> bool:
			return not said["can_stop"] and not said["can_arm"] and said["why_not"].contains("Tailscale")],
		[func() -> void: _send('{"type":"arm","id":1,"ticket":"7"}'), func(_said: Dictionary) -> bool:
			return _was_refused("address_not_allowed")],
	]


func _process(_delta: float) -> bool:
	if _main == null or _main._link.state != GatewayLink.State.CONNECTED and Time.get_ticks_msec() < _deadline_ms:
		return false
	var said: Dictionary = _main.shown()["commands"]
	if _steps[_step][1].call(said):
		print("check_commands: step %d: %s" % [_step, said if _answers.is_empty() else _answers.back()])
		_step += 1
		if _step == _steps.size():
			_finish("")
			return false
		_deadline_ms = Time.get_ticks_msec() + LIMIT_MS
		_asked.clear()
		_steps[_step][0].call()
	elif Time.get_ticks_msec() > _deadline_ms:
		_finish("step %d: the strip says %s, the answers were %s" % [_step, said, _answers])
	return false


## Not from _initialize(): the window has no strip before it is ready.
func _listen() -> void:
	if not _main._commands.asked.is_connected(_note_asked):
		_main._commands.asked.connect(_note_asked)


## From one end to the other in a second and a half, as a hand does it.
func _drag(slider: Slider) -> void:
	_listen()
	_answers.clear()
	_is_dragging = true
	slider.drag_started.emit()
	var places := int((slider.max_value - slider.min_value) / slider.step)
	for place in range(places, -1, -1):
		slider.value = slider.min_value + place * slider.step
		await create_timer(1.5 / places).timeout
	slider.drag_ended.emit(true)
	_is_dragging = false


func _press_space_on(control: Control) -> void:
	_listen()
	control.grab_focus()
	_press_space()


## With an entry marked, so that a key which picks would pick it.
func _open(list: OptionButton) -> void:
	_listen()
	list.show_popup()
	list.get_popup().set_focused_item(0)


func _note_asked(command: String, _fields: Dictionary) -> void:
	_asked.append(command)


func _go_there_again() -> void:
	_main._on_address_typed(_main._top_bar.address())
	var said: Dictionary = _main.shown()["commands"]
	if said["can_stop"] or said["can_arm"] or _main._commands._defaults.fresh(Time.get_ticks_msec()) != null:
		_finish("something of the last robot is left: %s" % said)


## On the way a real mouse takes, on whatever the button says now.
func _click() -> void:
	_point(true)
	_point(false)


func _point(is_down: bool, beside := Vector2.ZERO) -> void:
	_listen()
	var at := _middle() + beside
	_move_to(at)
	var press := InputEventMouseButton.new()
	press.position = at
	press.global_position = at
	press.button_index = MOUSE_BUTTON_LEFT
	press.pressed = is_down
	_hand_in(press)


func _move_to(at: Vector2) -> void:
	var move := InputEventMouseMotion.new()
	move.position = at
	move.global_position = at
	_hand_in(move)


## Where the system does, so that it takes the whole way of the engine.
func _hand_in(event: InputEvent) -> void:
	Input.parse_input_event(event)
	Input.flush_buffered_events()


func _middle() -> Vector2:
	return _main._commands._button.get_global_rect().get_center()


## From Input on, where the engine makes clicks of the first finger.
func _finger(index: int, at: Vector2, is_down: bool) -> void:
	_listen()
	var touch := InputEventScreenTouch.new()
	touch.index = index
	touch.position = at
	touch.pressed = is_down
	_hand_in(touch)


## Down, and never up.
func _press_enter() -> void:
	_listen()
	var key := InputEventKey.new()
	key.keycode = KEY_ENTER
	key.pressed = true
	_hand_in(key)


## On the way a real key takes.
func _press_space() -> void:
	var key := InputEventKey.new()
	key.keycode = KEY_SPACE
	key.pressed = true
	_hand_in(key)


## What the window itself never would.
func _send(frame: String) -> void:
	_main._link._peer.send_text(frame)


func _was_refused(reason: String) -> bool:
	return not _answers.is_empty() and _answers.back()["reason"] == reason


func _finish(problem: String) -> void:
	_main = null
	if problem.is_empty():
		print("check_commands: PASSED")
	else:
		printerr("check_commands: FAILED: %s" % problem)
	quit(0 if problem.is_empty() else 1)

extends Button
## A button that tells when a press begins and how it ends: lifted on it, slid off, or broken off by the
## system. The signals of the engine do not. `button_down` is left out while an earlier press never saw
## its end, an Enter released in another window for one, and `pressed` also comes when the window
## loses the keyboard with the finger still down.
##
## Every press that lands is told, whatever became of the one before and whatever else is held: a second
## finger, the mouse, a key. The newest press holds the button, and only the finger, mouse or key that
## began it ends it.
##
## Fingers are read as touches. The engine makes clicks of one finger at a time only, so that of a
## second one, with a thumb resting elsewhere on the page, comes as nothing but a touch. The clicks it
## makes of a touch come beside it, and are left out here: one tap is one press.

signal came_down
signal lifted
signal slid_off
## Nobody lifted a finger: the system took the press away.
signal broken_off

# InputEvent.DEVICE_ID_INTERNAL, which scripts do not have: the engine made this click up.
const MADE_UP := -2
const NOBODY := ""
const MOUSE := "mouse"

# What holds the button, by the names of _touch(), MOUSE and _key().
var _holder := NOBODY
# Of a web page. Has to be kept, or it is gone.
var _on_touch_cancelled: JavaScriptObject


func _ready() -> void:
	# There the engine makes a plain release of a touch that was cancelled. This hears it first.
	if OS.has_feature("web"):
		_on_touch_cancelled = JavaScriptBridge.create_callback(_cancel_touches)
		JavaScriptBridge.get_interface("window").addEventListener("touchcancel", _on_touch_cancelled, true)


func _notification(what: int) -> void:
	if what in [NOTIFICATION_WM_WINDOW_FOCUS_OUT, NOTIFICATION_APPLICATION_FOCUS_OUT, NOTIFICATION_FOCUS_EXIT]:
		_break_off(_holder)


## Before the engine does its own with it, which is only the look.
func _gui_input(event: InputEvent) -> void:
	if event.device == InputEvent.DEVICE_ID_EMULATION:
		return
	var touch := event as InputEventScreenTouch
	var click := event as InputEventMouseButton
	if touch != null:
		if not touch.pressed:
			_come_up(_touch(touch.index), touch.position, touch.canceled)
		elif not touch.long_press:
			_come_down(_touch(touch.index))
	elif click != null:
		if click.button_index != MOUSE_BUTTON_LEFT:
			return
		if click.device == MADE_UP:
			# The engine takes the pointer away, from a finger too.
			if not click.pressed:
				_break_off(_holder)
		elif click.pressed:
			_come_down(MOUSE)
		else:
			_come_up(MOUSE, click.position, click.canceled)
	elif event.is_action_pressed(&"ui_accept"):
		_come_down(_key(event))
	elif event.is_action_released(&"ui_accept"):
		# A key has no place to slide off to.
		_come_up(_key(event), size / 2, false)


static func _touch(index: int) -> String:
	return "touch %d" % index


static func _key(event: InputEvent) -> String:
	var key := event as InputEventKey
	if key != null:
		return "key %d %d" % [key.device, key.physical_keycode if key.keycode == KEY_NONE else key.keycode]
	var button := event as InputEventJoypadButton
	return "joypad %d %d" % [event.device, button.button_index if button != null else -1]


## Only a press needs the button to be on: one that began ends all the same.
func _come_down(who: String) -> void:
	if disabled:
		return
	_holder = who
	came_down.emit()


func _come_up(who: String, at: Vector2, is_cancelled: bool) -> void:
	if who != _holder:
		return
	if is_cancelled:
		_break_off(who)
		return
	_holder = NOBODY
	if Rect2(Vector2.ZERO, size).has_point(at):
		lifted.emit()
	else:
		slid_off.emit()


func _break_off(who: String) -> void:
	if who != NOBODY and who == _holder:
		_holder = NOBODY
		broken_off.emit()


## `arguments`: the TouchEvent of the page. The engine takes `identifier` for the index of the finger.
func _cancel_touches(arguments: Array) -> void:
	var touches: Variant = arguments[0].changedTouches
	for index in int(touches.length):
		_break_off(_touch(int(touches.item(index).identifier)))

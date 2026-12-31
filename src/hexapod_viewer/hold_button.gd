extends Button
## A button that tells when a press begins and how it ends: lifted on it, slid off, or broken off by the
## system. The signals of the engine do not. `button_down` is left out while an earlier press never saw
## its end, an Enter released in another window for one, and `pressed` also comes when the window
## loses the keyboard with the finger still down.
##
## Every press that lands is told, whatever became of the one before.

signal came_down
signal lifted
signal slid_off
## Nobody lifted a finger: the system took the press away.
signal broken_off

# InputEvent.DEVICE_ID_INTERNAL, which scripts do not have: the engine made this release up.
const MADE_UP := -2

# Of a web page. Has to be kept, or it is gone.
var _on_touch_cancelled: JavaScriptObject


func _ready() -> void:
	# There the engine makes a plain release of a touch that was cancelled. This hears it first.
	if OS.has_feature("web"):
		_on_touch_cancelled = JavaScriptBridge.create_callback(func(_arguments: Array) -> void: broken_off.emit())
		JavaScriptBridge.get_interface("window").addEventListener("touchcancel", _on_touch_cancelled, true)


func _notification(what: int) -> void:
	if what in [NOTIFICATION_WM_WINDOW_FOCUS_OUT, NOTIFICATION_APPLICATION_FOCUS_OUT, NOTIFICATION_FOCUS_EXIT]:
		broken_off.emit()


## Before the engine does its own with it, which is only the look.
func _gui_input(event: InputEvent) -> void:
	var click := event as InputEventMouseButton
	if click != null:
		# A finger comes as a click too.
		if click.button_index != MOUSE_BUTTON_LEFT:
			return
		if click.pressed:
			_come_down()
		elif click.canceled or click.device == MADE_UP:
			broken_off.emit()
		elif Rect2(Vector2.ZERO, size).has_point(click.position):
			lifted.emit()
		else:
			slid_off.emit()
	elif event.is_action_pressed(&"ui_accept"):
		_come_down()
	elif event.is_action_released(&"ui_accept"):
		lifted.emit()


## Only a press needs the button to be on: one that began ends all the same.
func _come_down() -> void:
	if not disabled:
		came_down.emit()

extends PanelContainer
## The picture of the camera with its layers: the text of the robot, the obstacles, the
## horizon. The buttons of the walk are here too, and what they switch is in the robot panel.

signal layer_toggled(layer: String, is_on: bool)

# The engine spells it so. cspell:ignore centered
const AgedValue := preload("res://aged_value.gd")
const HudText := preload("res://hud_text.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const PanelHeading := preload("res://panel_heading.gd")
const PictureOverlay := preload("res://picture_overlay.gd")
const PictureState := preload("res://picture_state.gd")

const LAYERS: Array[String] = [
	Labels.LAYER_DEPTH, Labels.LAYER_INFRARED, Labels.LAYER_TELEMETRY, Labels.LAYER_GYROSCOPE,
	Labels.LAYER_PATH, Labels.LAYER_FOOTHOLDS, Labels.LAYER_OBSTACLES,
]
const HUD_MARGIN := 10.0
const MIN_PICTURE := Vector2(240, 180)
const TOUCH_HEIGHT := 44.0
const LOW_HEIGHT := 34.0
# An obstacle on a live picture is shown where it is, not where it was: they come 5 times a
# second.
const OBSTACLE_LIMIT_MS := 1000

var picture_texture: ImageTexture

var _heading := PanelHeading.new(Labels.VIDEO)
var _buttons := {}
var _stack := Control.new()
var _picture := TextureRect.new()
var _overlay := PictureOverlay.new()
var _hud_panel := PanelContainer.new()
var _hud_label := Label.new()
var _state_panel := PanelContainer.new()
var _state_label := Label.new()
var _hud := AgedValue.new()
var _obstacles := AgedValue.new()
var _available := {}


func _init() -> void:
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	column.add_child(_heading)
	var row := HFlowContainer.new()
	row.add_theme_constant_override("h_separation", 6)
	row.add_theme_constant_override("v_separation", 6)
	for layer in LAYERS:
		row.add_child(_button_of(layer))
		set_available(layer, false)
	column.add_child(row)
	_build_stack()
	column.add_child(_stack)
	var note := Label.new()
	note.theme_type_variation = &"Note"
	note.text = Labels.VIDEO_NOTE
	note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	column.add_child(note)
	add_child(column)


func _button_of(layer: String) -> Button:
	var button := Button.new()
	button.text = layer
	button.toggle_mode = true
	button.button_pressed = true
	button.toggled.connect(func(is_on: bool) -> void:
		layer_toggled.emit(layer, is_on)
		_overlay.queue_redraw())
	_buttons[layer] = button
	return button


func _build_stack() -> void:
	_stack.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_stack.custom_minimum_size = MIN_PICTURE
	_stack.clip_contents = true
	var ground := ColorRect.new()
	ground.color = Palette.EMPTY_PICTURE
	ground.set_anchors_preset(Control.PRESET_FULL_RECT)
	_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	_picture.set_anchors_preset(Control.PRESET_FULL_RECT)
	_hud_panel.theme_type_variation = &"Shade"
	_hud_panel.position = Vector2(HUD_MARGIN, HUD_MARGIN)
	_hud_label.theme_type_variation = &"Hud"
	_hud_panel.add_child(_hud_label)
	_state_panel.theme_type_variation = &"Shade"
	_state_panel.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	_state_panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_state_panel.grow_vertical = Control.GROW_DIRECTION_BOTH
	_state_label.theme_type_variation = &"Alarm"
	_state_panel.add_child(_state_label)
	for child: Control in [ground, _picture, _overlay, _hud_panel, _state_panel]:
		_stack.add_child(child)


## Low windows get lower buttons; a narrow one is a touch screen, and scrolls.
func arrange(is_narrow: bool, is_low: bool, width: float) -> void:
	for button: Button in _buttons.values():
		button.custom_minimum_size.y = LOW_HEIGHT if is_low and not is_narrow else TOUCH_HEIGHT
	_stack.custom_minimum_size.y = maxf(MIN_PICTURE.y, width * 0.75) if is_narrow else MIN_PICTURE.y


## A layer whose data do not come cannot be switched on.
func set_available(layer: String, is_available: bool) -> void:
	if _available.get(layer) == is_available:
		return
	_available[layer] = is_available
	_buttons[layer].disabled = not is_available
	_buttons[layer].tooltip_text = "" if is_available else Labels.LAYER_NOT_AVAILABLE


func is_shown(layer: String) -> bool:
	return _available[layer] and _buttons[layer].button_pressed


func take_hud(data: Dictionary, now_ms: int) -> void:
	_hud.take("\n".join(HudText.lines_of(data.get("text"))), now_ms)


func take_obstacles(data: Dictionary, now_ms: int) -> void:
	_obstacles.take(data, now_ms)


## The texture is kept while the size and the format of the pictures stay the same.
func show_picture(image: Image) -> void:
	if (
		picture_texture != null
		and Vector2i(picture_texture.get_size()) == image.get_size()
		and picture_texture.get_format() == image.get_format()
	):
		picture_texture.update(image)
		return
	picture_texture = ImageTexture.create_from_image(image)
	_picture.texture = picture_texture
	_overlay.set_picture_size(picture_texture.get_size())


## `state` of PictureState, `age_ms` NAN when unknown, `tilt` null when unknown.
func refresh(now_ms: int, source: String, state: int, age_ms: float, rate_hz: float, tilt: Variant) -> void:
	var has_data := state != PictureState.NO_DATA
	var is_live := state == PictureState.LIVE
	var age := Labels.SECONDS % (maxf(age_ms, 0.0) / 1000.0) if has_data and PictureState.is_known(age_ms) else Labels.NOT_AVAILABLE
	_heading.say(Labels.VIDEO_CAPTION % [
		source,
		Labels.PICTURE_SIZE % [picture_texture.get_width(), picture_texture.get_height()]
				if has_data and picture_texture != null else Labels.NOT_AVAILABLE,
		Labels.HERTZ % rate_hz if has_data else Labels.NOT_AVAILABLE,
		age,
	])
	_picture.modulate = Color.WHITE if is_live else Palette.STALE
	_state_panel.visible = not is_live
	_state_label.text = state_text(state, age)

	var hud: Variant = _hud.fresh(now_ms)
	set_available(Labels.LAYER_TELEMETRY, hud != null)
	_hud_panel.visible = is_shown(Labels.LAYER_TELEMETRY) and not (hud as String).is_empty()
	if hud != null and hud != _hud_label.text:
		_hud_label.text = hud
		_hud_panel.reset_size()

	set_available(Labels.LAYER_OBSTACLES, _obstacles.fresh(now_ms) != null)
	var obstacles: Variant = _obstacles.fresh(now_ms, OBSTACLE_LIMIT_MS)
	_overlay.set_obstacles(obstacles if is_live and obstacles != null and is_shown(Labels.LAYER_OBSTACLES) else {})
	set_available(Labels.LAYER_GYROSCOPE, tilt != null)
	_overlay.set_tilt(tilt if is_shown(Labels.LAYER_GYROSCOPE) else null)


static func state_text(state: int, age: String) -> String:
	match state:
		PictureState.LIVE:
			return Labels.OK
		PictureState.NOT_LIVE:
			return "%s · %s" % [Labels.NOT_LIVE, age]
		PictureState.UNREADABLE:
			return Labels.UNREADABLE
	return Labels.NO_DATA


## What the panel says, for a test.
func shown() -> Dictionary:
	var obstacles := []
	for box: Array in PictureOverlay.boxes(_overlay._obstacles, Rect2(Vector2.ZERO, Vector2.ONE)):
		obstacles.append(Labels.METRES % box[1])
	return {
		"caption": _heading.caption(),
		"state": _state_label.text,
		"hud": _hud_label.text if _hud_panel.visible else "",
		"obstacles": obstacles,
		"horizon": _overlay._tilt != null,
		"layers": LAYERS.filter(func(layer: String) -> bool: return _available[layer]),
	}

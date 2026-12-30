extends PanelContainer
## The picture of the camera with its layers: the depth over it, the infrared in its place, the
## text of the robot, the obstacles, the horizon. The buttons of the walk are here too, and what they switch is in the robot panel.

signal layer_toggled(layer: String, is_on: bool)

# The engine spells it so. cspell:ignore centered colors
const AgedValue := preload("res://aged_value.gd")
const HudText := preload("res://hud_text.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const PanelHeading := preload("res://panel_heading.gd")
const PictureOverlay := preload("res://picture_overlay.gd")
const PictureState := preload("res://picture_state.gd")

const LAYERS: Array[String] = [
	Labels.LAYER_DEPTH, Labels.LAYER_INFRARED, Labels.LAYER_TELEMETRY, Labels.LAYER_GYROSCOPE,
	Labels.LAYER_PATH, Labels.LAYER_FOOTHOLDS, Labels.LAYER_OBSTACLES,
]
## A picture of its own each, which the robot makes and sends only while they are on.
const OFF_AT_FIRST: Array[String] = [Labels.LAYER_DEPTH, Labels.LAYER_INFRARED]
const RAMP_SIZE := Vector2(120, 12)
const NO_DATA_SIZE := Vector2(12, 12)
const OPACITY_WIDTH := 110.0
const OPACITY_VALUE_WIDTH := 40.0
const OPACITY_PERCENT := 60.0
const OPACITY_STEP := 5.0
const HUD_MARGIN := 10.0
const MIN_PICTURE := Vector2(240, 180)
const SMALL_PICTURE_HEIGHT := 160.0
# So that the lines of the robot do not hide a small picture.
const SMALL_HUD_FONT_SIZE := 9
const TOUCH_HEIGHT := 44.0
const LOW_HEIGHT := 34.0
const SMALL_HEIGHT := 28.0
# An obstacle on a live picture is shown where it is, not where it was: they come 5 times a
# second.
const OBSTACLE_LIMIT_MS := 1000

## Of the picture itself, colour or infrared; null before the first.
var picture_texture: ImageTexture
var depth_texture: ImageTexture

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
var _is_infrared := false
var _is_depth_live := false
## Whether the depth, and the obstacles found in it, lie over the colour picture.
var _is_aligned := false
## The same of the infrared picture.
var _is_infrared_aligned := false
# Layer -> whether the panel it is drawn in is not shown.
var _left_out := {}
var _legend := HFlowContainer.new()
var _near_label := Label.new()
var _far_label := Label.new()
var _depth_state_label := Label.new()
var _opacity := HSlider.new()
var _opacity_label := Label.new()
var _note := Label.new()
var _is_small := false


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
	_build_legend()
	column.add_child(_legend)
	_note.theme_type_variation = &"Note"
	_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	# A label shows its tooltip only when the pointer reaches it.
	_note.mouse_filter = MOUSE_FILTER_PASS
	column.add_child(_note)
	add_child(column)
	_follow_buttons()


func _button_of(layer: String) -> Button:
	var button := Button.new()
	button.text = layer
	button.toggle_mode = true
	button.button_pressed = layer not in OFF_AT_FIRST
	button.toggled.connect(func(is_on: bool) -> void:
		_follow_buttons()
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


## From near to far as the depth is coloured, what no data looks like, and how much of the
## picture shows through.
func _build_legend() -> void:
	_legend.add_theme_constant_override("h_separation", 8)
	_legend.add_theme_constant_override("v_separation", 4)
	var ramp := TextureRect.new()
	var gradient := Gradient.new()
	gradient.offsets = PackedFloat32Array(Palette.DEPTH_STOPS)
	gradient.colors = PackedColorArray(Palette.DEPTH_RAMP)
	var ramp_texture := GradientTexture1D.new()
	ramp_texture.gradient = gradient
	ramp.texture = ramp_texture
	ramp.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	ramp.custom_minimum_size = RAMP_SIZE
	var no_data := Panel.new()
	var swatch := StyleBoxFlat.new()
	swatch.bg_color = Palette.DEPTH_NO_DATA
	swatch.border_color = Palette.MUTED
	swatch.set_border_width_all(1)
	no_data.add_theme_stylebox_override("panel", swatch)
	no_data.custom_minimum_size = NO_DATA_SIZE
	_opacity.min_value = 0.0
	_opacity.max_value = 100.0
	_opacity.step = OPACITY_STEP
	_opacity.value = OPACITY_PERCENT
	_opacity.custom_minimum_size.x = OPACITY_WIDTH
	_opacity.tooltip_text = Labels.DEPTH_OPACITY_TOOLTIP
	# The wheel scrolls the page.
	_opacity.scrollable = false
	_opacity_label.text = Labels.PERCENT % OPACITY_PERCENT
	_opacity_label.custom_minimum_size.x = OPACITY_VALUE_WIDTH
	for child: Control in [
		_small(Label.new(), Labels.DEPTH_LEGEND), _small(_near_label), ramp, _small(_far_label), no_data,
		_small(Label.new(), Labels.DEPTH_NO_DATA), _small(Label.new(), Labels.DEPTH_OPACITY), _opacity,
		_small(_opacity_label, _opacity_label.text), _depth_state_label,
	]:
		child.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		_legend.add_child(child)
	_small(_depth_state_label)
	_depth_state_label.add_theme_color_override("font_color", Palette.WARNING)


func _small(label: Label, text := "") -> Label:
	label.theme_type_variation = &"Small"
	label.text = text
	return label


## What the layers that are on make of the panel: whose picture it is, and what is said below.
func _follow_buttons() -> void:
	var is_infrared := is_shown(Labels.LAYER_INFRARED)
	if is_infrared != _is_infrared:
		_is_infrared = is_infrared
		# The other picture must not stay on the screen under this name.
		picture_texture = null
		_picture.texture = null
		_overlay.set_picture_size(Vector2.ZERO)
	# Laid over the colour picture, it is what the colour lens would have seen.
	_overlay.field_of_view = (
			PictureOverlay.INFRARED_FIELD_OF_VIEW_DEGREES if is_infrared and not _is_infrared_aligned
			else PictureOverlay.FIELD_OF_VIEW_DEGREES)
	var has_depth := is_shown(Labels.LAYER_DEPTH)
	_legend.visible = has_depth
	if not has_depth:
		depth_texture = null
		_overlay.set_depth(null, 0.0)
	_say_note()


func _say_note() -> void:
	var where := Labels.NOTE_OVER_COLOUR
	var short := Labels.NOTE_SHORT
	if is_shown(Labels.LAYER_INFRARED):
		if _is_aligned != _is_infrared_aligned:
			where = Labels.NOTE_INFRARED_APART
			short = Labels.NOTE_SHORT_INFRARED_APART
		else:
			where = Labels.NOTE_INFRARED_ALIGNED if _is_aligned else Labels.NOTE_INFRARED
			short = Labels.NOTE_SHORT_INFRARED_ALIGNED if _is_aligned else Labels.NOTE_SHORT_INFRARED
	elif _is_aligned:
		where = Labels.NOTE_ALIGNED
		short = Labels.NOTE_SHORT_ALIGNED
	elif is_shown(Labels.LAYER_DEPTH):
		where = Labels.NOTE_DEPTH_OVER_COLOUR
		short = Labels.NOTE_SHORT_DEPTH
	var whole := Labels.NOTE % [where, Labels.NOTE_HORIZON]
	_note.text = short if _is_small else whole
	_note.tooltip_text = whole if _is_small else ""


## Low windows and a small panel, which is also shorter of words, get lower buttons; a narrow one is a touch screen, and scrolls.
func arrange(is_narrow: bool, is_low: bool, is_small: bool, width: float) -> void:
	for button: Button in _buttons.values():
		button.custom_minimum_size.y = (
				SMALL_HEIGHT if is_small else LOW_HEIGHT if is_low and not is_narrow else TOUCH_HEIGHT)
	_is_small = is_small
	if is_small:
		_hud_label.add_theme_font_size_override("font_size", SMALL_HUD_FONT_SIZE)
	else:
		_hud_label.remove_theme_font_size_override("font_size")
	_hud_panel.reset_size()
	_say_note()
	_stack.custom_minimum_size.y = (
			maxf(MIN_PICTURE.y, width * 0.75) if is_narrow else SMALL_PICTURE_HEIGHT if is_small else MIN_PICTURE.y)


## A layer whose data do not come cannot be switched on.
func set_available(layer: String, is_available: bool) -> void:
	if _available.get(layer) == is_available:
		return
	_available[layer] = is_available
	_show_button(layer)
	_follow_buttons()


## Layers that are drawn in another panel have no button to press while that one is not shown.
func set_in_layout(layers: Array, is_in_layout: bool) -> void:
	for layer: String in layers:
		_left_out[layer] = not is_in_layout
		_show_button(layer)


func _show_button(layer: String) -> void:
	var is_left_out: bool = _left_out.get(layer, false)
	_buttons[layer].disabled = is_left_out or not _available[layer]
	_buttons[layer].tooltip_text = Labels.LAYER_NOT_IN_LAYOUT if is_left_out else (
			"" if _available[layer] else Labels.LAYER_NOT_AVAILABLE)


func is_shown(layer: String) -> bool:
	return _available.get(layer, false) and _buttons[layer].button_pressed


func take_hud(data: Dictionary, now_ms: int) -> void:
	_hud.take("\n".join(HudText.lines_of(data.get("text"))), now_ms)


func take_obstacles(data: Dictionary, now_ms: int) -> void:
	_obstacles.take(data, now_ms)


## The colour picture, or the infrared one while that layer is on.
func show_picture(image: Image) -> void:
	picture_texture = _updated(picture_texture, image)
	_picture.texture = picture_texture
	_overlay.set_picture_size(picture_texture.get_size())


## The depth in colour. It is on the screen from the next refresh_depth() on.
func show_depth(image: Image) -> void:
	depth_texture = _updated(depth_texture, image)
	_overlay.queue_redraw()


## The texture is kept while the size and the format of the pictures stay the same.
static func _updated(texture: ImageTexture, image: Image) -> ImageTexture:
	if (
		texture == null
		or Vector2i(texture.get_size()) != image.get_size()
		or texture.get_format() != image.get_format()
	):
		return ImageTexture.create_from_image(image)
	texture.update(image)
	return texture


## `state` of PictureState, `age_ms` NAN when unknown, `about` what the gateway says of the depth,
## see GatewayFrame.optional_pictures_of(). Before refresh(), which knows whether the picture below
## is live.
func refresh_depth(state: int, age_ms: float, about: Dictionary) -> void:
	_is_depth_live = state == PictureState.LIVE
	_near_label.text = _distance(JsonValues.number(about, "near_m"))
	_far_label.text = _distance(JsonValues.number(about, "far_m"))
	var is_aligned := _lies_over_colour(about)
	if is_aligned != _is_aligned:
		_is_aligned = is_aligned
		_say_note()
	_depth_state_label.text = "" if _is_depth_live else state_text(state, _age_text(state, age_ms))


## `about` what the gateway says of the infrared picture. The older gateway never lays it over the colour one.
func refresh_infrared(about: Dictionary) -> void:
	var is_aligned := _lies_over_colour(about)
	if is_aligned != _is_infrared_aligned:
		_is_infrared_aligned = is_aligned
		_follow_buttons()


static func _lies_over_colour(about: Dictionary) -> bool:
	return JsonValues.text(about, "aligned_to") == "colour"


static func _distance(metres: float) -> String:
	return Labels.METRES % metres if is_finite(metres) else Labels.NOT_AVAILABLE


static func _age_text(state: int, age_ms: float) -> String:
	if state == PictureState.NO_DATA or not PictureState.is_known(age_ms):
		return Labels.NOT_AVAILABLE
	return Labels.SECONDS % (maxf(age_ms, 0.0) / 1000.0)


## `state` of PictureState, `age_ms` NAN when unknown, `tilt` null when unknown.
func refresh(now_ms: int, source: String, state: int, age_ms: float, rate_hz: float, tilt: Variant) -> void:
	var has_data := state != PictureState.NO_DATA
	var is_live := state == PictureState.LIVE
	var age := _age_text(state, age_ms)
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

	# Like the obstacles found in it, it is laid over nothing that is old, and is not old itself.
	var is_depth_on := is_live and _is_depth_live and is_shown(Labels.LAYER_DEPTH)
	_opacity_label.text = Labels.PERCENT % _opacity.value
	_overlay.set_depth(depth_texture if is_depth_on else null, _opacity.value / 100.0)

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
		"depth": _overlay._depth != null,
		"legend": [_near_label.text, _far_label.text, _depth_state_label.text] if _legend.visible else [],
		"note": _note.text,
		"layers": LAYERS.filter(func(layer: String) -> bool: return _available[layer]),
	}

extends PanelContainer
## A small caption with a reading under it.

const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")

var _value := Label.new()


func _init(caption: String, tooltip := "") -> void:
	theme_type_variation = &"Tile"
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	tooltip_text = tooltip
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 0)
	var name_label := Label.new()
	name_label.theme_type_variation = &"Tiny"
	name_label.text = caption
	name_label.clip_text = true
	_value.theme_type_variation = &"Reading"
	_value.clip_text = true
	column.add_child(name_label)
	column.add_child(_value)
	add_child(column)
	say("")


## An empty text is "not available".
func say(reading: String) -> void:
	_value.text = Labels.NOT_AVAILABLE if reading.is_empty() else reading
	_value.self_modulate = Palette.MUTED if reading.is_empty() else Color.WHITE


func text() -> String:
	return _value.text

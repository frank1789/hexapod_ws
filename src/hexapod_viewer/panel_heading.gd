extends HBoxContainer
## The name of a panel, and at the right what it shows.

# The engine spells it so. cspell:ignore behavior
var _caption := Label.new()


func _init(title: String, caption := "") -> void:
	add_theme_constant_override("separation", 8)
	var heading := Label.new()
	heading.theme_type_variation = &"Heading"
	heading.text = title
	_caption.theme_type_variation = &"Small"
	_caption.text = caption
	_caption.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_caption.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_caption.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(heading)
	add_child(_caption)


func say(caption: String) -> void:
	_caption.text = caption


func caption() -> String:
	return _caption.text

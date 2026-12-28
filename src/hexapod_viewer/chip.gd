extends PanelContainer
## One thing of the top bar: a mark whose colour says how it is, and a few words.

# The engine spells it so. cspell:ignore colored
const Palette := preload("res://palette.gd")

const MARK_SIZE := 10.0


class Mark:
	extends Control
	var colour := Palette.MUTED:
		set(value):
			if value != colour:
				colour = value
				queue_redraw()
	## A warning is a triangle, so that it is not told by its colour alone.
	var is_warning := false

	func _init() -> void:
		custom_minimum_size = Vector2(MARK_SIZE, MARK_SIZE)
		size_flags_vertical = Control.SIZE_SHRINK_CENTER

	func _draw() -> void:
		if is_warning:
			draw_colored_polygon([Vector2(MARK_SIZE / 2, 0), Vector2(MARK_SIZE, MARK_SIZE), Vector2(0, MARK_SIZE)], colour)
		else:
			draw_circle(size / 2, MARK_SIZE / 2 - 1, colour, true, -1, true)


var _mark := Mark.new()
var _label := Label.new()


func _init() -> void:
	theme_type_variation = &"Chip"
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	_label.theme_type_variation = &"Small"
	_label.add_theme_color_override("font_color", Palette.TEXT)
	row.add_child(_mark)
	row.add_child(_label)
	add_child(row)


func say(text: String, colour: Color, is_warning := false) -> void:
	_label.text = text
	_mark.is_warning = is_warning
	_mark.colour = colour


func text() -> String:
	return _label.text

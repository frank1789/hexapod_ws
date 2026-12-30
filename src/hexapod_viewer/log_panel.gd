extends PanelContainer
## The last lines of the log of the robot, the newest on top, to be filtered and held still. It lies
## over the panels like the guide of the joypad, and below the strip with STOP.

const JoypadGuide := preload("res://joypad_guide.gd")
const Labels := preload("res://labels.gd")
const LogLines := preload("res://log_lines.gd")
const Palette := preload("res://palette.gd")
const SilenceDetector := preload("res://silence_detector.gd")

const WIDTH := 600.0
## The logger repeats its last lines every two seconds, whether or not there is a new one.
const SILENCE_MS := 7000
const LEVEL_COLOURS := {
	"debug": Palette.MUTED, "info": Palette.TEXT, "warn": Palette.WARNING, "error": Palette.ALARM, "fatal": Palette.ALARM,
}

var _lines := LogLines.new()
var _silence := SilenceDetector.new(SILENCE_MS)
var _state := Label.new()
var _level := OptionButton.new()
var _source := OptionButton.new()
var _pause: Button
var _text := RichTextLabel.new()
var _shown_revision := -1
var _count := 0


func _init() -> void:
	hide()
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	var heading := HBoxContainer.new()
	heading.add_theme_constant_override("separation", 10)
	var title := Label.new()
	title.theme_type_variation = &"Heading"
	title.text = Labels.LOG
	title.size_flags_horizontal = SIZE_EXPAND_FILL
	heading.add_child(JoypadGuide.button(Labels.CLOSE, Labels.LOG_CLOSE_TOOLTIP, hide))
	heading.add_child(title)
	column.add_child(heading)
	_state.theme_type_variation = &"Small"
	_state.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	column.add_child(_state)
	var filters := HFlowContainer.new()
	filters.add_theme_constant_override("h_separation", 10)
	_level.tooltip_text = Labels.LOG_LEVEL_TOOLTIP
	for level: String in Labels.LOG_LEVELS:
		_level.add_item(Labels.LOG_LEVELS[level])
		_level.set_item_metadata(-1, level)
	_source.tooltip_text = Labels.LOG_SOURCE_TOOLTIP
	_list_sources()
	for list: OptionButton in lists():
		list.focus_mode = FOCUS_NONE
		list.custom_minimum_size.y = JoypadGuide.BUTTON_SIZE.y
		list.item_selected.connect(func(_index: int) -> void: _write())
		filters.add_child(list)
	_pause = JoypadGuide.button(Labels.LOG_PAUSE, Labels.LOG_PAUSE_TOOLTIP, _toggle_pause)
	_pause.remove_theme_font_size_override("font_size")
	filters.add_child(_pause)
	column.add_child(filters)
	_text.fit_content = true
	_text.scroll_active = false
	_text.size_flags_horizontal = SIZE_EXPAND_FILL
	_text.focus_mode = FOCUS_NONE
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.size_flags_vertical = SIZE_EXPAND_FILL
	scroll.add_child(_text)
	column.add_child(scroll)
	add_child(column)


## The lists of the filters: the space bar has to stop the robot while one is open, too.
func lists() -> Array[OptionButton]:
	return [_level, _source]


func toggle() -> void:
	visible = not visible


## The whole width of a narrow window, and at the right side of a wide one.
func arrange(is_narrow: bool) -> void:
	size_flags_horizontal = SIZE_FILL if is_narrow else SIZE_SHRINK_END
	custom_minimum_size.x = 0.0 if is_narrow else WIDTH


func take_log(data: Dictionary, now_ms: int) -> void:
	_silence.heard(now_ms)
	_lines.take(data)


func refresh(now_ms: int) -> void:
	if not visible:
		return
	_say_state(_silence.is_silent(now_ms))
	if _shown_revision != _lines.revision:
		_shown_revision = _lines.revision
		_list_sources()
		_write()


## Whether lines arrive, and whether they are kept: neither can be seen from the lines themselves.
func _say_state(is_silent: bool) -> void:
	var colour := Palette.WARNING
	if is_silent:
		_state.text = Labels.LOG_NO_DATA
	elif not _lines.problem.is_empty():
		_state.text = Labels.LOG_NOT_WRITTEN % _lines.problem
		colour = Palette.ALARM
	elif _lines.file.is_empty():
		_state.text = Labels.LOG_NO_FILE
	else:
		_state.text = Labels.LOG_WRITTEN % _lines.file
		colour = Palette.MUTED
	_state.add_theme_color_override("font_color", colour)
	_pause.text = Labels.LOG_RESUME % _lines.held() if _lines.is_paused else Labels.LOG_PAUSE


func _toggle_pause() -> void:
	_lines.pause(not _lines.is_paused)


## Keeps the chosen one, also when none of its lines is left.
func _list_sources() -> void:
	var chosen: String = _source.get_selected_metadata() if _source.item_count > 0 else LogLines.ANY
	var names := _lines.sources()
	if chosen != LogLines.ANY and not names.has(chosen):
		names.append(chosen)
	var listed := range(1, _source.item_count).map(func(index: int) -> String: return _source.get_item_metadata(index))
	if _source.item_count > 0 and listed == Array(names):
		return
	_source.clear()
	for name_of_source: String in [LogLines.ANY] + names:
		_source.add_item(Labels.LOG_ANY_SOURCE if name_of_source == LogLines.ANY else name_of_source)
		_source.set_item_metadata(-1, name_of_source)
		if name_of_source == chosen:
			_source.select(_source.item_count - 1)


## add_text() and no markup: a line may hold anything, brackets too.
func _write() -> void:
	var lines := _lines.shown(_level.get_selected_metadata(), _source.get_selected_metadata())
	_count = lines.size()
	_text.clear()
	if lines.is_empty():
		_text.push_color(Palette.MUTED)
		_text.add_text(Labels.LOG_EMPTY if _lines.size() == 0 else Labels.LOG_NONE_CHOSEN % _lines.size())
		_text.pop()
		return
	for line: Dictionary in lines:
		if line.has("missing"):
			_text.push_color(Palette.WARNING)
			_text.add_text(Labels.LOG_MISSING % line["missing"] + "\n")
			_text.pop()
			continue
		_text.push_color(Palette.MUTED)
		_text.add_text(Labels.LOG_TIME % [Time.get_time_string_from_unix_time(int(line["t_ms"] / 1000.0)), line["source"]])
		_text.pop()
		_text.push_color(LEVEL_COLOURS[line["level"]])
		_text.add_text(Labels.LOG_LINE % [Labels.LOG_LEVEL_NAMES[line["level"]], line["text"]] + "\n")
		_text.pop()


## What the panel says, for a test.
func shown() -> Dictionary:
	return {
		"open": visible, "state": _state.text, "lines": _text.get_parsed_text().strip_edges(), "count": _count,
		"pause": _pause.text, "sources": range(_source.item_count).map(func(i: int) -> String: return _source.get_item_text(i)),
	}

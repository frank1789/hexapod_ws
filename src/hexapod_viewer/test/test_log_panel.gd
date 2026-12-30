extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const Labels := preload("res://labels.gd")
const LogLines := preload("res://log_lines.gd")
const LogPanel := preload("res://log_panel.gd")

const HEARD_MS := 1000
const OLD_MS := HEARD_MS + LogPanel.SILENCE_MS


func _recorded() -> Dictionary:
	return GatewayFrame.parse_text(Fixtures.text("log.json"))["data"]


## Lines that say their own number.
func _frame(first: int, count: int, run := "a", level := "info", source := "walk") -> Dictionary:
	var lines := range(first, first + count).map(func(number: int) -> Dictionary:
		return {"t_ms": 1000.0 * number, "level": level, "source": source, "text": str(number)})
	return {"run": run, "file": "f", "problem": "", "first": float(first), "lines": lines}


func _texts(lines: LogLines) -> Array:
	return lines.shown("debug", LogLines.ANY).map(func(line: Dictionary) -> Variant: return line.get("text", line.get("missing")))


func _open_panel() -> LogPanel:
	var panel := LogPanel.new()
	panel.toggle()
	return panel


func test_a_line_that_comes_again_is_shown_once() -> void:
	var lines := LogLines.new()
	lines.take(_frame(0, 3))
	lines.take(_frame(0, 3))
	lines.take(_frame(1, 4))
	check_equal(_texts(lines), ["4", "3", "2", "1", "0"], "newest first, each once")
	var revision := lines.revision
	lines.take(_frame(1, 4))
	check_equal(lines.revision, revision, "nothing new, nothing to draw")


func test_lines_that_went_by_are_counted() -> void:
	var lines := LogLines.new()
	lines.take(_frame(100, 2))
	check_equal(_texts(lines), ["101", "100"], "what was before this viewer is not missing")
	lines.take(_frame(107, 1))
	check_equal(_texts(lines), ["107", 5, "101", "100"], "five of them")
	check_equal(lines.shown("fatal", "nobody").size(), 1, "whatever is chosen: nobody knows what they were")


func test_a_logger_that_starts_again_begins_at_zero() -> void:
	var lines := LogLines.new()
	lines.take(_frame(50, 2))
	lines.take(_frame(0, 1, "b"))
	check_equal(_texts(lines), ["0", "51", "50"], "the new one is not taken for an old one")


func test_only_so_many_are_kept() -> void:
	var lines := LogLines.new()
	lines.take(_frame(0, LogLines.KEPT + 10))
	check_equal(lines.size(), LogLines.KEPT, "the oldest went")
	check_equal(_texts(lines).back(), "10", "from here on")


func test_filters() -> void:
	var lines := LogLines.new()
	lines.take(_frame(0, 1, "a", "info", "walk"))
	lines.take(_frame(1, 1, "a", "warn", "motion"))
	lines.take(_frame(2, 1, "a", "fatal", "walk"))
	check_equal(lines.sources(), ["motion", "walk"] as Array[String], "sources")
	for case: Array in [["debug", "", 3], ["warn", "", 2], ["error", "", 1], ["debug", "walk", 2], ["warn", "walk", 1], ["error", "motion", 0]]:
		check_equal(lines.shown(case[0], case[1]).size(), case[2], "%s of '%s'" % [case[0], case[1]])


func test_a_pause_holds_the_lines_and_loses_none() -> void:
	var lines := LogLines.new()
	lines.take(_frame(0, 1))
	lines.pause(true)
	lines.take(_frame(0, 3))
	check_equal([_texts(lines), lines.held()], [["0"], 2], "held")
	lines.pause(false)
	check_equal([_texts(lines), lines.held()], [["2", "1", "0"], 0], "and then there")


func test_a_frame_that_cannot_be_read_changes_nothing_or_says_so() -> void:
	for broken: Dictionary in [{}, {"run": "a"}, {"run": 1, "first": 0.0, "lines": []}, {"run": "a", "first": "0", "lines": []},
			{"run": "a", "first": 0.0, "lines": "no"}, {"run": "a", "first": -1.0, "lines": []}]:
		var lines := LogLines.new()
		lines.take(broken)
		check_equal(lines.revision, 0, "%s" % broken)
	var lines := LogLines.new()
	lines.take({"run": "a", "first": 0.0, "lines": ["no", {"t_ms": 1.0, "level": "loud"}, {"t_ms": null, "level": "info"}]})
	check_equal(_texts(lines), [1, 1, 1], "three lines nobody can read")


func test_the_recorded_log() -> void:
	var panel := _open_panel()
	panel.take_log(_recorded(), HEARD_MS)
	panel.refresh(HEARD_MS)
	var said := panel.shown()
	check_equal(said["lines"], "21:21:53  motion  WARN  the robot stopped: STOP (playstation) was pressed\n"
			+ "21:21:52  joypad  info  playstation pressed", "the lines")
	check_equal(said["state"], Labels.LOG_WRITTEN % "hexapod-20261227T212000000Z.jsonl", "the file")
	check_equal(said["sources"], [Labels.LOG_ANY_SOURCE, "joypad", "motion"], "the sources")
	panel.free()


func test_it_says_when_there_is_nothing_and_when_nothing_comes() -> void:
	var panel := _open_panel()
	panel.refresh(HEARD_MS)
	check_equal([panel.shown()["state"], panel.shown()["lines"]], [Labels.LOG_NO_DATA, Labels.LOG_EMPTY], "never heard")
	panel.take_log(_frame(0, 0), HEARD_MS)
	panel.refresh(HEARD_MS)
	check_equal([panel.shown()["state"], panel.shown()["lines"]], [Labels.LOG_WRITTEN % "f", Labels.LOG_EMPTY], "an empty log")
	panel.take_log(_recorded(), HEARD_MS)
	panel.refresh(OLD_MS)
	check_equal([panel.shown()["state"], panel.shown()["count"]], [Labels.LOG_NO_DATA, 2], "silent, and the old lines stay")
	panel.free()


## The robot goes on without its memory, so somebody has to be told.
func test_a_log_that_is_not_written_says_why() -> void:
	var panel := _open_panel()
	var frame := _frame(0, 1)
	frame["file"] = ""
	frame["problem"] = "no space left"
	panel.take_log(frame, HEARD_MS)
	panel.refresh(HEARD_MS)
	check_equal(panel.shown()["state"], Labels.LOG_NOT_WRITTEN % "no space left", "why")
	frame["problem"] = ""
	panel.take_log(frame, HEARD_MS)
	panel.refresh(HEARD_MS)
	check_equal(panel.shown()["state"], Labels.LOG_NO_FILE, "no file and no reason")
	panel.free()


func test_the_lists_choose_and_keep_what_was_chosen() -> void:
	var panel := _open_panel()
	panel.take_log(_recorded(), HEARD_MS)
	panel.refresh(HEARD_MS)
	panel._source.select(2)
	panel._source.item_selected.emit(2)
	check_equal(panel.shown()["count"], 1, "only motion")
	panel.take_log(_frame(0, 1, "b", "info", "alpha"), HEARD_MS)
	panel.refresh(HEARD_MS)
	check_equal([panel._source.get_selected_metadata(), panel.shown()["count"]], ["motion", 1], "a new source moves the list, not the choice")
	panel._level.select(2)
	panel._level.item_selected.emit(2)
	check_equal(panel.shown()["lines"], Labels.LOG_NONE_CHOSEN % 3, "none is an error, and that is not an empty log")
	panel.free()


func test_a_line_is_shown_as_it_is() -> void:
	var panel := _open_panel()
	var frame := _frame(0, 1)
	frame["lines"][0]["text"] = "[color=red]no[/color] [b]"
	panel.take_log(frame, HEARD_MS)
	panel.refresh(HEARD_MS)
	check(panel.shown()["lines"].ends_with("[color=red]no[/color] [b]"), panel.shown()["lines"])
	panel.free()


## Its buttons and lists command nothing, so a click on one must leave the keyboard to STOP.
func test_nothing_in_it_takes_the_keyboard() -> void:
	var panel := LogPanel.new()
	check(not panel.visible, "closed at first")
	var controls := panel.find_children("*", "BaseButton", true, false)
	check_equal(controls.size(), 4, "close, two lists, pause")
	for control: Control in controls + [panel._text]:
		check_equal(control.focus_mode, Control.FOCUS_NONE, "focus of %s" % control)
	panel._pause.pressed.emit()
	panel.toggle()
	panel.refresh(HEARD_MS)
	check_equal(panel.shown()["pause"], Labels.LOG_RESUME % 0, "paused")
	panel.free()

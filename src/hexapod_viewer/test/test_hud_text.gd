extends "res://test/suite.gd"

const HudText := preload("res://hud_text.gd")


func _lines(raw: Variant) -> Array:
	return Array(HudText.lines_of(raw))


func test_splits_lines_whatever_their_number() -> void:
	check_equal(_lines("ARMED"), ["ARMED"], "one")
	check_equal(_lines("STOPPED\nSERVOS ABSENT\n640x480 · 30 Hz"), ["STOPPED", "SERVOS ABSENT", "640x480 · 30 Hz"], "three")


func test_empty_gives_no_line() -> void:
	check_equal(_lines(""), [], "empty")
	check_equal(_lines("\n \n\t\n"), [], "blank")


func test_not_a_text_gives_no_line() -> void:
	for raw: Variant in [null, 7, ["ARMED"], {"data": "ARMED"}, PackedByteArray([65])]:
		check_equal(_lines(raw), [], "type %d" % typeof(raw))


func test_drops_control_characters() -> void:
	check_equal(_lines("AR\u0007MED\r\n\u001b[31mSTANDING\u009f"), ["ARMED", "[31mSTANDING"], "bell, return, escape")


func test_limits_the_length_of_a_line() -> void:
	var line: String = _lines("x".repeat(500))[0]
	check_equal(line.length(), HudText.MAX_COLUMNS, "columns")
	check(line.ends_with(HudText.ELLIPSIS), "says that it was cut")
	check_equal(_lines("x".repeat(HudText.MAX_COLUMNS)), ["x".repeat(HudText.MAX_COLUMNS)], "one that just fits")


func test_limits_the_number_of_lines() -> void:
	var lines := _lines("line\n".repeat(1000))
	check_equal(lines.size(), HudText.MAX_LINES, "lines")
	check_equal(lines[-1], HudText.ELLIPSIS, "says that it was cut")
	check_equal(_lines("line\n".repeat(HudText.MAX_LINES))[-1], "line", "one that just fits")

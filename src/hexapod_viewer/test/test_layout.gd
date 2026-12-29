extends "res://test/suite.gd"

const Labels := preload("res://labels.gd")
const Layout := preload("res://layout.gd")
const TopBar := preload("res://top_bar.gd")

const WIDE := {
	"robot": [["robot"], ["video", "gyro", "telemetry"], ["servo"]],
	"side_by_side": [["robot", "video"], ["gyro", "telemetry"], ["servo"]],
	"video": [["video"], ["robot", "gyro", "telemetry"], ["servo"]],
	"piloting": [["video"], [], ["servo", "telemetry"]],
}
const NARROW := {
	"robot": ["robot", "video", "gyro", "telemetry", "servo"],
	"side_by_side": ["robot", "video", "gyro", "telemetry", "servo"],
	"video": ["video", "robot", "gyro", "telemetry", "servo"],
	"piloting": ["video", "telemetry", "servo"],
}


func test_each_layout_has_its_places() -> void:
	check_equal(Layout.PRESETS.keys(), WIDE.keys(), "layouts")
	for preset: String in WIDE:
		var places := Layout.places(preset, false)
		check_equal([places["main"], places["right"], places["bottom"]], WIDE[preset], preset)


func test_a_narrow_window_has_one_column_with_the_servos_last() -> void:
	for preset: String in NARROW:
		var places := Layout.places(preset, true)
		check_equal(places["main"], NARROW[preset], preset)
		check(places["right"].is_empty() and places["bottom"].is_empty(), "nothing beside it")
	check_equal(Layout.places("robot", false)["bottom"], ["servo"], "the wide one is as it was")


func test_only_piloting_leaves_panels_out() -> void:
	for preset: String in WIDE:
		var hidden := Layout.PANELS.filter(func(panel: String) -> bool: return not Layout.is_shown(preset, panel))
		check_equal(hidden, ["robot", "gyro"] if preset == Layout.PILOTING else [], preset)


func test_what_is_no_layout_is_the_default() -> void:
	check_equal(Layout.DEFAULT, "robot", "the default")
	for stored: Variant in ["", "mosaic", null, 3, ["video"], {}]:
		check_equal(Layout.known(stored), "robot", str(stored))
	check_equal(Layout.known("piloting"), "piloting", "one that is")
	check_equal(Layout.places("mosaic", false), Layout.places("robot", false), "places")


func test_the_list_offers_each_by_its_name() -> void:
	var bar := TopBar.new()
	var chosen := []
	bar.layout_chosen.connect(func(preset: String) -> void: chosen.append(preset))
	var list := bar.layouts()
	for i in list.item_count:
		check(not list.get_item_text(i).is_empty(), "a name")
		list.item_selected.emit(i)
	check_equal(chosen, WIDE.keys(), "chosen")
	bar.show_layout("piloting")
	check_equal(bar.shown()["layout"], Labels.LAYOUT_NAMES["piloting"], "shown")
	bar.free()

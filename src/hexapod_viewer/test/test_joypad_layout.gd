extends "res://test/suite.gd"

const Controls := preload("res://joypad_controls.gd")
const JoypadDrawing := preload("res://joypad_drawing.gd")
const JoypadGuide := preload("res://joypad_guide.gd")
const Labels := preload("res://labels.gd")
const Layout := preload("res://joypad_layout.gd")

const Side := Layout.Side
## Of the windows the guide has to be readable in, and what the panel and its scroll bar take of it.
const WINDOWS: Array[Vector2] = [Vector2(1440, 900), Vector2(1100, 700), Vector2(800, 900), Vector2(375, 720), Vector2(720, 375)]
const FRAME := 22.0
const SCROLL_BAR := 8.0
## The tilt of the whole pad, which the design has room for.
const TILT := {"at": Vector2(370, 650), "width": 86.0, "side": Side.LEFT}


## Of the drawing in each window, with a scroll bar beside it and without.
func _widths() -> Array[float]:
	var widths: Array[float] = []
	for window in WINDOWS:
		var guide := JoypadGuide.new()
		guide.arrange(window.x < 1100.0)
		var panel := window.x if guide.custom_minimum_size.x == 0.0 else guide.custom_minimum_size.x
		guide.free()
		check(panel <= window.x, "the guide fits into a window of %s" % window)
		widths.append_array([panel - FRAME, panel - FRAME - SCROLL_BAR])
	return widths


func _crosses(line: PackedVector2Array, place: Rect2) -> bool:
	var corners := [place.position, Vector2(place.end.x, place.position.y), place.end, Vector2(place.position.x, place.end.y)]
	for i in line.size() - 1:
		if place.has_point(line[i]) or place.has_point(line[i + 1]):
			return true
		for j in 4:
			if Geometry2D.segment_intersects_segment(line[i], line[i + 1], corners[j], corners[(j + 1) % 4]) != null:
				return true
	return false


func _meet(one: PackedVector2Array, other: PackedVector2Array) -> bool:
	for i in one.size() - 1:
		for j in other.size() - 1:
			if Geometry2D.segment_intersects_segment(one[i], one[i + 1], other[j], other[j + 1]) != null:
				return true
	return false


## What is wrong with a layout; empty when nothing is.
func _problems(layout: Dictionary) -> PackedStringArray:
	var problems := PackedStringArray()
	var whole := Rect2(Vector2.ZERO, layout["size"]).grow(0.01)
	var controls: Array = layout["places"].keys()
	for control: String in controls:
		var place: Rect2 = layout["places"][control]
		var label: Rect2 = layout["labels"][control]
		var line: PackedVector2Array = layout["leaders"][control]
		if not label.has_area() or not whole.encloses(label):
			problems.append("the label of %s is at %s" % [control, label])
		if not layout["pad"].grow(0.01).encloses(place):
			problems.append("%s is not on the pad" % control)
		if label.intersects(layout["pad"]):
			problems.append("the label of %s lies on the pad" % control)
		if not place.grow(0.01).has_point(line[0]) or not label.grow(4.0).has_point(line[-1]) or label.has_point(line[-1]):
			problems.append("the line of %s does not join the two" % control)
		var middle := place.get_center()
		if absf(line[0].x - middle.x) > 0.01 and absf(line[0].y - middle.y) > 0.01:
			problems.append("the line of %s begins at a corner" % control)
		for other: String in controls:
			if other == control:
				continue
			if _crosses(line, layout["places"][other]):
				problems.append("the line of %s crosses %s" % [control, other])
			if _crosses(line, layout["labels"][other]):
				problems.append("the line of %s crosses the label of %s" % [control, other])
			if other < control:
				continue
			if place.intersects(layout["places"][other]):
				problems.append("%s and %s overlap" % [control, other])
			if label.intersects(layout["labels"][other]):
				problems.append("the labels of %s and %s overlap" % [control, other])
			if _meet(line, layout["leaders"][other]):
				problems.append("the lines of %s and %s cross" % [control, other])
	return problems


## Without a place a control has no symbol on the drawing, so a new one fails here.
func test_every_control_has_one_place() -> void:
	var placed := Layout.PLACES.keys()
	placed.sort()
	var controls := Controls.CONTROLS.keys()
	controls.sort()
	check_equal(placed, controls, "the places, and the controls")


func test_nothing_overlaps_or_crosses_in_any_window() -> void:
	for width in _widths():
		check_equal(_problems(JoypadDrawing.layout_for(width)), PackedStringArray(), "%s wide" % width)


func test_nor_at_any_width_between() -> void:
	for width in range(300, 1300, 9):
		check_equal(_problems(JoypadDrawing.layout_for(width)), PackedStringArray(), "%s wide" % width)


## The check above is only worth something if it can say no.
func test_the_check_finds_what_is_wrong() -> void:
	var measure := JoypadDrawing.measure.bind(true)
	for case: Array in [
		["l3", {"at": Vector2(330, 480)}, "overlap"],
		["square", {"exit": 409.0}, "crosses cross"],
		["left_stick", {"exit": 300.0}, "cross"],
		["circle", {"at": Vector2(990, 340)}, "not on the pad"],
	]:
		var places := Layout.PLACES.duplicate(true)
		places[case[0]].merge(case[1], true)
		var problems := "; ".join(_problems(Layout.arrange(1070.0, measure, 10.0, places)))
		check(problems.contains(case[2]), "%s: %s" % [case, problems])


func test_the_words_stand_beside_it_only_where_they_fit() -> void:
	var has_words := WINDOWS.map(func(window: Vector2) -> bool:
		return Layout.has_words((window.x if window.x < 1100.0 else JoypadGuide.WIDTH) - FRAME - SCROLL_BAR))
	check_equal(has_words, [true, true, false, false, false], "by window")


## A word that is wider than its column would be cut off.
func test_the_words_fit_into_their_labels() -> void:
	for width in range(int(Layout.WORDS_LEAST_WIDTH), 1300, 50):
		var labels: Dictionary = JoypadDrawing.layout_for(width)["labels"]
		for control: String in labels:
			var label: Rect2 = labels[control]
			var needed := JoypadDrawing.measure(control, label.size.x, true)
			check(needed.x <= label.size.x + 0.01 and needed.y <= label.size.y + 0.01, "%s at %d: %s in %s" % [control, width, needed, label.size])


## The labels of a side share an edge and have the same gap between them.
func test_the_columns_are_even() -> void:
	for width in _widths():
		var labels: Dictionary = JoypadDrawing.layout_for(width)["labels"]
		for side: int in [Side.LEFT, Side.RIGHT]:
			var column := Layout.PLACES.keys().filter(func(control: String) -> bool: return Layout.PLACES[control]["side"] == side)
			var gaps := []
			for i in column.size():
				check(is_equal_approx(labels[column[i]].position.x, labels[column[0]].position.x)
						and is_equal_approx(labels[column[i]].size.x, labels[column[0]].size.x), "%s stands in its column" % column[i])
				if i > 0:
					gaps.append(labels[column[i]].position.y - labels[column[i - 1]].end.y)
			check(gaps.min() > 0.0 and gaps.max() - gaps.min() < 0.01, "gaps at %s: %s" % [width, gaps])


## A pad is the same on both sides, and so are the places.
func test_the_two_halves_mirror_each_other() -> void:
	for pair: Array in [["l1", "r1"], ["l2", "r2"], ["l3", "r3"], ["left_stick", "right_stick"], ["select", "start"]]:
		var left: Vector2 = Layout.PLACES[pair[0]]["at"]
		var right: Vector2 = Layout.PLACES[pair[1]]["at"]
		check_equal(Vector2(Layout.PAD.x - left.x, left.y), right, "%s and %s" % pair)


## One entry is all it takes, also for what is not a button.
func test_there_is_room_for_the_tilt_of_the_whole_pad() -> void:
	var places := Layout.PLACES.duplicate()
	places["tilt"] = TILT
	for width in _widths():
		var has_words := Layout.has_words(width)
		var measure := func(control: String, column: float) -> Vector2:
			return JoypadDrawing.measure("left_stick" if control == "tilt" else control, column, has_words)
		var layout := Layout.arrange(width, measure, JoypadDrawing.joint(has_words), places)
		check(layout["places"].has("tilt"), "it is there")
		check_equal(_problems(layout), PackedStringArray(), "%s wide" % width)


func test_the_drawing_puts_its_symbols_where_the_layout_says() -> void:
	for width in _widths():
		var drawing := JoypadDrawing.new()
		var said := []
		drawing.arranged.connect(func(has_words: bool) -> void: said.append(has_words))
		drawing.size = Vector2(width, 10)
		drawing._arrange()
		var layout := JoypadDrawing.layout_for(width)
		check_equal(drawing._icons.keys(), Controls.CONTROLS.keys(), "a symbol for each")
		check_equal(drawing.custom_minimum_size.y, layout["size"].y, "as high as it needs")
		check_equal(said, [Layout.has_words(width)], "and it says whether the words are there")
		for control: String in drawing._icons:
			var icon: Control = drawing._icons[control]
			var place: Rect2 = layout["places"][control]
			check(icon.get_rect().get_center().is_equal_approx(place.get_center()), "%s is in its place" % control)
			check(icon.get_rect().grow(0.01).encloses(place) and icon._zoom() * Controls.SIDE >= place.size.x - 0.01, "%s fills it" % control)
		drawing.free()


func test_the_numbers_are_those_of_the_rows() -> void:
	var numbers := Controls.CONTROLS.keys().map(Controls.number)
	check_equal(numbers, range(1, Controls.CONTROLS.size() + 1), "each has its own, in the order of the list")
	var guide := JoypadGuide.new()
	for i in guide._rows.get_child_count():
		var row := guide._rows.get_child(i)
		check_equal(row.get_child(0).text, str(i + 1), "the number of the row")
		check_equal(row.get_child(1), guide._icons[Controls.CONTROLS.keys()[i]], "and its symbol")
	for has_words: bool in [true, false]:
		guide._drawing.arranged.emit(has_words)
		check_equal(guide._rows.visible, not has_words, "the list is there when the words are not beside the drawing")
		check_equal(guide._drawing.get_index() > guide._poses.get_index(), has_words, "whose poses move the robot stands above the words")
	guide.free()

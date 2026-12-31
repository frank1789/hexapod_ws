extends "res://test/suite.gd"

const Controls := preload("res://joypad_controls.gd")
const JoypadDrawing := preload("res://joypad_drawing.gd")
const JoypadGuide := preload("res://joypad_guide.gd")
const JoypadIcon := preload("res://joypad_icon.gd")
const Labels := preload("res://labels.gd")
const Layout := preload("res://joypad_layout.gd")

const Side := Layout.Side
## Of the windows the guide has to be readable in, and what the panel and its scroll bar take of it.
const WINDOWS: Array[Vector2] = [Vector2(1440, 900), Vector2(1100, 700), Vector2(800, 900), Vector2(375, 720), Vector2(720, 375)]
const FRAME := 22.0
const SCROLL_BAR := 8.0
const LEAST_BETWEEN_LINES := 1.0
## The tilt of the whole pad, which the design has room for.
const TILT := {"at": Vector2(400, 705), "width": 86.0, "side": Side.LEFT}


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


## Two lines that run on top of each other never intersect for the engine, so nearness counts too.
func _meet(one: PackedVector2Array, other: PackedVector2Array) -> bool:
	for i in one.size() - 1:
		for j in other.size() - 1:
			if Geometry2D.segment_intersects_segment(one[i], one[i + 1], other[j], other[j + 1]) != null:
				return true
			for ends: Array in [[one[i], other, j], [one[i + 1], other, j], [other[j], one, i], [other[j + 1], one, i]]:
				var line: PackedVector2Array = ends[1]
				var near := Geometry2D.get_closest_point_to_segment(ends[0], line[ends[2]], line[ends[2] + 1])
				if near.distance_to(ends[0]) < LEAST_BETWEEN_LINES:
					return true
	return false


## What is wrong with a layout; empty when nothing is.
func _problems(layout: Dictionary) -> PackedStringArray:
	var problems := PackedStringArray()
	var whole := Rect2(Vector2.ZERO, layout["size"]).grow(0.01)
	var controls: Array = layout["places"].keys()
	var berth: float = Layout.BERTH * layout["pad"].size.x / Layout.PAD.x - 0.01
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
			elif _crosses(line, layout["places"][other].grow(berth)):
				problems.append("the line of %s passes close by %s" % [control, other])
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
		["square", {"exit": 419.0}, "crosses cross"],
		["square", {"exit": 460.0}, "passes close by cross"],
		["left_stick", {"exit": 300.0}, "cross"],
		["circle", {"at": Vector2(990, 340)}, "not on the pad"],
	]:
		var places := Layout.PLACES.duplicate(true)
		places[case[0]].merge(case[1], true)
		var problems := "; ".join(_problems(Layout.arrange(1070.0, measure, 10.0, places)))
		check(problems.contains(case[2]), "%s: %s" % [case, problems])


func test_lines_on_top_of_each_other_meet() -> void:
	var line := PackedVector2Array([Vector2(0, 10), Vector2(50, 10)])
	for case: Array in [
		[Vector2(20, 10), Vector2(90, 10), true], [Vector2(10, 10), Vector2(20, 10), true], [Vector2(-9, 10), Vector2(90, 10), true],
		[Vector2(20, 0), Vector2(20, 90), true], [Vector2(20, 14), Vector2(90, 14), false], [Vector2(60, 10), Vector2(90, 10), false],
	]:
		check_equal(_meet(line, PackedVector2Array([case[0], case[1]])), case[2], "%s" % [case])


## At one height they look like one line across the pad.
func test_the_lines_of_select_and_start_are_two() -> void:
	var apart := absf(Layout.PLACES["select"]["exit"] - Layout.PLACES["start"]["exit"])
	check(apart >= Layout.BERTH, "%s apart" % apart)


## The marks on the symbols, in every window: large enough to read, and inside what is drawn around them.
func test_the_marks_can_be_read() -> void:
	var font: Font = JoypadDrawing.VIEWER_THEME.get_font("font", "Heading")
	for width in _widths():
		var places: Dictionary = JoypadDrawing.layout_for(width)["places"]
		for control: String in places:
			var mark: String = Controls.CONTROLS[control].get("mark", "")
			if mark.is_empty():
				continue
			var shape: int = Controls.CONTROLS[control]["shape"]
			var extent := Controls.extent(shape)
			var zoom: float = places[control].size.x / extent.size.x
			var room: float = {
				Controls.Shape.STICK: 2 * JoypadIcon.CAP_RADIUS, Controls.Shape.STICK_PRESS: 2 * JoypadIcon.PRESS_RADIUS,
			}.get(shape, extent.size.x) * zoom
			var font_size := JoypadIcon.font_size_at(zoom)
			var needed := font.get_string_size(mark, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x
			check(font_size >= 10 and needed <= room, "%s at %s: %d high, %s wide in %s" % [mark, width, font_size, needed, room])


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
			var needed := JoypadDrawing._size_of(Labels.JOYPAD_CONTROLS[control], label.size.x)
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


## Whoever goes round the drawing clockwise from the top left counts up.
func test_the_numbers_go_round_the_pad() -> void:
	for width in _widths():
		var layout := JoypadDrawing.layout_for(width)
		var labels: Dictionary = layout["labels"]
		var order := Layout.in_order()
		for i in order.size() - 1:
			var here: Vector2 = labels[order[i]].get_center()
			var next: Vector2 = labels[order[i + 1]].get_center()
			var side: int = Layout.PLACES[order[i]]["side"]
			var next_side: int = Layout.PLACES[order[i + 1]]["side"]
			var is_onwards: bool = next_side == [Side.LEFT, Side.BELOW, Side.RIGHT, Side.LEFT][side]
			if side == next_side:
				is_onwards = {
					Side.ABOVE: next.x > here.x, Side.RIGHT: next.y > here.y, Side.BELOW: next.x < here.x, Side.LEFT: next.y < here.y,
				}[side]
			check(is_onwards, "%s after %s at %s" % [order[i + 1], order[i], width])
	check_equal(Layout.PLACES[Layout.in_order()[0]]["side"], Side.ABOVE, "from the top")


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
	var order := Layout.in_order()
	check_equal(order.map(Layout.number), range(1, Controls.CONTROLS.size() + 1), "each has its own, in the order of the list")
	var guide := JoypadGuide.new()
	for i in guide._rows.get_child_count():
		var row := guide._rows.get_child(i)
		check_equal(row.get_child(0).text, str(i + 1), "the number of the row")
		check_equal(row.get_child(1), guide._icons[order[i]], "and its symbol")
	for has_words: bool in [true, false]:
		guide._drawing.arranged.emit(has_words)
		check_equal(guide._rows.visible, not has_words, "the list is there when the words are not beside the drawing")
		check_equal(guide._drawing.get_index() > guide._poses.get_index(), has_words, "whose poses move the robot stands above the words")
	guide.free()

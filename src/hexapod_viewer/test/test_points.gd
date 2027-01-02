extends "res://test/suite.gd"
## The points of the room: which files are read, what is said of them, and what the view does with them.
## Whether the picture looks like the room cannot be seen here, where nothing is drawn.

const Fixtures := preload("res://test/fixtures.gd")
const Labels := preload("res://labels.gd")
const PointsFile := preload("res://points_file.gd")
const PointsLayer := preload("res://points_layer.gd")
const PointsState := preload("res://points_state.gd")
const RobotView := preload("res://robot_view.gd")

const Problem := PointsFile.Problem
const TAG := "c44fca77"
const HOUR_MS := 3_600_000.0
## 2026-12-31T18:02:00Z, when the sheet of the fixture says it was recorded.
const RECORDED_MS := 1_798_740_120_000.0
const WHERE := ", not live. One viewpoint. They begin where the walk began: drag the view to find them. Where they are beside the robot is not measured: nothing aligns the two"


## As if it were connected: it writes down what it asks for, and is told the answers.
class ToldLayer:
	extends "res://points_layer.gd"

	var asked := []

	func _fetch(path: String, longest: int, _limit_s: float) -> void:
		_asked_for = path
		asked.append([path, longest])

	func hear(code: int, body: PackedByteArray, headers := PackedStringArray(), result := HTTPRequest.RESULT_SUCCESS) -> void:
		_on_answer(result, code, headers, body)


static func _file(changes := {}, size := -1) -> PackedByteArray:
	var bytes := Fixtures.bytes("points.pts")
	for at: int in changes:
		if typeof(changes[at]) == TYPE_FLOAT:
			bytes.encode_float(at, changes[at])
		else:
			bytes.encode_u32(at, changes[at])
	if size >= 0:
		bytes.resize(size)
	return bytes


static func _place(file: Dictionary, i: int) -> Vector3:
	var places: PackedByteArray = file["places"]
	var share := Vector3(places.decode_u16(i * 8), places.decode_u16(i * 8 + 2), places.decode_u16(i * 8 + 4)) / 65535.0
	return file["box"].position + file["box"].size * share


func test_the_fixture_is_read_as_the_tool_wrote_it() -> void:
	var file := PointsFile.read(_file())
	check_equal(file["problem"], Problem.NONE, "no problem")
	check_equal(file["count"], 5, "points")
	check_equal(file["is_made_up"], false, "measured")
	check_equal(file["gap"], 0.25, "gap")
	# As FIXTURE_PLACES and FIXTURE_COLOURS of test_points_from_camera.py have them.
	var places := [Vector3(-1, -0.5, 0.5), Vector3(1, 1.5, 3), Vector3(-0.6, -0.1, 1), Vector3(1, -0.5, 0.5), Vector3(-1, 1.5, 0.5)]
	var colours := [[255, 0, 0], [0, 255, 0], [0, 0, 255], [255, 255, 255], [10, 20, 30]]
	check_equal(file["places"].size(), 5 * 8, "four u16 a point")
	check_equal(file["colours"].size(), 5 * 4, "four u8 a point")
	for i in 5:
		check(_place(file, i).distance_to(places[i]) < 0.0001, "place %d: %s" % [i, _place(file, i)])
		check_equal(file["places"].decode_u16(i * 8 + 6), 65535, "the fourth number of place %d" % i)
		check_equal(Array(file["colours"].slice(i * 4, i * 4 + 4)), colours[i] + [255], "colour %d" % i)


func test_what_is_no_file_of_points_is_refused_and_told_apart() -> void:
	for case: Array in [
		[PackedByteArray(), Problem.NOT_POINTS, "nothing"],
		["<html>".to_utf8_buffer(), Problem.NOT_POINTS, "a page"],
		[_file({}, 63), Problem.NOT_POINTS, "half a header"],
		[_file({0: 0x32535450}), Problem.NOT_POINTS, "PTS2"],
		[_file({4: 65}), Problem.NOT_POINTS, "another header"],
		[_file({12: 2}), Problem.NOT_POINTS, "neither measured nor made up"],
		[_file({8: 0}, 64), Problem.EMPTY, "no point"],
		[_file({}, 108), Problem.CUT_SHORT, "a byte short"],
		[_file({}, 110), Problem.CUT_SHORT, "a byte too many"],
		[_file({8: 6}), Problem.CUT_SHORT, "one point fewer than it says"],
		[_file({8: 1_000_001}), Problem.TOO_MANY, "too many"],
		[_file({8: 0xFFFFFFFF}), Problem.TOO_MANY, "far too many"],
		[_file({28: -1.0}), Problem.BAD_VALUES, "a size below zero"],
		[_file({36: -1.0}), Problem.BAD_VALUES, "the last size below zero"],
		[_file({40: -1.0}), Problem.BAD_VALUES, "a gap below zero"],
	]:
		check_equal(PointsFile.read(case[0])["problem"], case[1], case[2])
	for at in range(16, 41, 4):
		for value: float in [NAN, INF, -INF]:
			check_equal(PointsFile.read(_file({at: value}))["problem"], Problem.BAD_VALUES, "%s at %d" % [value, at])
	check_equal(PointsFile.read(_file({16: -4.0, 28: 0.0}))["problem"], Problem.NONE, "a flat cloud, left of the lens")


func test_as_many_points_as_the_limit_are_read() -> void:
	var file := PointsFile.read(_file({8: PointsFile.MOST_POINTS}, PointsFile.LONGEST))
	check_equal(file["problem"], Problem.NONE, "read")
	check_equal(file["places"].size(), PointsFile.MOST_POINTS * 8, "all of them")


static func _shown(clock_ms := RECORDED_MS + 3 * HOUR_MS, sheet := Fixtures.text("points.json"), tag := TAG, changes := {}) -> String:
	var state := PointsState.new()
	state.clock_ms = clock_ms
	state.ask()
	state.take_sheet(true, 200, sheet)
	state.take_points(PointsFile.read(_file(changes)), tag)
	return state.words()


func test_the_line_says_when_it_was_and_what_it_is_not() -> void:
	check_equal(_shown(), "5, recorded 2026-12-31 18:02 UTC, 3 h ago" + WHERE, "shown")
	check_equal(_shown(RECORDED_MS, Fixtures.text("points.json"), TAG, {12: 1}),
			"5, most of them made up between the measured ones, recorded 2026-12-31 18:02 UTC, 0 min ago" + WHERE, "made up")
	for case: Array in [[59_000.0, "0 min ago"], [119 * 60_000.0, "119 min ago"], [2 * HOUR_MS, "2 h ago"],
			[47.9 * HOUR_MS, "47 h ago"], [48 * HOUR_MS, "2 days ago"], [-1000.0, "age n/a"], [NAN, "age n/a"]]:
		check_equal(_shown(RECORDED_MS + case[0]), "5, recorded 2026-12-31 18:02 UTC, %s%s" % [case[1], WHERE], "%s ms later" % case[0])


## Never the age of other points, and none that was made out of a slip.
func test_without_a_date_that_belongs_to_them_there_is_none() -> void:
	var unknown := "5, recorded n/a" + WHERE
	check_equal(_shown(RECORDED_MS, Fixtures.text("points.json"), "00000000"), unknown, "the sheet of other points")
	check_equal(_shown(RECORDED_MS, Fixtures.text("points.json"), ""), unknown, "no checksum came with the points")
	for sheet: String in ["", "{", "[]", "{}", '{"crc32":"","recorded_utc":"2026-12-31T18:02:00Z"}', '{"crc32":"c44fca77"}',
			'{"crc32":"c44fca77","recorded_utc":17}']:
		check_equal(_shown(RECORDED_MS, sheet), unknown, sheet)
		check_equal(_shown(RECORDED_MS, sheet, ""), unknown, "%s, and no checksum" % sheet)
	for date: String in ["", "yesterday", "2026-12-31 18:02:00Z", "2026-12-31T18:02:00", "2026-12-31T18:02:00+", "2026-02-31T18:02:00Z",
			"2026-13-01T18:02:00Z", "2026-12-31T25:02:00Z", "xxxx-xx-xxTxx:xx:xxZ"]:
		check_equal(_shown(RECORDED_MS, JSON.stringify({"crc32": TAG, "recorded_utc": date})), unknown, date)


func test_why_there_are_none_is_said() -> void:
	var state := PointsState.new()
	check_equal(state.words(), "off", "at first")
	state.ask()
	check_equal(state.words(), "asking the gateway", "asked")
	check(state.is_busy() and state.is_wanted() and not state.is_shown(), "busy")
	check(state.take_sheet(true, 404, "no such file"), "without a sheet there may be points")
	check_equal(state.words(), "fetching them", "on their way")
	check(state.take_refusal(true, 404), "there are none")
	check_equal(state.words(), "n/a, this gateway has none", "no file")
	check(not state.is_wanted(), "the switch goes back")
	for case: Array in [[false, 0, "n/a, the gateway did not answer, or not to the end"], [true, 503, "n/a, the gateway answered 503"],
			[true, 403, "n/a, the gateway does not know itself by this name: use its IP address, or add the name to HEXAPOD_GATEWAY_HOSTS"]]:
		state.ask()
		check(not state.take_sheet(case[0], case[1], ""), "nothing more is asked")
		check_equal(state.words(), case[2], "the sheet")
		check(state.take_refusal(case[0], case[1]), "refused")
		check_equal(state.words(), case[2], "the points")
	check(state.take_refusal(false, 200, true), "too long")
	check_equal(state.words(), "n/a, the file is longer than 1000000 points", "too long")
	check(not state.take_refusal(true, 200), "nothing is wrong")


func test_every_problem_of_a_file_has_its_words() -> void:
	var said := []
	for problem: String in Problem:
		if problem == "NONE":
			continue
		var state := PointsState.new()
		state.ask()
		check(not state.take_points({"problem": Problem[problem], "count": 7}, TAG), problem)
		check(state.words().begins_with("n/a, ") and not state.words().contains("%"), state.words())
		check(not said.has(state.words()), "%s says the same as another" % problem)
		said.append(state.words())
	check_equal(said.size(), Labels.POINTS_PROBLEMS.size(), "words nobody says")


static func _headers() -> PackedStringArray:
	return PackedStringArray(["Content-Type: application/octet-stream", 'ETag: "%s"' % TAG])


static func _fetched() -> ToldLayer:
	var layer := ToldLayer.new()
	layer.refresh(RECORDED_MS + 3 * HOUR_MS)
	layer.switch(true)
	layer.hear(200, Fixtures.bytes("points.json"))
	layer.hear(200, _file(), _headers())
	return layer


func test_nothing_is_fetched_before_the_switch_is_pressed() -> void:
	var layer := ToldLayer.new()
	layer.come_from("ws://robot:8090/ws")
	layer.refresh(RECORDED_MS)
	check_equal(layer.asked, [], "a phone pays for what it asks for")
	layer.switch(true)
	check_equal(layer.asked, [["/points.json", 65536]], "the small one first")
	layer.hear(200, Fixtures.bytes("points.json"))
	check_equal(layer.asked.back(), ["/points.pts", 9_000_064], "then the points, and no more than the limit")
	check(not layer._cloud.visible, "nothing yet")
	layer.hear(200, _file(), _headers())
	check(layer._cloud.visible and layer._mesh.is_valid(), "there they are")
	check_equal(layer._material.get_shader_parameter("gap"), 0.25, "as wide as the file says")
	check_equal(layer._cloud.transform, Transform3D.IDENTITY, "where the file says: nobody measured another place")
	layer.free()


func test_the_engine_has_all_the_points() -> void:
	var layer := _fetched()
	check_equal(RenderingServer.mesh_get_surface_count(layer._mesh), 1, "one surface")
	check(layer.state.words().begins_with("5, recorded 2026-12-31 18:02 UTC, 3 h ago"), layer.state.words())
	layer.free()


func test_the_same_points_are_not_fetched_twice_and_others_are() -> void:
	var layer := _fetched()
	layer.switch(false)
	check_equal(layer.state.words(), "5, switched off", "off")
	check(not layer._cloud.visible and layer._mesh.is_valid(), "kept for the next time")
	layer.asked.clear()
	layer.switch(true)
	check(not layer._cloud.visible, "not before the gateway said that they are still the ones")
	layer.hear(200, Fixtures.bytes("points.json"))
	check_equal(layer.asked, [["/points.json", 65536]], "the sheet was enough")
	check(layer._cloud.visible, "shown")
	layer.switch(false)
	layer.switch(true)
	layer.asked.clear()
	layer.hear(404, PackedByteArray())
	check_equal(layer.asked, [["/points.pts", 9_000_064]], "no sheet any more: the old one does not vouch for them")
	layer.switch(false)
	layer.switch(true)
	layer.hear(200, '{"crc32":"11111111"}'.to_utf8_buffer())
	check_equal(layer.asked.back()[0], "/points.pts", "another recording")
	layer.hear(200, "<html>".to_utf8_buffer(), _headers())
	check_equal(layer.state.words(), "n/a, what came is no file of points this viewer reads", "broken")
	check(not layer._cloud.visible and not layer._mesh.is_valid(), "the old ones are not shown in their place")
	layer.switch(false)
	check_equal(layer.state.words(), "off", "nothing is here any more")
	layer.free()


func test_what_comes_after_it_was_switched_off_is_not_taken() -> void:
	var layer := ToldLayer.new()
	layer.switch(true)
	layer.switch(false)
	layer.hear(200, Fixtures.bytes("points.json"))
	check_equal(layer.asked.size(), 1, "the points are not fetched")
	layer.switch(true)
	layer.hear(200, Fixtures.bytes("points.json"))
	layer.switch(false)
	layer.hear(200, _file(), _headers())
	check(not layer._cloud.visible and not layer._mesh.is_valid(), "nor taken")
	check_equal(layer.state.words(), "off", "off")
	layer.free()


func test_another_gateway_has_another_room() -> void:
	var layer := _fetched()
	layer.come_from("ws://other:8090/ws")
	check(not layer._cloud.visible and not layer._mesh.is_valid(), "gone")
	check_equal(layer.state.words(), "off", "as at first")
	check(not layer.state.is_wanted(), "the switch too")
	layer.switch(true)
	layer.hear(200, Fixtures.bytes("points.json"))
	check_equal(layer.asked.back()[0], "/points.pts", "the same sheet does not bring them back")
	layer.free()


func test_a_failure_of_the_network_is_said() -> void:
	var layer := ToldLayer.new()
	for result: int in [HTTPRequest.RESULT_CANT_CONNECT, HTTPRequest.RESULT_TIMEOUT, HTTPRequest.RESULT_CONNECTION_ERROR]:
		layer.switch(true)
		layer.hear(200, Fixtures.bytes("points.json"))
		layer.hear(200, _file({}, 70), _headers(), result)
		check_equal(layer.state.words(), "n/a, the gateway did not answer, or not to the end", "result %d" % result)
	layer.switch(true)
	layer.hear(404, PackedByteArray())
	layer.hear(200, PackedByteArray(), _headers(), HTTPRequest.RESULT_BODY_SIZE_LIMIT_EXCEEDED)
	check_equal(layer.state.words(), "n/a, the file is longer than 1000000 points", "the limit")
	layer.free()


## The engine unpacks a whole chunk in one picture, and STOP waits for it.
func test_little_is_unpacked_at_once() -> void:
	var layer := PointsLayer.new()
	check(layer._request.download_chunk_size <= 256 * 1024, "%d bytes at once" % layer._request.download_chunk_size)
	check(ceili(float(PointsFile.LONGEST) / layer._request.download_chunk_size) <= 60, "and yet all of them within a second")
	layer.free()


func test_the_checksum_is_found_however_the_header_is_written() -> void:
	for header: String in ['ETag: "c44fca77"', 'etag:"c44fca77"', 'etag: W/"c44fca77"']:
		check_equal(PointsLayer._tag_of(PackedStringArray(["Vary: Accept-Encoding", header])), TAG, header)
	check_equal(PointsLayer._tag_of(PackedStringArray(["X-ETag-Not: 1"])), "", "none")


func test_the_view_has_a_switch_and_a_line_for_them() -> void:
	var view := RobotView.new()
	var layer := ToldLayer.new()
	view.take_points(layer)
	check_equal(view._note.text, "%s\npoints: off" % Labels.ROBOT_NOTE, "off")
	check_equal(view._camera.far, 10.0, "the robot is all there is")
	view.take_studio_light(0.0)
	check_equal(view._walls_box.scale, Vector3.ONE, "the walls of the plain light")
	view._points_switch.button_pressed = true
	check(view._note.text.contains("points: asking the gateway"), view._note.text)
	check(view._points_switch.button_pressed and not view._points_switch.disabled, "can be let go while it loads")
	check(view._model.visible and view._viewport.msaa_3d == Viewport.MSAA_4X, "the robot stays as it is")
	layer.hear(200, Fixtures.bytes("points.json"))
	layer.hear(200, _file(), _headers())
	check(view._note.text.contains("points: 5, recorded"), view._note.text)
	check_equal(view._camera.far, 100.0, "to the end of the room")
	var wall := view._walls_box.scale.x * RobotView.WALLS_M / 2.0
	# 6 m ahead are 8.1 m to the corner of what the camera sees, and the robot walks.
	check(wall > 15.0 and wall * sqrt(3.0) < 100.0, "the walls stand around the room, and are seen: %s" % wall)
	check_equal(view.shown_points()["drawn"], true, "for a test")
	view._points_switch.button_pressed = false
	check(view._note.text.contains("points: 5, switched off"), view._note.text)
	check_equal(view._camera.far, 10.0, "as before")
	check_equal(view._walls_box.scale, Vector3.ONE, "the walls too")
	view._points_switch.button_pressed = true
	layer.hear(403, PackedByteArray())
	check(not view._points_switch.button_pressed, "what failed can be asked for again with one press")
	view.free()


## A click must not take the keyboard from STOP.
func test_the_switch_leaves_the_space_bar_alone() -> void:
	var view := RobotView.new()
	view.take_points(ToldLayer.new())
	check_equal(view._points_switch.focus_mode, Control.FOCUS_NONE, "no focus")
	view.free()


func test_the_age_goes_on_by_itself() -> void:
	var layer := _fetched()
	var told := [0]
	layer.changed.connect(func() -> void: told[0] += 1)
	layer.refresh(RECORDED_MS + 3.5 * HOUR_MS)
	check_equal(told[0], 0, "the words are the same")
	layer.refresh(RECORDED_MS + 4 * HOUR_MS)
	check_equal(told[0], 1, "an hour later")
	check(layer.state.words().contains("4 h ago"), layer.state.words())
	layer.free()


func test_every_export_has_them_the_web_page_too() -> void:
	var presets := ConfigFile.new()
	check_equal(presets.load("res://export_presets.cfg"), OK, "export_presets.cfg")
	for preset in ["preset.0", "preset.1", "preset.2"]:
		for filter: String in presets.get_value(preset, "exclude_filter").split(","):
			for file in ["points_file.gd", "points_state.gd", "points_layer.gd", "points.gdshader"]:
				check(not file.match(filter), "%s leaves out %s" % [presets.get_value(preset, "platform"), file])

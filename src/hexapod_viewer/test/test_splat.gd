extends "res://test/suite.gd"
## The Gaussian splat of the programs: what is said of it, which files are read, and that the web viewer has none of it.
## Whether it is drawn cannot be seen here: without a window the plugin has nothing to draw with.

const Labels := preload("res://labels.gd")
const Main := preload("res://main.gd")
const RobotView := preload("res://robot_view.gd")
const SplatFile := preload("res://splat_file.gd")
const SplatLayer := preload("res://splat_layer.gd")
const SplatState := preload("res://splat_state.gd")

const PATH := "user://test_splat.ply"
const PROPERTIES := ["x", "y", "z", "f_dc_0", "f_dc_1", "f_dc_2", "opacity", "scale_0", "scale_1", "scale_2",
		"rot_0", "rot_1", "rot_2", "rot_3"]
const PLACES: Array[Vector3] = [Vector3(1, 2, 3), Vector3(4, 2, 3), Vector3(1, 8, 6)]
const Problem := SplatState.Problem


## As if the window could draw splats.
class DrawingLayer:
	extends "res://splat_layer.gd"

	func _backend_of(_node: Node3D) -> String:
		return BACKEND


## Three made-up Gaussians, unless the header is to say something else.
static func _write(places: Array = PLACES, claimed := -1, properties: Array = PROPERTIES, format := "binary_little_endian",
		more := "") -> void:
	var file := FileAccess.open(PATH, FileAccess.WRITE)
	file.store_string("ply\nformat %s 1.0\nelement vertex %d\n" % [format, places.size() if claimed < 0 else claimed])
	for name: String in properties:
		file.store_string("property float %s\n" % name)
	file.store_string(more + "end_header\n")
	for place: Vector3 in places:
		for value: float in [place.x, place.y, place.z, 1.0, 0.0, 0.0, 2.0, -3.0, -3.0, -3.0, 1.0, 0.0, 0.0, 0.0]:
			file.store_float(value)


static func _write_bytes(bytes: PackedByteArray) -> void:
	FileAccess.open(PATH, FileAccess.WRITE).store_buffer(bytes)


func test_the_line_says_what_is_shown_or_why_nothing_is() -> void:
	var state := SplatState.new()
	check_equal(state.words(), Labels.SPLAT_NOT_ASKED, "at first")
	check(not state.ask("", "forward_plus", true), "no file is read")
	check_equal(state.words(), "none, no file was given: start with -- --splat=<file.ply>", "no file")
	check(state.ask("/home/me/room.ply", "forward_plus", true), "a file is read")
	check(state.take_beginning(Problem.NONE, 3), "to its end")
	check_equal(state.words(), "reading room.ply, 3 Gaussians. A large file takes minutes", "reading")
	check(state.is_reading() and not state.can_be_switched() and not state.is_shown(), "nothing to switch yet")
	state.take_whole(Problem.NONE, 3)
	check_equal(state.words(), "room.ply, 3 Gaussians; where it is beside the robot is not measured: nothing aligns the two", "shown")
	check(state.can_be_switched() and state.is_shown(), "shown")
	state.is_on = false
	check_equal(state.words(), "room.ply, 3 Gaussians, switched off", "off")
	check(state.can_be_switched() and not state.is_shown(), "off, and can be switched on")
	state.take_no_backend()
	check_equal(state.words(), "none, room.ply: the plugin that draws splats does not start here", "no backend")
	check(not state.can_be_switched(), "nothing to switch")
	state.ask("C:\\splats\\yard.ply", "forward_plus", true)
	state.take_beginning(Problem.NOT_FOUND, 0)
	check_equal(state.words(), "none, yard.ply: there is no such file. Give the whole path", "a path of Windows")


func test_every_problem_of_a_file_has_its_words() -> void:
	var said := []
	for problem: String in Problem:
		if problem == "NONE":
			continue
		for is_late: bool in [false, true]:
			var state := SplatState.new()
			state.ask("room.ply", "forward_plus", true)
			if is_late:
				state.take_beginning(Problem.NONE, 3)
				state.take_whole(Problem[problem], 7)
			else:
				check(not state.take_beginning(Problem[problem], 7), "%s: the rest is not read" % problem)
			check(state.words().begins_with("none, room.ply: ") and not state.words().contains("%"), state.words())
			check(not state.is_shown() and not state.is_reading(), problem)
			if not is_late:
				check(not said.has(state.words()), "%s says the same as another" % problem)
				said.append(state.words())
	check_equal(said.size(), Labels.SPLAT_PROBLEMS.size(), "words nobody says")


func test_a_window_that_cannot_draw_splats_says_so_and_reads_nothing() -> void:
	_write()
	for case: Array in [["gl_compatibility", true, "drawn with gl_compatibility, and a splat needs forward_plus"],
			["mobile", true, "drawn with mobile"], ["forward_plus", false, "needs a graphics card of its own"]]:
		var layer := SplatLayer.new()
		layer.open_with(PATH, case[0], case[1])
		check(layer._thread == null, "%s: the file is not read" % case[0])
		check(layer.state.words().contains(case[2]), layer.state.words())
		check(not layer.state.is_shown() and layer.compositor == null, "nothing is shown")
		layer.free()


func test_a_missing_or_broken_file_is_told_apart() -> void:
	DirAccess.remove_absolute(PATH)
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_FOUND, "missing")
	check_equal(SplatFile.look_at("user://")["problem"], Problem.NOT_FOUND, "a directory")
	_write_bytes([])
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "nothing in it")
	_write_bytes("a picture, or a letter".to_utf8_buffer())
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "another kind of file")
	_write_bytes("ply".to_utf8_buffer())
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "a header without an end")
	_write(PLACES, -1, PROPERTIES, "ascii")
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "written as text")
	for name in SplatFile.NEEDED:
		_write(PLACES, -1, PROPERTIES.filter(func(other: String) -> bool: return other != name))
		check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "a cloud of points without %s" % name)
	_write(PLACES, 0)
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.EMPTY, "no Gaussian")
	_write(PLACES, 4)
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NONE, "a few bytes short: only the whole file says so")
	check_equal(SplatFile.read(PATH)["problem"], Problem.CUT_SHORT, "and it does")
	# 100 is fewer than the file has bytes, 1000 is more.
	for claimed: int in [100, 1000]:
		_write(PLACES, claimed)
		check_equal(SplatFile.look_at(PATH)["problem"], Problem.CUT_SHORT, "no room is made for %d that are not there" % claimed)
	# Twice the largest number is -2.
	for claimed: int in [9223372036854775807, -5]:
		_write(PLACES, -1, PROPERTIES, "binary_little_endian", "element face %d\nproperty short a\n" % claimed)
		check_equal(SplatFile.look_at(PATH)["problem"], Problem.CUT_SHORT, "%d of something else" % claimed)
	_write()
	_write_bytes(" ".to_utf8_buffer() + FileAccess.get_file_as_bytes(PATH))
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.NOT_A_SPLAT, "the plugin would read a first line of any length")
	_write(PLACES, SplatState.MOST_GAUSSIANS)
	check_equal(SplatFile.look_at(PATH)["problem"], Problem.CUT_SHORT, "the most that is read")
	for claimed: int in [SplatState.MOST_GAUSSIANS + 1, 9223372036854775807]:
		_write(PLACES, claimed)
		var answer := SplatFile.look_at(PATH)
		check_equal([answer["problem"], answer["count"]], [Problem.TOO_MANY, claimed], "too many")
	_write([Vector3(1, 2, 3), Vector3(1, NAN, 3)])
	check_equal(SplatFile.read(PATH)["problem"], Problem.BAD_PLACES, "a place that is no number")
	DirAccess.remove_absolute(PATH)


## Through the real decoder, in its thread, up to where the plugin would draw.
func test_a_broken_file_ends_in_words_and_not_in_a_crash() -> void:
	for case: Array in [[4, "ends before its last"], [1000, "ends before its last"], [0, "no Gaussian"]]:
		_write(PLACES, case[0])
		var layer := DrawingLayer.new()
		layer.open_with(PATH, "forward_plus", true)
		layer.finish()
		check(layer.state.words().contains(case[1]), layer.state.words())
		check(layer.compositor == null and layer.get_child_count() == 0, "nothing to draw")
		layer.free()
	DirAccess.remove_absolute(PATH)


func test_a_splat_stands_where_its_file_says() -> void:
	_write()
	check_equal(SplatFile.look_at(PATH), {"problem": Problem.NONE, "count": 3}, "the beginning")
	var layer := DrawingLayer.new()
	layer.open_with(PATH, "forward_plus", true)
	check(layer.state.is_reading(), "in a thread")
	layer.finish()
	check(layer.state.words().begins_with("test_splat.ply, 3 Gaussians"), layer.state.words())
	check(layer.compositor != null and layer.compositor.compositor_effects.size() == 1, "what draws it")
	var node: Node3D = layer.get_child(0)
	check_equal(node.gaussian.point_count, 3, "Gaussians")
	# In its tree the plugin may turn it once more, which it must not.
	(Engine.get_main_loop() as SceneTree).root.add_child(layer)
	for i in PLACES.size():
		var at: Vector3 = node.global_transform * node.gaussian.xyz[i]
		# y is down in the file and up here.
		check(at.is_equal_approx(Vector3(-PLACES[i].x, -PLACES[i].y, PLACES[i].z)), "place %d: %s" % [i, at])
	check(node.scale.is_equal_approx(Vector3.ONE), "the scale of the file: %s" % node.scale)
	layer.free()
	DirAccess.remove_absolute(PATH)


## Here there is no window, so this is the real answer of the plugin.
func test_a_plugin_that_does_not_start_is_said() -> void:
	_write()
	var layer := SplatLayer.new()
	layer.open_with(PATH, "forward_plus", true)
	layer.finish()
	check_equal(layer.state.words(), "none, test_splat.ply: the plugin that draws splats does not start here", "words")
	check(layer.compositor == null and layer.get_child_count() == 0, "nothing is left of it")
	layer.free()
	DirAccess.remove_absolute(PATH)


func test_the_view_has_a_switch_and_a_line_for_it() -> void:
	_write()
	var view := RobotView.new()
	var layer := DrawingLayer.new()
	view.take_splat(layer)
	layer.open_with("", "forward_plus", true)
	check_equal(view._note.text, "%s\nsplat: %s" % [Labels.ROBOT_NOTE, Labels.SPLAT_NOT_ASKED], "no file")
	check(view._splat_switch.disabled and not view._splat_switch.button_pressed, "nothing to switch")
	_check_camera(view, false, "no file")
	layer.open_with(PATH, "forward_plus", true)
	check(view._note.text.contains("reading test_splat.ply"), view._note.text)
	_check_camera(view, false, "reading")
	layer.finish()
	check(view._note.text.contains("nothing aligns the two"), view._note.text)
	check(not view._splat_switch.disabled and view._splat_switch.button_pressed, "on")
	_check_camera(view, true, "shown")
	var now := Time.get_ticks_msec()
	check(layer.is_settling(now) and not layer.is_settling(now + layer.SETTLE_MS + 1), "drawn again until it is all there")
	view._splat_switch.button_pressed = false
	check(view._note.text.contains("switched off"), view._note.text)
	check(not view._splat_switch.disabled and not layer.is_settling(now), "off")
	_check_camera(view, false, "off")
	view._splat_switch.button_pressed = true
	_check_camera(view, true, "on again")
	view.free()
	DirAccess.remove_absolute(PATH)


## Without a splat the robot is drawn as it always was. With one MSAA is off, or it would not be seen.
func _check_camera(view: RobotView, has_splat: bool, when: String) -> void:
	check_equal(view._camera.compositor != null, has_splat, "%s: the camera draws it" % when)
	check_equal(view._camera.far, 100.0 if has_splat else 10.0, "%s: how far it sees" % when)
	check_equal(view._viewport.msaa_3d, Viewport.MSAA_DISABLED if has_splat else Viewport.MSAA_4X, "%s: MSAA" % when)


func test_the_file_is_named_on_the_command_line() -> void:
	check_equal(Main._arguments(PackedStringArray(["--splat=/a/room=1.ply", "--server=robot"])),
			{"splat": "/a/room=1.ply", "server": "robot"}, "as the address is")
	check_equal(Main._arguments(PackedStringArray(["--splat", "room.ply"])), {}, "without = nothing was given")


## Godot asks for the setting with the name of the platform behind it first.
func test_the_browser_keeps_its_renderer() -> void:
	var project := ConfigFile.new()
	check_equal(project.load("res://project.godot"), OK, "project.godot")
	check_equal(project.get_value("rendering", "renderer/rendering_method"), "forward_plus", "the programs")
	check_equal(project.get_value("rendering", "renderer/rendering_method.web"), "gl_compatibility", "the web viewer")


func test_the_web_viewer_has_neither_the_plugin_nor_its_scripts() -> void:
	var presets := ConfigFile.new()
	check_equal(presets.load("res://export_presets.cfg"), OK, "export_presets.cfg")
	var files := _files("res://")
	check(files.has("addons/gdgs/plugin.cfg") and files.has("splat_layer.gd"), "the project has them")
	var platforms := []
	for preset in ["preset.0", "preset.1", "preset.2"]:
		var platform: String = presets.get_value(preset, "platform")
		platforms.append(platform)
		var left_out: PackedStringArray = presets.get_value(preset, "exclude_filter").split(",")
		var is_web := platform == "Web"
		for file in files:
			# Notes of the editor, which no export takes along.
			if file.get_extension() in ["uid", "import"]:
				continue
			if file.begins_with("addons/") or file.begins_with("splat_") or file.ends_with(".gdshader"):
				check_equal(_matches(file, left_out), is_web, "%s leaves out %s" % [platform, file])
			elif is_web and file.get_extension() == "gd" and not _matches(file, left_out):
				var script := FileAccess.get_file_as_string("res://" + file)
				check(not script.contains("addons/") and not script.contains('preload("res://splat_'), "%s needs what the web has not" % file)
		# The licence has to go with every copy.
		check_equal(presets.get_value(preset, "include_filter"), "" if is_web else "addons/gdgs/LICENSE", "%s, the licence" % platform)
	check_equal(platforms, ["Web", "Linux", "Windows Desktop"], "platforms")


static func _matches(file: String, filters: PackedStringArray) -> bool:
	for filter in filters:
		if file.match(filter):
			return true
	return false


static func _files(directory: String) -> PackedStringArray:
	var found := PackedStringArray()
	for file in DirAccess.get_files_at(directory):
		found.append(directory.path_join(file).trim_prefix("res://"))
	for inner in DirAccess.get_directories_at(directory):
		if not inner.begins_with("."):
			found.append_array(_files(directory.path_join(inner)))
	return found


func test_the_web_viewer_says_nothing_of_splats() -> void:
	var view := RobotView.new()
	check_equal(view._note.text, Labels.ROBOT_NOTE, "no line")
	check_equal(view._buttons.get_child_count(), 2, "no switch beside follow and reset")
	view.free()

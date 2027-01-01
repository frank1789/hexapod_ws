extends "res://test/suite.gd"
## The robot has the pictures of its material, and light in which they can be seen.

const ImportScript := preload("res://model/reduce_on_import.gd")
const Labels := preload("res://labels.gd")
const Palette := preload("res://palette.gd")
const RobotView := preload("res://robot_view.gd")

const PICTURES := "res://model/Textures/Hexy_UV_principledshader_%s.png"
const SIDE := 2048


func test_every_mesh_wears_the_four_pictures() -> void:
	var view := RobotView.new()
	var meshes := view._viewport.find_children("*_geo", "MeshInstance3D", true, false)
	check_equal(meshes.size(), 25, "meshes")
	for mesh: MeshInstance3D in meshes:
		for surface in mesh.mesh.get_surface_count():
			var material: BaseMaterial3D = mesh.get_active_material(surface)
			for slot: Array in [[BaseMaterial3D.TEXTURE_ALBEDO, "BaseColor"], [BaseMaterial3D.TEXTURE_METALLIC, "Metallic"],
					[BaseMaterial3D.TEXTURE_ROUGHNESS, "Roughness"], [BaseMaterial3D.TEXTURE_NORMAL, "Normal"]]:
				var picture := material.get_texture(slot[0])
				check_equal(picture.resource_path if picture != null else "", PICTURES % slot[1], "%s of %s" % [slot[1], mesh.name])
			# Each picture is multiplied by one of these, and Maya leaves the last at 0.
			check_equal([material.albedo_color, material.metallic, material.roughness, material.normal_enabled, material.normal_scale],
					[Color.WHITE, 1.0, 1.0, true, 1.0], "strengths on %s" % mesh.name)
			var arrays := mesh.mesh.surface_get_arrays(surface)
			for kind: int in [Mesh.ARRAY_TEX_UV, Mesh.ARRAY_TANGENT]:
				check(arrays[kind] != null and not arrays[kind].is_empty(), "%s has no data of kind %d" % [mesh.name, kind])
	view.free()


func test_a_material_without_a_picture_ends_the_import() -> void:
	var material := StandardMaterial3D.new()
	material.resource_name = "Hexy_mat"
	material.normal_scale = 0.0
	for slot: BaseMaterial3D.TextureParam in ImportScript.PICTURES:
		material.set_texture(slot, load(PICTURES % ImportScript.PICTURES[slot]))
	var mesh := MeshInstance3D.new()
	mesh.name = "thorax_geo"
	mesh.mesh = BoxMesh.new()
	mesh.mesh.material = material
	var scene := Node3D.new()
	scene.add_child(mesh)
	check_equal(ImportScript._dress(scene), "", "with all four")
	check_equal(material.normal_scale, 1.0, "the strength of the normal map")
	for slot: BaseMaterial3D.TextureParam in ImportScript.PICTURES:
		var picture := material.get_texture(slot)
		var other := BaseMaterial3D.TEXTURE_ALBEDO if slot != BaseMaterial3D.TEXTURE_ALBEDO else BaseMaterial3D.TEXTURE_NORMAL
		for wrong: Texture2D in [null, material.get_texture(other)]:
			material.set_texture(slot, wrong)
			check(ImportScript._dress(scene).contains(ImportScript.PICTURES[slot]), "%s is missing or another" % ImportScript.PICTURES[slot])
		material.set_texture(slot, picture)
	mesh.mesh.material = null
	check(ImportScript._dress(scene).contains("thorax_geo"), "no material at all")
	scene.free()


func test_the_pictures_are_stored_for_a_small_robot_on_any_screen() -> void:
	for name: String in ["BaseColor", "Metallic", "Roughness", "Normal"]:
		var image := (load(PICTURES % name) as Texture2D).get_image()
		check_equal(image.get_size(), Vector2i(SIDE, SIDE), name)
		check(image.has_mipmaps(), "%s would flicker from afar" % name)
		check(not image.is_compressed(), "%s is in a format that phones do not read" % name)


## It is delivered for DirectX, where green points down; the engine wants it up.
func test_the_normal_map_is_turned_to_green_up() -> void:
	var source := Image.load_from_file(ProjectSettings.globalize_path(PICTURES % "Normal"))
	var imported := (load(PICTURES % "Normal") as Texture2D).get_image()
	source.resize(imported.get_width(), imported.get_height(), Image.INTERPOLATE_LANCZOS)
	# How far the two agree, from -1 to 1, in red and in green. The lossy copy is not the same.
	var together := Vector2.ZERO
	var before := Vector2.ZERO
	var after := Vector2.ZERO
	for y in range(0, imported.get_height(), 3):
		for x in range(0, imported.get_width(), 3):
			var was := source.get_pixel(x, y)
			var is_now := imported.get_pixel(x, y)
			var a := Vector2(was.r, was.g) - Vector2(0.5, 0.5)
			var b := Vector2(is_now.r, is_now.g) - Vector2(0.5, 0.5)
			together += a * b
			before += a * a
			after += b * b
	var agree := together / Vector2(sqrt(before.x * after.x), sqrt(before.y * after.y))
	check(agree.x > 0.4, "red is as it was: %.2f" % agree.x)
	check(agree.y < -0.4, "green is turned: %.2f" % agree.y)


## Metal shows what it reflects. There is nothing in the scene, so without a sky it is black.
func test_the_robot_is_lit_by_the_picture_of_a_studio() -> void:
	var view := RobotView.new()
	var environment := (view._viewport.find_children("*", "WorldEnvironment", true, false)[0] as WorldEnvironment).environment
	check_equal(environment.background_mode, Environment.BG_COLOR, "the studio itself is not shown")
	check_equal(environment.ambient_light_source, Environment.AMBIENT_SOURCE_SKY, "what lights")
	check_equal(environment.reflected_light_source, Environment.REFLECTION_SOURCE_SKY, "what is reflected")
	# It is drawn once and may then rest for long: a sky that takes several pictures is not ready.
	check_equal(environment.sky.process_mode if environment.sky != null else -1, Sky.PROCESS_MODE_QUALITY, "worked out at once")
	check_equal(view._viewport.render_target_update_mode, SubViewport.UPDATE_DISABLED, "and drawn only when something moves")
	# The renderer of a test without a window is that of the programs.
	var studio := RobotView._studio("gl_compatibility").sky_material as PanoramaSkyMaterial
	check(studio != null and studio.panorama != null, "a panorama")
	if studio != null and studio.panorama != null:
		var picture := studio.panorama.get_image()
		check_equal(picture.get_size(), Vector2i(512, 256), "as large as the reflections need")
		var brightest := 0.0
		for y in picture.get_height():
			for x in picture.get_width():
				brightest = maxf(brightest, picture.get_pixel(x, y).get_luminance())
		check(brightest > 4.0, "lamps brighter than white, or it is no HDR: %.1f" % brightest)
	view.free()


## Forward+ does not cut the lamps off at white. Without a limit a quarter of the robot was pure white there.
func test_forward_plus_gets_the_same_studio_with_a_limit() -> void:
	check(RobotView._studio("gl_compatibility").sky_material is PanoramaSkyMaterial, "as it always was in a browser")
	var sky := RobotView._studio("forward_plus")
	check_equal(sky.process_mode, Sky.PROCESS_MODE_QUALITY, "worked out at once")
	var studio := sky.sky_material as ShaderMaterial
	check(studio != null and studio.shader != null, "a shader of its own")
	if studio != null and studio.shader != null:
		check_equal(studio.get_shader_parameter("panorama"), RobotView.STUDIO, "the same picture")
		var names := studio.shader.get_shader_uniform_list().map(func(uniform: Dictionary) -> String: return uniform["name"])
		for name: String in ["panorama", "energy", "brightest"]:
			check(names.has(name), "the shader knows %s" % name)
		check(studio.get_shader_parameter("brightest") < 1.0, "no lamp is white")


## A device that cannot make the reflections must not leave the metal black.
func test_without_the_studio_the_robot_is_lit_all_the_same() -> void:
	var view := RobotView.new()
	var environment := (view._viewport.find_children("*", "WorldEnvironment", true, false)[0] as WorldEnvironment).environment
	var lamp: DirectionalLight3D = view._viewport.find_children("*", "DirectionalLight3D", true, false)[0]
	var lamp_energy := lamp.light_energy
	view.take_studio_light(0.6)
	check_equal(environment.reflected_light_source, Environment.REFLECTION_SOURCE_SKY, "the studio is there and stays")
	view.take_studio_light(0.0)
	check_equal(environment.reflected_light_source, Environment.REFLECTION_SOURCE_BG, "a plain colour is reflected, without a cubemap")
	check_equal(environment.ambient_light_source, Environment.AMBIENT_SOURCE_COLOR, "and lights")
	check(environment.background_color.get_luminance() > 0.4, "a light one: %s" % environment.background_color)
	check(environment.ambient_light_color.get_luminance() > 0.4, "both: %s" % environment.ambient_light_color)
	check(lamp.light_energy > lamp_energy, "with a stronger lamp for the edges")
	var walls: MeshInstance3D = view._viewport.get_node_or_null("Walls")
	check(walls != null and walls.mesh.surface_get_material(0).albedo_color == Palette.BACKGROUND, "the background stays dark")
	check(not view._viewport.transparent_bg, "a browser shows nothing of a transparent picture")
	view.free()


func test_the_light_of_a_picture_is_that_of_its_bright_parts() -> void:
	check_equal(RobotView.light_of(null), 0.0, "no picture")
	var picture := Image.create(200, 100, false, Image.FORMAT_RGBA8)
	picture.fill(Color(0.1, 0.1, 0.1))
	picture.fill_rect(Rect2i(0, 0, 200, 2), Color.WHITE)
	check(absf(RobotView.light_of(picture.duplicate()) - 0.1) < 0.01, "glints on a dark robot do not count")
	picture.fill_rect(Rect2i(0, 0, 200, 15), Color(0.6, 0.6, 0.6))
	check(absf(RobotView.light_of(picture) - 0.6) < 0.01, "light plates do")


## The robot keeps its size when the view gets wider, and there is only more background.
func test_the_light_of_a_picture_does_not_depend_on_its_shape() -> void:
	var readings := []
	for shape: Vector2i in [Vector2i(100, 100), Vector2i(400, 100), Vector2i(100, 400)]:
		var picture := Image.create(shape.x, shape.y, false, Image.FORMAT_RGBA8)
		picture.fill(Palette.BACKGROUND)
		picture.fill_rect(Rect2i(shape / 2 - Vector2i(20, 20), Vector2i(40, 40)), Color(0.6, 0.6, 0.6))
		readings.append(snappedf(RobotView.light_of(picture), 0.01))
	check_equal(readings, [0.6, 0.6, 0.6], "square, wide, high")


## An empty picture says nothing about the studio.
func test_without_a_model_the_studio_is_not_measured() -> void:
	var view := RobotView.new()
	view._viewport.size = Vector2i(300, 300)
	check(view._can_measure_studio(), "a model in a view of some size")
	view._viewport.size = Vector2i(2, 2)
	check(not view._can_measure_studio(), "no size yet")
	view._viewport.size = Vector2i(300, 300)
	view._problem = Labels.MODEL_UNREADABLE
	check(not view._can_measure_studio(), "no model")
	view.free()


func test_the_page_says_what_light_a_device_got() -> void:
	check(RobotView.asks_for_light("?gl") and RobotView.asks_for_light("?a=1&gl"), "asked")
	check(not RobotView.asks_for_light("") and not RobotView.asks_for_light("?glow"), "not asked")
	var view := RobotView.new()
	view.take_studio_light(0.6)
	check_equal(view._note.text, Labels.ROBOT_NOTE, "silent unless asked")
	view.tell_light("Apple GPU")
	check_equal(view._note.text, Labels.ROBOT_NOTE + "\n" + "Apple GPU · studio 0.60 · reflected", "the studio")
	view.take_studio_light(0.0)
	check_equal(view._note.text, Labels.ROBOT_NOTE + "\n" + "Apple GPU · studio 0.00 · missing, plain light instead", "without it")
	view.free()

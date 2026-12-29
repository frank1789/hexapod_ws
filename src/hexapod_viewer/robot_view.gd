extends Control
## The model in 3D, in the pose that was asked of the servos. Without one it rests.
##
## Forward kinematics only: each joint turns by its commanded angle. The body stays where it
## stands at rest, because nothing measures its height or tilt.

const CommandedPose := preload("res://commanded_pose.gd")
const Labels := preload("res://labels.gd")
const Orbit := preload("res://orbit.gd")
const Palette := preload("res://palette.gd")
const RobotModel := preload("res://robot_model.gd")
const ServoActivation := preload("res://servo_activation.gd")
const STUDIO := preload("res://studio/studio_kontrast_04_1k.hdr")

const MARGIN := 6
const GRID_REACH_M := 0.6
const GRID_STEP_M := 0.1
const AMBIENT_ENERGY := 1.0
const LIGHT_ENERGY := 0.8
const STUDIO_ENERGY := 2.0
## Turned until the plates reflect a lamp in the view the panel opens with.
const STUDIO_DEGREES := 120.0
## The brightest parts of the robot in the first picture, 0 to 1: above 0.5 in the light of the
## studio, below 0.2 where nothing is reflected.
const STUDIO_LEAST_LIGHT := 0.25
const BRIGHT_SHARE := 0.05
const SAMPLES := 64
## What is reflected instead, and the lamp beside it.
const PLAIN_LIGHT := Color(0.72, 0.72, 0.74)
const PLAIN_LAMP_ENERGY := 1.6
# Around every place the camera can be, and nearer than it sees.
const WALLS_M := 8.0
const LIGHT_DEGREES := Vector3(-50.0, -150.0, 0.0)

var _orbit := Orbit.new()
var _viewport := SubViewport.new()
var _camera := Camera3D.new()
var _environment := _surroundings()
var _lamp := _light()
var _note := Label.new()
var _picture := TextureRect.new()
var _state_panel := PanelContainer.new()
var _state_label := Label.new()
var _reset := Button.new()
var _skeleton: Skeleton3D
# Joint -> bone.
var _bones := {}
## Why there is no model; empty when there is one.
var _problem := ""
var _shown_degrees := {}
# Finger -> where it is.
var _fingers := {}
var _is_studio_measured := false
# Negative until it is measured.
var _studio_light := -1.0
# What draws the page; empty unless it was asked for.
var _device := ""


func _init() -> void:
	clip_contents = true
	tooltip_text = Labels.ROBOT_TOOLTIP
	_viewport.own_world_3d = true
	_viewport.gui_disable_input = true
	_viewport.msaa_3d = Viewport.MSAA_4X
	# It draws when something moved, and not with every picture of the camera beside it.
	_viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED
	var world := WorldEnvironment.new()
	world.environment = _environment
	_viewport.add_child(world)
	_viewport.add_child(_lamp)
	_viewport.add_child(_grid())
	_camera.near = 0.02
	_camera.far = 10.0
	_viewport.add_child(_camera)
	add_child(_viewport)
	_picture.texture = _viewport.get_texture()
	_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	_picture.mouse_filter = MOUSE_FILTER_IGNORE
	_picture.set_anchors_preset(PRESET_FULL_RECT)
	add_child(_picture)
	_build_words()
	_load_model()
	resized.connect(_fit)
	visibility_changed.connect(_draw_again)
	_look()


func _ready() -> void:
	_fit()


func _build_words() -> void:
	_note.theme_type_variation = &"Small"
	_note.text = Labels.ROBOT_NOTE
	_note.mouse_filter = MOUSE_FILTER_IGNORE
	_note.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_note.set_anchors_and_offsets_preset(PRESET_BOTTOM_WIDE, PRESET_MODE_MINSIZE, MARGIN)
	_note.grow_vertical = GROW_DIRECTION_BEGIN
	_state_panel.theme_type_variation = &"Shade"
	_state_panel.mouse_filter = MOUSE_FILTER_IGNORE
	_state_panel.set_anchors_and_offsets_preset(PRESET_CENTER)
	_state_panel.grow_horizontal = GROW_DIRECTION_BOTH
	_state_panel.grow_vertical = GROW_DIRECTION_BOTH
	_state_label.theme_type_variation = &"Alarm"
	_state_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_state_panel.add_child(_state_label)
	_reset.text = Labels.RESET_VIEW
	_reset.tooltip_text = Labels.RESET_VIEW_TOOLTIP
	# A click must not take the keyboard from STOP.
	_reset.focus_mode = FOCUS_NONE
	_reset.set_anchors_and_offsets_preset(PRESET_TOP_RIGHT, PRESET_MODE_MINSIZE, MARGIN)
	_reset.grow_horizontal = GROW_DIRECTION_BEGIN
	_reset.pressed.connect(reset_view)
	for child: Control in [_note, _state_panel, _reset]:
		add_child(child)


static func _surroundings() -> Environment:
	var environment := Environment.new()
	environment.background_mode = Environment.BG_COLOR
	environment.background_color = Palette.BACKGROUND
	environment.sky = _studio()
	environment.sky_rotation.y = deg_to_rad(STUDIO_DEGREES)
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_SKY
	environment.ambient_light_energy = AMBIENT_ENERGY
	environment.reflected_light_source = Environment.REFLECTION_SOURCE_SKY
	return environment


## What lights the robot and what the metal reflects: without it metal is black. It is never seen itself, and is worked
## out once, in the first picture, because there may be no second one for a long time.
static func _studio() -> Sky:
	var material := PanoramaSkyMaterial.new()
	material.panorama = STUDIO
	material.energy_multiplier = STUDIO_ENERGY
	var sky := Sky.new()
	sky.sky_material = material
	sky.radiance_size = Sky.RADIANCE_SIZE_128
	sky.process_mode = Sky.PROCESS_MODE_QUALITY
	return sky


static func _light() -> DirectionalLight3D:
	var light := DirectionalLight3D.new()
	light.rotation_degrees = LIGHT_DEGREES
	light.light_energy = LIGHT_ENERGY
	return light


static func _grid() -> MeshInstance3D:
	var lines := PackedVector3Array()
	var count := roundi(GRID_REACH_M / GRID_STEP_M)
	for i in range(-count, count + 1):
		var at := i * GRID_STEP_M
		lines.append_array([Vector3(at, 0, -GRID_REACH_M), Vector3(at, 0, GRID_REACH_M),
				Vector3(-GRID_REACH_M, 0, at), Vector3(GRID_REACH_M, 0, at)])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = lines
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_LINES, arrays)
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = Palette.LINE
	mesh.surface_set_material(0, material)
	var node := MeshInstance3D.new()
	node.mesh = mesh
	return node


func _load_model() -> void:
	var scene: PackedScene = load(RobotModel.PATH)
	if scene == null:
		_problem = Labels.MODEL_UNREADABLE
	else:
		var model := scene.instantiate()
		_problem = _take_model(model)
		if _problem.is_empty():
			_viewport.add_child(model)
		else:
			model.free()
			_skeleton = null
	if not _problem.is_empty():
		push_error("Hexy.fbx: %s" % _problem)


## Why the model cannot be moved as the robot is; empty when it can. A model that would move
## wrongly is not shown at all.
func _take_model(model: Node) -> String:
	var skeletons := model.find_children("*", "Skeleton3D", true, false)
	if skeletons.size() != 1:
		return Labels.MODEL_WITHOUT_SKELETON
	_skeleton = skeletons[0]
	var names := PackedStringArray()
	var places := PackedVector3Array()
	for bone in _skeleton.get_bone_count():
		names.append(_skeleton.get_bone_name(bone))
		places.append(_skeleton.get_bone_global_rest(bone).origin)
	var found := RobotModel.find_bones(names, places)
	if not found["wrong"].is_empty():
		return Labels.MODEL_WITHOUT_BONE % found["wrong"]
	_bones = found["bones"]
	if not found["is_faulty"] and not RobotModel.FAULTS["legs"].is_empty():
		push_warning("the bones of Hexy.fbx have the right names: FAULTS in robot_model.gd can be emptied")
	for mesh: MeshInstance3D in model.find_children("*", "MeshInstance3D", true, false):
		if mesh.skin != null:
			continue
		var joint: String = RobotModel.FAULTS["loose_meshes"].get(String(mesh.name), "")
		if joint.is_empty():
			return Labels.MODEL_WITH_LOOSE_MESH % mesh.name
		_hang(mesh, _bones[joint])
	return ""


## Let a bone carry a mesh that the file bound to none.
func _hang(mesh: MeshInstance3D, bone: int) -> void:
	var holder := BoneAttachment3D.new()
	_skeleton.add_child(holder)
	holder.bone_idx = bone
	mesh.owner = null
	mesh.get_parent().remove_child(mesh)
	holder.add_child(mesh)
	# At rest it stays where it was: the groups of the file do not move it.
	mesh.transform = _skeleton.get_bone_global_rest(bone).affine_inverse() * mesh.transform


## `state` of CommandedPose, `degrees` joint -> commanded angle, empty for none.
## A pose that is not live is told in words and not by dimming: nobody commands the robot most of
## the time, and then it would hardly ever be seen in its own light.
func show_pose(state: int, degrees: Dictionary) -> void:
	var words := ""
	if not _problem.is_empty():
		words = _problem
	elif state != CommandedPose.LIVE:
		words = Labels.NO_DATA if state == CommandedPose.NO_DATA else Labels.NOT_LIVE
	_state_label.text = words
	_state_panel.visible = not words.is_empty()
	if degrees == _shown_degrees or not _problem.is_empty():
		return
	_shown_degrees = degrees
	for joint: String in _bones:
		var bone: int = _bones[joint]
		_skeleton.set_bone_pose_rotation(bone, RobotModel.pose_of(joint, degrees.get(joint, ServoActivation.REST_DEGREES),
				_skeleton.get_bone_rest(bone).basis, _skeleton.get_bone_global_rest(bone).basis))
	_draw_again()


func reset_view() -> void:
	_orbit.reset()
	_look()


func _look() -> void:
	_camera.transform = _orbit.view()
	_draw_again()


func _draw_again() -> void:
	if is_visible_in_tree():
		_viewport.render_target_update_mode = SubViewport.UPDATE_ONCE
		if _can_measure_studio():
			_is_studio_measured = true
			RenderingServer.frame_post_draw.connect(_measure_studio, CONNECT_ONE_SHOT)


func _can_measure_studio() -> bool:
	# A picture without the robot says nothing about the studio.
	return not _is_studio_measured and _problem.is_empty() and mini(_viewport.size.x, _viewport.size.y) >= SAMPLES


## Asks the device itself what became of the studio, once, after the first picture.
func _measure_studio() -> void:
	take_studio_light(light_of(_viewport.get_texture().get_image()))


## How light the lightest parts of a picture are, 0 for no picture. A few glints do not count.
## Only the largest square in its middle is read: the robot fills it in a view of any shape.
static func light_of(picture: Image) -> float:
	if picture == null or picture.is_empty():
		return 0.0
	var side := mini(picture.get_width(), picture.get_height())
	picture = picture.get_region(Rect2i((picture.get_size() - Vector2i(side, side)) / 2, Vector2i(side, side)))
	picture.resize(SAMPLES, SAMPLES, Image.INTERPOLATE_NEAREST)
	var lights := PackedFloat32Array()
	for y in SAMPLES:
		for x in SAMPLES:
			lights.append(picture.get_pixel(x, y).get_luminance())
	lights.sort()
	return lights[int(lights.size() * (1.0 - BRIGHT_SHARE))]


func take_studio_light(light: float) -> void:
	_studio_light = light
	if light < STUDIO_LEAST_LIGHT:
		_light_plainly()
	_tell_light()


## Without the studio the metal would be black. A plain colour is reflected in its place: that needs
## no picture, no cubemap and no extension. The colour is that of the background, so dark walls
## stand in front of it. A transparent picture would do, but in a browser it stays empty.
func _light_plainly() -> void:
	_environment.background_color = PLAIN_LIGHT
	_environment.reflected_light_source = Environment.REFLECTION_SOURCE_BG
	_environment.ambient_light_color = PLAIN_LIGHT
	_environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	_lamp.light_energy = PLAIN_LAMP_ENERGY
	_viewport.add_child(_walls())
	_draw_again()


static func _walls() -> MeshInstance3D:
	var material := StandardMaterial3D.new()
	material.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	material.albedo_color = Palette.BACKGROUND
	material.cull_mode = BaseMaterial3D.CULL_FRONT
	var box := BoxMesh.new()
	box.size = Vector3.ONE * WALLS_M
	box.material = material
	var node := MeshInstance3D.new()
	node.name = "Walls"
	node.mesh = box
	return node


## Whether the address of the page asks for the line of `tell_light`: ?gl
static func asks_for_light(query: String) -> bool:
	return query.trim_prefix("?").split("&").has("gl")


## Say below the model what draws it, and whether the studio arrived there.
func tell_light(device: String) -> void:
	_device = device
	_tell_light()


func _tell_light() -> void:
	if _device.is_empty() or _studio_light < 0.0:
		return
	var words := Labels.STUDIO_MISSING if _studio_light < STUDIO_LEAST_LIGHT else Labels.STUDIO_THERE
	_note.text = Labels.ROBOT_NOTE + "\n" + Labels.ROBOT_LIGHT % [_device, _studio_light, words]


## As many pixels as the screen has there, whatever the scale of the window.
func _fit() -> void:
	if not is_inside_tree():
		return
	_viewport.size = Vector2i((size * get_window().content_scale_factor).ceil()).maxi(2)
	_camera.fov = Orbit.field_of_view(size)
	_draw_again()


## Whatever moves the view is taken here, so that the page does not scroll with it. Keys are
## left alone: they belong to the strip of commands.
func _gui_input(event: InputEvent) -> void:
	if _turn_with(event) and is_inside_tree():
		accept_event()


func _turn_with(event: InputEvent) -> bool:
	# A finger comes as itself, and once more as a mouse.
	if event is InputEventMouse and event.device == InputEvent.DEVICE_ID_EMULATION:
		return true
	if event is InputEventScreenTouch:
		if event.pressed:
			_fingers[event.index] = event.position
		else:
			_fingers.erase(event.index)
		return true
	if event is InputEventScreenDrag:
		_follow_finger(event)
	elif event is InputEventMagnifyGesture:
		_orbit.zoom(event.factor)
	elif event is InputEventMouseMotion and event.button_mask & MOUSE_BUTTON_MASK_LEFT:
		_orbit.drag(event.relative)
	elif event is InputEventMouseButton and event.button_index in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		if event.pressed:
			_orbit.zoom(Orbit.WHEEL_STEP if event.button_index == MOUSE_BUTTON_WHEEL_UP else 1.0 / Orbit.WHEEL_STEP)
	else:
		return false
	_look()
	return true


## One finger turns the model, two bring it nearer by the distance between them.
func _follow_finger(event: InputEventScreenDrag) -> void:
	var before := _span()
	_fingers[event.index] = event.position
	if _fingers.size() == 1:
		_orbit.drag(event.relative)
	elif before > 0.0:
		_orbit.zoom(_span() / before)


func _span() -> float:
	if _fingers.size() < 2:
		return 0.0
	var at: Array = _fingers.values()
	return (at[0] as Vector2).distance_to(at[1])


## What the view says, for a test.
func shown() -> String:
	return _state_label.text

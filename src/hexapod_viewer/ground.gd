extends Node3D
## The ground of the 3D view: a grid to read a movement against, the way walked, and a mark under each
## foot of the walk, all in metres from where the walk began.

const Palette := preload("res://palette.gd")

const STEP_M := 0.1
const MAIN_STEP_M := 0.5
const REACH_M := 1.6
## From here on the lines fade, so that their end is not seen to jump along with the robot.
const CLEAR_M := 0.5
const TRACK_WIDTH_M := 0.008
const MARK_RADIUS_M := 0.013
const MARK_SIDES := 24
# One above the other, or they flicker.
const MAIN_HEIGHT_M := 0.0003
const TRACK_HEIGHT_M := 0.0008
const MARK_HEIGHT_M := 0.0014

var shows_track := true:
	set(value):
		shows_track = value
		_track.visible = value
var shows_feet := true:
	set(value):
		shows_feet = value
		_marks.visible = value and _has_feet

var _grid := _lines(STEP_M, Palette.LINE)
var _main_grid := _lines(MAIN_STEP_M, Palette.GROUND_LINE)
var _track := MeshInstance3D.new()
var _track_paint := _paint(Palette.TEAL)
var _marks := Node3D.new()
var _standing := _paint(Palette.BRIGHT)
var _lifted := _paint(Palette.BLUE)
var _has_feet := false
var _feet := PackedVector3Array()
var _in_the_air := []


func _init() -> void:
	_main_grid.position.y = MAIN_HEIGHT_M
	_track.position.y = TRACK_HEIGHT_M
	for child: Node3D in [_grid, _main_grid, _track, _marks]:
		add_child(child)
	_marks.visible = false


## Have the grid around a place. Its lines stay where they are on the ground, so that they pass by.
func centre_on(place: Vector3) -> void:
	for grid: Array in [[_grid, STEP_M], [_main_grid, MAIN_STEP_M]]:
		grid[0].position.x = snappedf(place.x, grid[1])
		grid[0].position.z = snappedf(place.z, grid[1])


## `track` in the metres of the walk, x ahead and y to the left.
func show_track(track: PackedVector2Array) -> void:
	var corners := PackedVector3Array()
	for i in track.size() - 1:
		var across := (track[i + 1] - track[i]).orthogonal().normalized() * TRACK_WIDTH_M / 2
		for corner: Vector2 in [track[i] - across, track[i] + across, track[i + 1] + across,
				track[i] - across, track[i + 1] + across, track[i + 1] - across]:
			corners.append(Vector3(corner.x, 0.0, -corner.y))
	_track.mesh = null if corners.is_empty() else _mesh(Mesh.PRIMITIVE_TRIANGLES, corners, PackedColorArray(), _track_paint)


## Where the walk has the feet, and which of them are in the air; none for a silent walk. Returns
## whether that is anything new.
func show_feet(feet: PackedVector3Array, lifted: Array) -> bool:
	if feet == _feet and lifted == _in_the_air:
		return false
	_feet = feet
	_in_the_air = lifted
	_has_feet = not feet.is_empty()
	_marks.visible = shows_feet and _has_feet
	while _marks.get_child_count() < feet.size():
		_marks.add_child(_mark())
	for i in feet.size():
		var mark: MeshInstance3D = _marks.get_child(i)
		mark.position = Vector3(feet[i].x, MARK_HEIGHT_M, feet[i].z)
		mark.material_override = _lifted if lifted[i] else _standing
	return true


static func _mark() -> MeshInstance3D:
	var corners := PackedVector3Array()
	for i in MARK_SIDES:
		for turn: float in [i, i + 1]:
			corners.append(Vector3(MARK_RADIUS_M, 0, 0).rotated(Vector3.UP, TAU * turn / MARK_SIDES))
		corners.append(Vector3.ZERO)
	var mark := MeshInstance3D.new()
	mark.mesh = _mesh(Mesh.PRIMITIVE_TRIANGLES, corners, PackedColorArray(), null)
	return mark


## A round piece of a grid.
static func _lines(step: float, colour: Color) -> MeshInstance3D:
	var ends := PackedVector3Array()
	var colours := PackedColorArray()
	var count := roundi(REACH_M / step)
	for across in range(-count, count + 1):
		for along in range(-count * roundi(step / STEP_M), count * roundi(step / STEP_M)):
			for end: float in [along, along + 1]:
				ends.append(Vector3(across * step, 0, end * STEP_M))
			for end: float in [along, along + 1]:
				ends.append(Vector3(end * STEP_M, 0, across * step))
	for end in ends:
		colours.append(colour.lerp(Palette.BACKGROUND, smoothstep(CLEAR_M, REACH_M, end.length())))
	var paint := _paint(Color.WHITE)
	paint.vertex_color_use_as_albedo = true
	paint.vertex_color_is_srgb = true
	var node := MeshInstance3D.new()
	node.mesh = _mesh(Mesh.PRIMITIVE_LINES, ends, colours, paint)
	return node


static func _mesh(kind: Mesh.PrimitiveType, corners: PackedVector3Array, colours: PackedColorArray, paint: Material) -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = corners
	if not colours.is_empty():
		arrays[Mesh.ARRAY_COLOR] = colours
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(kind, arrays)
	mesh.surface_set_material(0, paint)
	return mesh


static func _paint(colour: Color) -> StandardMaterial3D:
	var paint := StandardMaterial3D.new()
	paint.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	paint.albedo_color = colour
	paint.cull_mode = BaseMaterial3D.CULL_DISABLED
	return paint

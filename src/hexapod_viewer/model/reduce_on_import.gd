@tool
extends EditorScenePostImport
## Makes the model of Maya light enough for a browser while Godot imports it: fewer triangles,
## no surface further than TOLERANCE_M from where it was, and only what the materials use. It
## runs again by itself for a new Hexy.fbx, and prints what it did.
##
## It also sees to it that the robot is not grey: a material without one of its pictures ends
## the import with an error, and so the build of the viewer.

const TOLERANCE_M := 0.001
# Edges between faces that meet at less than this are smooth. The export has a corner of its
# own for almost every face, and with sharper ones nothing can be left out.
const MERGE_DEGREES := 60.0
# The engine does not read it any more, and still wants it.
const SPLIT_DEGREES := 25.0
# What each picture of the material is called at the end of its name.
const PICTURES := {
	BaseMaterial3D.TEXTURE_ALBEDO: "BaseColor",
	BaseMaterial3D.TEXTURE_METALLIC: "Metallic",
	BaseMaterial3D.TEXTURE_ROUGHNESS: "Roughness",
	BaseMaterial3D.TEXTURE_NORMAL: "Normal",
}


func _post_import(scene: Node) -> Object:
	var wrong := _dress(scene)
	if not wrong.is_empty():
		push_error("%s: %s" % [get_source_file(), wrong])
		return null
	var before := 0
	var after := 0
	for instance: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		before += _triangles_of(instance.mesh)
		instance.mesh = _reduced(instance.mesh)
		after += _triangles_of(instance.mesh)
	print("%s: %d triangles, %d after the import" % [get_source_file(), before, after])
	return scene


## Finds the pictures the engine connected, and makes them count: Maya leaves the strength of
## the normal map at 0. Gives what is wrong, empty when nothing is.
static func _dress(scene: Node) -> String:
	for instance: MeshInstance3D in scene.find_children("*", "MeshInstance3D", true, false):
		for surface in instance.mesh.get_surface_count():
			var material := instance.mesh.surface_get_material(surface) as BaseMaterial3D
			if material == null:
				return "%s has no material with pictures" % instance.name
			for slot: BaseMaterial3D.TextureParam in PICTURES:
				var picture := material.get_texture(slot)
				if picture == null or not picture.resource_path.get_basename().ends_with(PICTURES[slot]):
					return "%s of %s is without its picture ..._%s.png" % [material.resource_name, instance.name, PICTURES[slot]]
			material.normal_enabled = true
			material.normal_scale = 1.0
	return ""


static func _triangles_of(mesh: Mesh) -> int:
	var count := 0
	for surface in mesh.get_surface_count():
		count += mesh.surface_get_array_index_len(surface) / 3
	return count


static func _reduced(mesh: ArrayMesh) -> ArrayMesh:
	var smaller := ImporterMesh.new()
	for surface in mesh.get_surface_count():
		var material := mesh.surface_get_material(surface)
		smaller.add_surface(Mesh.PRIMITIVE_TRIANGLES, _without_waste(mesh.surface_get_arrays(surface), material), [], {},
				material, mesh.surface_get_name(surface))
	# What is left out for a robot that is small on the screen.
	smaller.generate_lods(MERGE_DEGREES, SPLIT_DEGREES, [])
	var made := smaller.get_mesh()
	made.resource_name = mesh.resource_name
	return made


## The arrays with the fewest triangles that are within the tolerance, and without the corners
## and the kinds of data nothing uses then.
static func _without_waste(arrays: Array, material: Material) -> Array:
	var whole := ImporterMesh.new()
	whole.add_surface(Mesh.PRIMITIVE_TRIANGLES, arrays)
	whole.generate_lods(MERGE_DEGREES, SPLIT_DEGREES, [])
	var corners: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	for level in whole.get_surface_lod_count(0):
		if whole.get_surface_lod_size(0, level) <= TOLERANCE_M:
			corners = whole.get_surface_lod_indices(0, level)
	var used := PackedInt32Array()
	var place := {}
	var renumbered := PackedInt32Array()
	for corner in corners:
		if not place.has(corner):
			place[corner] = used.size()
			used.append(corner)
		renumbered.append(place[corner])
	var kept := []
	kept.resize(Mesh.ARRAY_MAX)
	kept[Mesh.ARRAY_INDEX] = renumbered
	for kind in _kinds_used_by(material as BaseMaterial3D):
		if arrays[kind] != null:
			kept[kind] = _picked(arrays[kind], used, arrays[Mesh.ARRAY_VERTEX].size())
	return kept


static func _kinds_used_by(material: BaseMaterial3D) -> Array[int]:
	var kinds: Array[int] = [Mesh.ARRAY_VERTEX, Mesh.ARRAY_NORMAL, Mesh.ARRAY_BONES, Mesh.ARRAY_WEIGHTS]
	# A material of a kind this script does not know may use anything.
	if material == null or _has_texture(material):
		kinds.append_array([Mesh.ARRAY_TEX_UV, Mesh.ARRAY_TEX_UV2])
	if material == null or material.normal_enabled:
		kinds.append(Mesh.ARRAY_TANGENT)
	if material == null or material.vertex_color_use_as_albedo:
		kinds.append(Mesh.ARRAY_COLOR)
	return kinds


static func _has_texture(material: BaseMaterial3D) -> bool:
	for texture in BaseMaterial3D.TEXTURE_MAX:
		if material.get_texture(texture) != null:
			return true
	return false


## The entries of the corners that are used; `data` holds as many numbers for each as fit.
static func _picked(data: Variant, used: PackedInt32Array, corner_count: int) -> Variant:
	var each: int = data.size() / corner_count
	var picked: Variant = data.duplicate()
	picked.resize(used.size() * each)
	for i in used.size():
		for offset in each:
			picked[i * each + offset] = data[used[i] * each + offset]
	return picked

extends RefCounted
## The joints of the real URDF, and where they put a leg: the measure for the model of the
## viewer, worked out here without anything the viewer uses.

const PATH := "../hexapod_description/urdf/Hexapod.urdf"
## The foot in the frame of its tibia, as the URDF places its mesh.
const FOOT := Vector3(0.00094, -0.00744, -0.117)

var joints := {}


func _init() -> void:
	var parser := XMLParser.new()
	parser.open(ProjectSettings.globalize_path("res://").path_join(PATH))
	var joint := ""
	while parser.read() == OK:
		if parser.get_node_type() == XMLParser.NODE_ELEMENT_END and parser.get_node_name() == "joint":
			joint = ""
		if parser.get_node_type() != XMLParser.NODE_ELEMENT:
			continue
		var element := parser.get_node_name()
		if element == "joint":
			joint = parser.get_named_attribute_value("name")
			joints[joint] = {}
		elif joint.is_empty():
			continue
		elif element == "origin":
			var turn := _vector(parser.get_named_attribute_value("rpy"))
			var basis := Basis(Vector3.BACK, turn.z) * Basis(Vector3.UP, turn.y) * Basis(Vector3.RIGHT, turn.x)
			joints[joint]["origin"] = Transform3D(basis, _vector(parser.get_named_attribute_value("xyz")))
		elif element == "axis":
			joints[joint]["axis"] = _vector(parser.get_named_attribute_value("xyz"))


static func _vector(text: String) -> Vector3:
	var numbers := text.split_floats(" ", false)
	return Vector3(numbers[0], numbers[1], numbers[2])


## Where the femur, the tibia and the foot of a leg are, from the body, with y up as the engine
## has it. `radians` are those of the coxa, the femur and the tibia.
func leg(leg_name: String, radians: Array) -> Array[Vector3]:
	var at := Transform3D.IDENTITY
	var places: Array[Vector3] = []
	for i in 3:
		var joint: Dictionary = joints["%s_%s_jnt" % [leg_name, ["coxa", "femur", "tibia"][i]]]
		at *= joint["origin"]
		places.append(at.origin)
		at *= Transform3D(Basis(joint["axis"], radians[i]), Vector3.ZERO)
	places.append(at * FOOT)
	places.remove_at(0)
	places.assign(places.map(func(place: Vector3) -> Vector3: return Vector3(place.x, place.z, -place.y)))
	return places

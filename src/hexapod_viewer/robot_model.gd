extends RefCounted
## Which bone of model/Hexy.fbx each joint of the URDF turns, and around what.
##
## The model stands, as it was exported, as the URDF has it with every joint at 0, and the
## servos at 90 degrees: the tests hold it against the URDF itself. The URDF has x ahead, y
## left, z up, and the engine y up, so (x, y, z) there is (x, z, -y) here.

const ServoActivation := preload("res://servo_activation.gd")

const PATH := "res://model/Hexy.fbx"

## What is wrong in the export, for one that names its bones after other legs or leaves a mesh
## loose. That of 29 December 2026 has no fault; see doc/dashboard.md, "A new export of the model".
const FAULTS := {
	# Leg of the URDF, and of the mesh -> the leg its bones are named after.
	"legs": {},
	# Mesh that is bound to no bone -> the joint that has to carry it.
	"loose_meshes": {},
}

## Where the URDF puts each coxa on the body: metres ahead and to the left, and degrees from
## ahead to the left.
const MOUNTS := {
	"L_front": [Vector2(0.0876, 0.05057), 60.0], "L_mid": [Vector2(0.0, 0.06985), 90.0],
	"L_back": [Vector2(-0.0876, 0.05057), 120.0], "R_front": [Vector2(0.0876, -0.05057), -60.0],
	"R_mid": [Vector2(0.0, -0.06985), -90.0], "R_back": [Vector2(-0.0876, -0.05057), -120.0],
}
## How far out from there each joint is, in metres, the leg stretched out.
const OUTWARD_M := {"coxa": 0.0, "femur": 0.0294, "tibia": 0.1094}
## Where body_jnt of the URDF is in the model at rest: on the level of the femurs, in metres.
const HIPS := Vector3(0.0, 0.115764, 0.0)
## A foot at rest, out from the coxa and below the hips. Its place is that of the URDF but for the
## millimetre by which each leg is beside its hip.
const FOOT_OUTWARD_M := 0.10196
const FOOT_DOWN_M := 0.117
## Of that foot in the model, when it stands: the walk calls it 0.
const STANDING_FOOT_HEIGHT := HIPS.y - FOOT_DOWN_M
## A bone further than this from its joint, seen from above, is the bone of another one.
const TOLERANCE_M := 0.01


static func joints() -> PackedStringArray:
	var names := PackedStringArray()
	for leg in ServoActivation.LEGS:
		for part in ServoActivation.PARTS:
			names.append(joint_of(leg, part))
	return names


static func joint_of(leg: String, part: String) -> String:
	return "%s_%s%s" % [leg, part, ServoActivation.JOINT_SUFFIX]


## Whether a file names its bones wrongly in the way FAULTS says, or rightly, is seen from
## where they are. `names` and `places` are of all bones at rest, in the same order. Gives
## {"bones": joint -> index, "is_faulty": bool, "wrong": the first joint without its bone}.
static func find_bones(names: PackedStringArray, places: PackedVector3Array, faulty_legs: Dictionary = FAULTS["legs"]) -> Dictionary:
	var found := _find(names, places, {})
	if found["wrong"].is_empty() or faulty_legs.is_empty():
		return found
	var by_table := _find(names, places, faulty_legs)
	return by_table if by_table["wrong"].is_empty() else found


static func _find(names: PackedStringArray, places: PackedVector3Array, renamed: Dictionary) -> Dictionary:
	var index_of := {}
	for i in names.size():
		index_of[plain(names[i])] = i
	var bones := {}
	for leg in ServoActivation.LEGS:
		for part in ServoActivation.PARTS:
			var joint := joint_of(leg, part)
			var bone: int = index_of.get(plain(joint_of(renamed.get(leg, leg), part)), -1)
			if bone < 0 or _from_above(places[bone]).distance_to(_place_of(leg, part)) > TOLERANCE_M:
				return {"bones": {}, "is_faulty": false, "wrong": joint}
			bones[joint] = bone
	return {"bones": bones, "is_faulty": not renamed.is_empty(), "wrong": ""}


## `L_Front_Leg_coxa_FS_jnt` of the rig and `L_front_coxa_jnt` of the URDF are one name.
static func plain(name: String) -> String:
	return name.to_lower().replace("_leg_", "_").replace("_fs_", "_")


static func _from_above(place: Vector3) -> Vector2:
	return Vector2(place.x, -place.z)


static func _place_of(leg: String, part: String) -> Vector2:
	return MOUNTS[leg][0] + Vector2.from_angle(deg_to_rad(MOUNTS[leg][1])) * OUTWARD_M[part]


## What a joint turns around at rest, in the space of the model, for an angle above 90: the
## coxa swings the leg ahead on either side, the femur lets it down, the tibia pulls the foot in.
static func axis_of(leg: String, part: String) -> Vector3:
	if part == "coxa":
		return Vector3.DOWN if leg.begins_with("L") else Vector3.UP
	var outward := Vector2.from_angle(deg_to_rad(MOUNTS[leg][1]))
	return Vector3(outward.x, 0.0, -outward.y).cross(Vector3.DOWN)


## Where a foot is in the model, for the commanded angles of all joints: joint -> degrees.
static func foot_of(leg: String, degrees: Dictionary) -> Vector3:
	var outward := Vector2.from_angle(deg_to_rad(MOUNTS[leg][1])) * FOOT_OUTWARD_M
	var at_rest: Vector2 = MOUNTS[leg][0] + outward
	var foot := Vector3(at_rest.x, STANDING_FOOT_HEIGHT, -at_rest.y)
	# From the last joint to the first: each turns all that hangs on it.
	for part: String in ["tibia", "femur", "coxa"]:
		var above := _place_of(leg, part)
		var joint := Vector3(above.x, HIPS.y, -above.y)
		var turn := deg_to_rad(float(degrees[joint_of(leg, part)]) - ServoActivation.REST_DEGREES)
		foot = joint + (foot - joint).rotated(axis_of(leg, part), turn)
	return foot


## The rotation of a bone in its parent for a commanded angle. `rest` is that of the bone in
## its parent, `rest_in_model` in the whole model, so it does not matter how a rig turns its bones.
static func pose_of(joint: String, degrees: float, rest: Basis, rest_in_model: Basis) -> Quaternion:
	var bare := joint.trim_suffix(ServoActivation.JOINT_SUFFIX)
	var cut := bare.rfind("_")
	var axis := rest_in_model.orthonormalized().inverse() * axis_of(bare.left(cut), bare.substr(cut + 1))
	return rest.get_rotation_quaternion() * Quaternion(axis.normalized(), deg_to_rad(degrees - ServoActivation.REST_DEGREES))

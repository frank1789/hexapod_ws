extends "res://test/suite.gd"
## The model against the URDF: every joint has to turn the right leg, the right way.

const RobotModel := preload("res://robot_model.gd")
const RobotView := preload("res://robot_view.gd")
const ServoActivation := preload("res://servo_activation.gd")
const CommandedPose := preload("res://commanded_pose.gd")
const Labels := preload("res://labels.gd")
const Urdf := preload("res://test/urdf.gd")

const NEAR_M := 0.001
const BODY := "Body_01_FS_jnt"
const MOST_TRIANGLES := 150000
# How the export of 28 December 2026 named its bones, in the form of FAULTS of robot_model.gd.
const WRONG_LEGS := {
	"L_front": "R_Back", "L_mid": "R_Mid", "L_back": "R_Front",
	"R_front": "L_Front", "R_mid": "L_Mid", "R_back": "L_Back",
}


func test_every_pose_is_that_of_the_urdf() -> void:
	var urdf := Urdf.new()
	check_equal(urdf.joints.size(), 25, "joints of the URDF")
	var view := RobotView.new()
	var skeleton: Skeleton3D = view._skeleton
	var body := skeleton.get_bone_global_rest(skeleton.find_bone(BODY)).origin
	for commanded: Array in [[90, 90, 90], [120, 90, 90], [90, 130, 90], [90, 90, 40], [60, 20, 170], [0, 180, 0]]:
		var degrees := {}
		for joint in RobotModel.joints():
			degrees[joint] = 90.0
		for i in ServoActivation.LEGS.size():
			var leg := ServoActivation.LEGS[i]
			# Every leg another pose, so that two of them cannot be mixed up.
			var angles := commanded.map(func(angle: float) -> float: return clampf(angle + 3.0 * i, 0.0, 180.0))
			for part in 3:
				degrees[RobotModel.joint_of(leg, ServoActivation.PARTS[part])] = angles[part]
			var expected := urdf.leg(leg, angles.map(func(angle: float) -> float: return deg_to_rad(angle - 90.0)))
			view.show_pose(CommandedPose.LIVE, degrees.duplicate())
			var femur := _pose_in_model(skeleton, view._bones[RobotModel.joint_of(leg, "femur")])
			var tibia_bone: int = view._bones[RobotModel.joint_of(leg, "tibia")]
			var tibia := _pose_in_model(skeleton, tibia_bone)
			var foot := skeleton.get_bone_global_rest(tibia_bone).affine_inverse() * (body + urdf.leg(leg, [0, 0, 0])[2])
			var got: Array[Vector3] = [femur.origin, tibia.origin, tibia * foot]
			for place in 3:
				check(got[place].distance_to(body + expected[place]) < NEAR_M, "%s at %s, %s: %s, the URDF has %s" % [
					leg, angles, ["femur", "tibia", "foot"][place], got[place] - body, expected[place]])
	view.free()


## The engine works it out only for a skeleton that is in a window.
func _pose_in_model(skeleton: Skeleton3D, bone: int) -> Transform3D:
	var pose := Transform3D.IDENTITY
	while bone >= 0:
		pose = skeleton.get_bone_pose(bone) * pose
		bone = skeleton.get_bone_parent(bone)
	return pose


func test_at_rest_each_foot_is_where_the_urdf_has_it() -> void:
	var urdf := Urdf.new()
	var view := RobotView.new()
	var body := view._skeleton.get_bone_global_rest(view._skeleton.find_bone(BODY)).origin
	for leg in ServoActivation.LEGS:
		var mesh: MeshInstance3D = view._viewport.find_child("%s_foot_geo" % leg, true, false)
		check(mesh.mesh.get_aabb().grow(2 * NEAR_M).has_point(body + urdf.leg(leg, [0, 0, 0])[2]), leg)
	view.free()


func test_each_mesh_moves_with_the_joint_it_is_named_after() -> void:
	var view := RobotView.new()
	var moved := 0
	for mesh: MeshInstance3D in view._viewport.find_children("*_geo", "MeshInstance3D", true, false):
		var bone := -1
		if mesh.skin == null:
			var holder: BoneAttachment3D = mesh.get_parent()
			bone = holder.bone_idx
			check((holder.get_parent() as Skeleton3D).get_bone_global_rest(bone).is_equal_approx(
					mesh.transform.affine_inverse()), "%s stays where it was" % mesh.name)
		else:
			check_equal(mesh.skin.get_bind_count(), 1, "bones of %s" % mesh.name)
			bone = view._skeleton.find_bone(mesh.skin.get_bind_name(0))
			if mesh.skin.get_bind_name(0).is_empty():
				bone = mesh.skin.get_bind_bone(0)
		if mesh.name.begins_with("thorax"):
			check_equal(view._skeleton.get_bone_name(bone), BODY, "the body")
			continue
		var joint := String(mesh.name).replace("_foot_geo", "_tibia_jnt").replace("_geo", "_jnt")
		check_equal(bone, view._bones[joint], "the bone of %s" % mesh.name)
		moved += 1
	check_equal(moved, 24, "meshes of the legs")
	view.free()


func test_the_model_is_light() -> void:
	var view := RobotView.new()
	var triangles := 0
	for mesh: MeshInstance3D in view._viewport.find_children("*_geo", "MeshInstance3D", true, false):
		for surface in mesh.mesh.get_surface_count():
			triangles += mesh.mesh.surface_get_array_index_len(surface) / 3
	check(triangles > 0 and triangles < MOST_TRIANGLES, "%d triangles" % triangles)
	view.free()


## A file as the next export should be: bones named after the leg they move, here as the URDF
## spells them or as the rig does.
func _bones_of_the_next_export(form: String) -> Array:
	var names := PackedStringArray(["Base_main_FS_jnt", BODY])
	var places := PackedVector3Array([Vector3.ZERO, Vector3(0, 0.1158, 0)])
	for leg in ServoActivation.LEGS:
		for part in ServoActivation.PARTS:
			var from_above := RobotModel._place_of(leg, part)
			names.append(form % [leg, part])
			places.append(Vector3(from_above.x, 0.12, -from_above.y))
	return [names, places]


func test_the_next_export_needs_no_table() -> void:
	for form: String in ["%s_%s_jnt", "%s_Leg_%s_FS_jnt"]:
		var file := _bones_of_the_next_export(form)
		# With the table of a faulty file still there, and with an empty one.
		for table: Dictionary in [WRONG_LEGS, {}]:
			var found := RobotModel.find_bones(file[0], file[1], table)
			check_equal(found["wrong"], "", "a joint without a bone")
			check_equal(found["bones"].size(), 18, "bones")
			check_equal(found["is_faulty"], false, "faulty")
			check_equal(file[0][found["bones"]["L_back_femur_jnt"]], form % ["L_back", "femur"], "a bone")


func test_bones_named_after_other_legs_need_the_table() -> void:
	var file := _bones_of_the_next_export("%s_%s_jnt")
	var names := PackedStringArray(file[0])
	for leg: String in WRONG_LEGS:
		for part in ServoActivation.PARTS:
			names[file[0].find(RobotModel.joint_of(leg, part))] = "%s_Leg_%s_FS_jnt" % [WRONG_LEGS[leg], part]
	var found := RobotModel.find_bones(names, file[1], {})
	check_equal(found["wrong"], "L_front_coxa_jnt", "every name is there, and at the wrong leg")
	check_equal(found["bones"], {}, "nothing to move")
	found = RobotModel.find_bones(names, file[1], WRONG_LEGS)
	check_equal(found["is_faulty"], true, "faulty")
	check_equal(names[found["bones"]["L_back_femur_jnt"]], "R_Front_Leg_femur_FS_jnt", "a bone")


func test_a_missing_bone_is_named() -> void:
	var file := _bones_of_the_next_export("%s_%s_jnt")
	file[0][file[0].find("R_mid_tibia_jnt")] = "joint17"
	check_equal(RobotModel.find_bones(file[0], file[1])["wrong"], "R_mid_tibia_jnt", "the joint")


func test_a_model_that_cannot_be_moved_is_not_shown() -> void:
	var view := RobotView.new()
	var empty := Node3D.new()
	check_equal(view._take_model(empty), Labels.MODEL_WITHOUT_SKELETON, "no skeleton")
	var skeleton := Skeleton3D.new()
	skeleton.add_bone("joint1")
	empty.add_child(skeleton)
	check_equal(view._take_model(empty), Labels.MODEL_WITHOUT_BONE % "L_front_coxa_jnt", "no bone")
	var file := _bones_of_the_next_export("%s_%s_jnt")
	skeleton.clear_bones()
	for i in file[0].size():
		skeleton.add_bone(file[0][i])
		skeleton.set_bone_rest(i, Transform3D(Basis.IDENTITY, file[1][i]))
	check_equal(view._take_model(empty), "", "the next export")
	var loose := MeshInstance3D.new()
	loose.name = "R_mid_coxa_geo"
	empty.add_child(loose)
	check_equal(view._take_model(empty), Labels.MODEL_WITH_LOOSE_MESH % "R_mid_coxa_geo", "a mesh without a bone")
	view._problem = "why"
	view.show_pose(CommandedPose.LIVE, {})
	check_equal(view.shown(), "why", "and the view says so, however fresh the pose")
	empty.free()
	view.free()

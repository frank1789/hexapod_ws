extends SceneTree
## Reads a splat as the viewer does and prints where it would stand, as one line of JSON. Draws nothing.
##
##   godot --headless --path <project> --script res://test/look_at_splat.gd -- --splat=<file.ply>
##
## Ends with 1 if the viewer would refuse the file.

const SplatFile := preload("res://splat_file.gd")
const SplatState := preload("res://splat_state.gd")
const OPTION := "--splat="
## Where the plugin puts the opacity among the 60 numbers of a Gaussian.
const NUMBERS := 60
const OPACITY_AT := 10


## As if the window could draw splats.
class DrawingLayer:
	extends "res://splat_layer.gd"

	func _backend_of(_node: Node3D) -> String:
		return BACKEND


func _initialize() -> void:
	var path := ""
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with(OPTION):
			path = argument.trim_prefix(OPTION)
	var layer := DrawingLayer.new()
	layer.open_with(path, SplatState.RENDERER, SplatState.DRIVER, RenderingDevice.DEVICE_TYPE_DISCRETE_GPU)
	layer.finish()
	if not layer.state.is_shown():
		printerr("look_at_splat: %s" % layer.state.words())
		layer.free()
		quit(1)
		return
	var node: Node3D = layer.get_child(0)
	var box: AABB = node.transform * node.gaussian.aabb
	var least := INF
	var most := -INF
	for i in node.gaussian.point_count:
		var opacity: float = node.gaussian.point_data_float[i * NUMBERS + OPACITY_AT]
		least = minf(least, opacity)
		most = maxf(most, opacity)
	print("SPLAT ", JSON.stringify({"count": node.gaussian.point_count, "low": _numbers(box.position), "high": _numbers(box.end),
			"opacity": [least, most]}))
	layer.free()
	quit()


static func _numbers(place: Vector3) -> Array[float]:
	return [place.x, place.y, place.z]

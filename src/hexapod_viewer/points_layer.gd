extends Node3D
## The points of the room in the 3D view of the robot: one recording of the camera, which the gateway serves as a file.
## In every viewer, the web page too; a splat is another thing, which only the programs have.
##
## The origin of the file, the lens that saw them, is put where the walk began, and nothing turns them. Nobody
## measured where they belong, and the words say so.

const GatewayAddress := preload("res://gateway_address.gd")
const PointsFile := preload("res://points_file.gd")
const PointsState := preload("res://points_state.gd")
const SHADER := preload("res://points.gdshader")

const SHEET_PATH := "/points.json"
const POINTS_PATH := "/points.pts"
const LONGEST_SHEET := 65536
## The engine takes one chunk for each frame and, in the programs, unpacks all of it there, on the thread that also hears
## STOP. With 16 MB at once the longest frame of 1,000,000 points was 78 to 323 ms on the LattePanda, with this 39 to 43.
## With the 64 kB the engine has by itself 9 MB would take 140 frames, with this 35.
const CHUNK := 256 * 1024
const SHEET_LIMIT_S := 10.0
const POINTS_LIMIT_S := 180.0
## How far the camera sees with the points: the room, and not only the robot.
const FAR_M := 100.0

## The words or the picture are others now.
signal changed

var state := PointsState.new()

var _url := ""
var _request := HTTPRequest.new()
var _asked_for := ""
var _material := ShaderMaterial.new()
var _mesh := RID()
var _cloud := VisualInstance3D.new()
var _said := ""


func _init() -> void:
	_request.download_chunk_size = CHUNK
	# A browser undoes the compression by itself, and then says all the same that there was one.
	_request.accept_gzip = not OS.has_feature("web")
	_request.request_completed.connect(_on_answer)
	add_child(_request)
	_material.shader = SHADER
	_cloud.visible = false
	add_child(_cloud)


## The gateway whose points are meant, by the address of its WebSocket.
func come_from(url: String) -> void:
	_stop_asking()
	_url = url
	state.forget()
	_free_mesh()
	_tell()


func switch(is_on: bool) -> void:
	_stop_asking()
	if is_on:
		state.ask()
		_fetch(SHEET_PATH, LONGEST_SHEET, SHEET_LIMIT_S)
	else:
		state.leave()
	_tell()


## Ten times a second, for the age.
func refresh(clock_ms: float) -> void:
	state.clock_ms = clock_ms
	if state.words() != _said:
		_tell()


func _fetch(path: String, longest: int, limit_s: float) -> void:
	_asked_for = path
	_request.body_size_limit = longest
	_request.timeout = limit_s
	if _request.request(GatewayAddress.file_of(_url, path)) != OK:
		_on_answer(HTTPRequest.RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray())


func _stop_asking() -> void:
	_asked_for = ""
	_request.cancel_request()


func _on_answer(result: int, code: int, headers: PackedStringArray, body: PackedByteArray) -> void:
	var is_answered := result == HTTPRequest.RESULT_SUCCESS
	match _asked_for:
		SHEET_PATH:
			_asked_for = ""
			if state.take_sheet(is_answered, code, body.get_string_from_utf8()):
				_fetch(POINTS_PATH, PointsFile.LONGEST, POINTS_LIMIT_S)
		POINTS_PATH:
			_asked_for = ""
			if not state.take_refusal(is_answered, code, result == HTTPRequest.RESULT_BODY_SIZE_LIMIT_EXCEEDED):
				_take_points(body, _tag_of(headers))
		_:
			return
	_tell()


func _take_points(body: PackedByteArray, tag: String) -> void:
	_free_mesh()
	var file := PointsFile.read(body)
	if state.take_points(file, tag):
		_hang(file)


## The checksum out of the ETag of an answer; empty without one.
static func _tag_of(headers: PackedStringArray) -> String:
	for header in headers:
		if header.get_slice(":", 0).to_lower() == "etag":
			return header.substr(header.find(":") + 1).strip_edges().trim_prefix("W/").trim_prefix('"').trim_suffix('"')
	return ""


func _hang(file: Dictionary) -> void:
	_mesh = RenderingServer.mesh_create()
	RenderingServer.mesh_add_surface(_mesh, {
		"primitive": RenderingServer.PRIMITIVE_POINTS,
		"format": Mesh.ARRAY_FORMAT_VERTEX | Mesh.ARRAY_FORMAT_COLOR | Mesh.ARRAY_FLAG_COMPRESS_ATTRIBUTES
				| RenderingServer.ARRAY_FLAG_FORMAT_CURRENT_VERSION,
		"vertex_data": file["places"],
		"attribute_data": file["colours"],
		"vertex_count": file["count"],
		"aabb": file["box"],
	})
	RenderingServer.mesh_surface_set_material(_mesh, 0, _material.get_rid())
	_material.set_shader_parameter("gap", file["gap"])
	_cloud.set_base(_mesh)


func _free_mesh() -> void:
	if _mesh.is_valid():
		_cloud.set_base(RID())
		RenderingServer.free_rid(_mesh)
		_mesh = RID()


func _tell() -> void:
	_cloud.visible = state.is_shown()
	_said = state.words()
	changed.emit()


func _notification(what: int) -> void:
	if what == NOTIFICATION_PREDELETE and _mesh.is_valid():
		RenderingServer.free_rid(_mesh)

extends Node3D
## A Gaussian splat in the 3D view of the robot, drawn by the plugin GDGS. Only in the programs: the web viewer has
## neither this script nor the plugin, so main.gd loads it by its path.
##
## It stands where the file says, with the origin of the file where the walk began, and at the scale of the file.
## Nothing aligns it with the robot, and the words say so.

const SplatFile := preload("res://splat_file.gd")
const SplatState := preload("res://splat_state.gd")

const SELECTOR := "res://addons/gdgs/runtime/render/backend/gaussian_backend_selector.gd"
const NODE := "res://addons/gdgs/runtime/nodes/gaussian_splat_node.gd"
const EFFECT := "res://addons/gdgs/runtime/compositor/gaussian_compositor_effect.gd"
## The backend of the plugin that sorts on the graphics card.
const BACKEND := "Compute"
## How far the camera sees with a splat: a room or a courtyard, and not only the robot.
const FAR_M := 100.0
## For how long it is drawn again and again once it is there: the plugin takes it up some frames later, and lets it
## appear slowly in the first second and a half of the program.
const SETTLE_MS := 2000

## The words or the picture are others now.
signal changed

var state := SplatState.new()
## What the camera needs for the splat to be drawn; null without one.
var compositor: Compositor

var _thread: Thread
var _settled_at_ms := 0


## Show the file at `path`; an empty one for none.
func open(path: String) -> void:
	state.program = OS.get_executable_path().get_file()
	open_with(path, RenderingServer.get_current_rendering_method(), RenderingServer.get_current_rendering_driver_name(),
			RenderingServer.get_video_adapter_type())


## The same with the renderer said, for a test: without a window there is none.
func open_with(path: String, renderer: String, driver: String, device: RenderingDevice.DeviceType) -> void:
	if state.ask(path, renderer, driver, device):
		var beginning := SplatFile.look_at(path)
		if state.take_beginning(beginning["problem"], beginning["count"]):
			_thread = Thread.new()
			_thread.start(SplatFile.read.bind(path), Thread.PRIORITY_LOW)
	changed.emit()


func switch(is_on: bool) -> void:
	state.is_on = is_on
	_settle()
	changed.emit()


## Whether it has to be drawn once more although nothing moved.
func is_settling(now_ms: int) -> bool:
	return state.is_shown() and now_ms < _settled_at_ms


func _settle() -> void:
	_settled_at_ms = Time.get_ticks_msec() + SETTLE_MS


func _process(_delta: float) -> void:
	if _thread != null and not _thread.is_alive():
		finish()


## Take what the thread read, and wait for it if it is not done.
func finish() -> void:
	if _thread == null:
		return
	var whole: Dictionary = _thread.wait_to_finish()
	_thread = null
	state.take_whole(whole["problem"], whole["count"])
	if state.can_be_switched():
		_hang(whole["resource"], whole["centre"])
	_settle()
	changed.emit()


func _hang(resource: Resource, centre: Vector3) -> void:
	var node: Node3D = load(NODE).new()
	node.gaussian = resource
	# The splats of the usual programs have y down. The plugin turns them itself only where nobody else placed them.
	var turned: Transform3D = node.get_model_orientation_correction()
	node.transform = turned * Transform3D(Basis.IDENTITY, centre)
	add_child(node)
	if _backend_of(node) != BACKEND:
		node.free()
		state.take_no_backend()
		return
	compositor = Compositor.new()
	var effects: Array[CompositorEffect] = [load(EFFECT).new()]
	compositor.compositor_effects = effects


## Which backend the plugin chose; empty for none.
func _backend_of(node: Node3D) -> String:
	var backend: RefCounted = load(SELECTOR).get_backend(node)
	return backend.get_display_name() if backend != null else ""


func _notification(what: int) -> void:
	if what == NOTIFICATION_WM_CLOSE_REQUEST and _thread != null and _thread.is_alive():
		# The decoder cannot be told to stop, and a window that stays for minutes after it was closed
		# looks broken. Nothing is lost: what the viewer remembers is written at once.
		OS.kill(OS.get_process_id())
	elif what == NOTIFICATION_PREDELETE and _thread != null:
		_thread.wait_to_finish()

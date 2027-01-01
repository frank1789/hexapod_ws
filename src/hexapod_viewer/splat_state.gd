extends RefCounted
## What the 3D view says of the Gaussian splat it was asked to show, and whether there is one to show.
## Free of nodes, of files and of the plugin: splat_layer.gd tells it what those answered.

const Labels := preload("res://labels.gd")

## What can be wrong with a file, as splat_file.gd finds it.
enum Problem { NONE, NOT_FOUND, UNREADABLE, NOT_A_SPLAT, CUT_SHORT, EMPTY, TOO_MANY, BAD_VALUES }
enum { NOT_ASKED, REFUSED, READING, READY }

## The one renderer with the compute shaders that sort the Gaussians on the graphics card.
const RENDERER := "forward_plus"
## What the graphics card is reached through. Godot can end on Direct3D 12 instead, and there it calls every card
## with a little memory of its own a discrete one.
const DRIVER := "vulkan"
## As many as the plugin was ever tried with, on the workstation of the owner.
const MOST_GAUSSIANS := 1_000_000

## Whether the switch is on.
var is_on := true
## The name of this program, for the command that starts it in another way.
var program := "hexapod-viewer"

var _state := NOT_ASKED
var _name := ""
var _count := 0
var _why := ""


## Somebody wants the file at `path` shown, in a window drawn with `renderer` through `driver` by a device of the
## type `device`, as RenderingServer names them. Returns whether it is worth reading.
## Only a graphics card of its own will do: on the graphics inside an Intel N5105 the plugin hung the device, which
## ends the program.
func ask(path: String, renderer: String, driver: String, device: RenderingDevice.DeviceType) -> bool:
	_state = NOT_ASKED
	_name = path.replace("\\", "/").get_file()
	_count = 0
	if path.is_empty():
		return false
	if renderer != RENDERER:
		_refuse(Labels.SPLAT_OTHER_RENDERER % [renderer, Labels.SPLAT_COMMAND % [program, RENDERER, path]])
		return false
	if driver != DRIVER:
		_refuse(Labels.SPLAT_OTHER_DRIVER % [driver, DRIVER])
		return false
	if device != RenderingDevice.DEVICE_TYPE_DISCRETE_GPU:
		_refuse(Labels.SPLAT_NO_CARD)
		return false
	return true


## The beginning of the file was read: what is wrong with it, or how many Gaussians it says it has.
## Returns whether to read the rest.
func take_beginning(problem: Problem, count: int) -> bool:
	if problem != Problem.NONE:
		_refuse_file(problem, count)
		return false
	_state = READING
	_count = count
	return true


## The whole file was read, and this many Gaussians came out of it.
func take_whole(problem: Problem, count: int) -> void:
	if problem != Problem.NONE:
		_refuse_file(problem, count)
		return
	_state = READY
	_count = count


## The file is good, and the plugin that draws it did not start.
func take_no_backend() -> void:
	_refuse(Labels.SPLAT_NO_BACKEND)


func is_reading() -> bool:
	return _state == READING


func can_be_switched() -> bool:
	return _state == READY


func is_shown() -> bool:
	return _state == READY and is_on


func words() -> String:
	match _state:
		REFUSED:
			return Labels.SPLAT_NONE % [_name, _why]
		READING:
			return Labels.SPLAT_READING % [_name, _count]
		READY:
			return (Labels.SPLAT_SHOWN if is_on else Labels.SPLAT_HIDDEN) % [_name, _count]
	return Labels.SPLAT_NOT_ASKED


func _refuse(why: String) -> void:
	_state = REFUSED
	_why = why


func _refuse_file(problem: Problem, count: int) -> void:
	var why: String = Labels.SPLAT_PROBLEMS[Problem.find_key(problem)]
	_refuse(why % [count, MOST_GAUSSIANS] if problem == Problem.TOO_MANY else why)

extends RefCounted
## Where the panels are in each layout. A layout moves panels; the commands stay above all of
## them and the servos below, whichever is chosen.

const ROBOT := "robot"
const VIDEO := "video"
const GYRO := "gyro"
const SERVO := "servo"
const TELEMETRY := "telemetry"
const PANELS: Array[String] = [ROBOT, VIDEO, GYRO, SERVO, TELEMETRY]

const DEFAULT := "robot"
const PILOTING := "piloting"
## In the order of the list. `main` stands side by side, `right` is the column beside it and
## `bottom` the row under it. What is in none of them is not shown.
const PRESETS := {
	"robot": {"main": [ROBOT], "right": [VIDEO, GYRO, TELEMETRY], "bottom": [SERVO]},
	"side_by_side": {"main": [ROBOT, VIDEO], "right": [GYRO, TELEMETRY], "bottom": [SERVO]},
	"video": {"main": [VIDEO], "right": [ROBOT, GYRO, TELEMETRY], "bottom": [SERVO]},
	PILOTING: {"main": [VIDEO], "right": [], "bottom": [SERVO, TELEMETRY]},
}


## The one that was chosen, or the default for anything that is no layout.
static func known(preset: Variant) -> String:
	return preset if typeof(preset) == TYPE_STRING and PRESETS.has(preset) else DEFAULT


## {main, right, bottom}. In a narrow window all are under each other in `main`, the servos last.
static func places(preset: String, is_narrow: bool) -> Dictionary:
	var wide: Dictionary = PRESETS[known(preset)]
	if not is_narrow:
		return wide
	var under_each_other: Array = wide["main"] + wide["right"] + wide["bottom"]
	under_each_other.erase(SERVO)
	return {"main": under_each_other + [SERVO], "right": [], "bottom": []}


static func is_shown(preset: String, panel: String) -> bool:
	return places(preset, true)["main"].has(panel)


## Whether a panel has the width of the main area to itself or shares it, and so is large.
static func is_large(preset: String, panel: String) -> bool:
	return PRESETS[known(preset)]["main"].has(panel)

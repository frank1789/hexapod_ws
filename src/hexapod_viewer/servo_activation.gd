extends RefCounted
## How far a servo is asked to go from rest, and which leg it belongs to.
##
## dashboard/joint_degrees counts as the servos do: 0 to 180 degrees with 90 at rest. The
## activation is |angle - 90| / 90, so 0 % is rest and 100 % either end.

const REST_DEGREES := 90.0
const TRAVEL_DEGREES := 90.0
const HIGH_PERCENT := 85.0

const LEGS: Array[String] = ["L_front", "L_mid", "L_back", "R_front", "R_mid", "R_back"]
const PARTS: Array[String] = ["coxa", "femur", "tibia"]
const OTHER := "other"
const JOINT_SUFFIX := "_jnt"


## An angle beyond the ends counts as the end; NAN stays NAN.
static func percent(degrees: float) -> float:
	if not is_finite(degrees):
		return NAN
	return minf(absf(degrees - REST_DEGREES) / TRAVEL_DEGREES, 1.0) * 100.0


static func is_high(value: float) -> bool:
	return value > HIGH_PERCENT


## Leg -> joint -> percent. The six legs are always there, NAN for a joint nobody named; a
## name that is not of the scheme of the URDF goes to OTHER, which is there only then.
static func by_leg(names: PackedStringArray, degrees: PackedFloat64Array) -> Dictionary:
	var legs := {}
	for leg in LEGS:
		legs[leg] = {}
		for part in PARTS:
			legs[leg][part] = NAN
	# Unequal lists cannot say which angle is whose.
	if names.size() != degrees.size():
		return legs
	for i in names.size():
		var bare := names[i].trim_suffix(JOINT_SUFFIX)
		var cut := bare.rfind("_")
		var leg := bare.left(cut)
		var part := bare.substr(cut + 1)
		if names[i].ends_with(JOINT_SUFFIX) and leg in LEGS and part in PARTS:
			legs[leg][part] = percent(degrees[i])
		else:
			legs.get_or_add(OTHER, {})[names[i]] = percent(degrees[i])
	return legs

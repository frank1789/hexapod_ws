extends RefCounted
## How the camera is tilted, from its accelerometer: at rest it feels nothing but gravity,
## which points up in what it reports.
##
## The axes are those of the camera, x to the right, y down, z ahead. Roll is positive with
## the right side down, pitch with the front up.

const GRAVITY := 9.81
# Further off than this share it is being pushed as well, and up is not known.
const TOLERANCE := 0.2


## Roll and pitch in degrees, or null when the camera is being accelerated.
static func tilt(acceleration: Vector3) -> Variant:
	if not acceleration.is_finite() or absf(acceleration.length() / GRAVITY - 1.0) > TOLERANCE:
		return null
	return Vector2(
			rad_to_deg(atan2(-acceleration.x, -acceleration.y)),
			rad_to_deg(atan2(acceleration.z, Vector2(acceleration.x, acceleration.y).length())))

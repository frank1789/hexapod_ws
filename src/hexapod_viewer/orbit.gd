extends RefCounted
## Where one looks at the model from: around it, nearer and further, back again, and along with it.

const TARGET := Vector3(0.0, 0.07, 0.0)
# From behind and the right, so that ahead is up and left is left, as in the walk from above.
const HOME_TURN_DEGREES := -145.0
const HOME_HEIGHT_DEGREES := 32.0
const HOME_DISTANCE := 0.72
const LOWEST_DEGREES := 2.0
const HIGHEST_DEGREES := 89.0
const NEAREST := 0.25
const FURTHEST := 2.0
const VIEW_DEGREES := 35.0
const WIDTH_DEGREES := 46.0
const DEGREES_PER_PIXEL := 0.4
const WHEEL_STEP := 1.1
## The camera goes nearly two thirds of what is left to the robot in this time.
const EASE_S := 0.25
## Nearer than this it is there.
const ARRIVED_M := 0.0002

var turn_degrees := HOME_TURN_DEGREES
var height_degrees := HOME_HEIGHT_DEGREES
var distance := HOME_DISTANCE
## The place on the ground that is looked at.
var centre := Vector3.ZERO


func reset() -> void:
	turn_degrees = HOME_TURN_DEGREES
	height_degrees = HOME_HEIGHT_DEGREES
	distance = HOME_DISTANCE


## Go some of the way to where the robot is, without another turn or distance. Returns whether that
## changed anything.
func follow(place: Vector3, seconds: float) -> bool:
	if centre == place:
		return false
	centre = centre.lerp(place, 1.0 - exp(-maxf(seconds, 0.0) / EASE_S))
	if centre.distance_to(place) < ARRIVED_M:
		centre = place
	return true


## The model follows the pointer.
func drag(pixels: Vector2) -> void:
	turn_degrees = wrapf(turn_degrees - pixels.x * DEGREES_PER_PIXEL, -180.0, 180.0)
	height_degrees = clampf(height_degrees + pixels.y * DEGREES_PER_PIXEL, LOWEST_DEGREES, HIGHEST_DEGREES)


## Above 1 is nearer.
func zoom(times: float) -> void:
	if is_finite(times) and times > 0.0:
		distance = clampf(distance / times, NEAREST, FURTHEST)


## From top to bottom, in degrees. The robot is wider than it is high, so a narrow place sees
## more above and below it and does not cut its feet off.
static func field_of_view(size: Vector2) -> float:
	if size.x <= 0.0 or size.y <= 0.0:
		return VIEW_DEGREES
	return maxf(VIEW_DEGREES, rad_to_deg(2.0 * atan(tan(deg_to_rad(WIDTH_DEGREES / 2.0)) * size.y / size.x)))


## Of the camera. A turn of 0 looks from ahead, above 0 from the left.
func view() -> Transform3D:
	var turn := deg_to_rad(turn_degrees)
	var height := deg_to_rad(height_degrees)
	var from := Vector3(cos(height) * cos(turn), sin(height), -cos(height) * sin(turn))
	var target := centre + TARGET
	return Transform3D(Basis.IDENTITY, target + from * distance).looking_at(target)

extends "res://test/suite.gd"

const Attitude := preload("res://attitude.gd")
const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const JsonValues := preload("res://json_values.gd")

const G := Attitude.GRAVITY
const TOLERANCE := 0.05


func test_level() -> void:
	check_equal(Attitude.tilt(Vector3(0, -G, 0)), Vector2.ZERO, "level")


func test_which_way_is_positive() -> void:
	# The right side down: up is then to the left of the camera, against its x axis.
	check((Attitude.tilt(Vector3(-1, -G, 0)) as Vector2).x > 0, "right side down")
	# The front up: up is then partly ahead.
	check((Attitude.tilt(Vector3(0, -G, 1)) as Vector2).y > 0, "front up")


# Recorded for a roll of 10 and a pitch of 5 degrees.
func test_the_recorded_sample() -> void:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("accel.json"))["data"]
	var tilt: Vector2 = Attitude.tilt(JsonValues.axes(data))
	check(absf(tilt.x - 10.0) < TOLERANCE, "roll %.2f" % tilt.x)
	check(absf(tilt.y - 5.0) < TOLERANCE, "pitch %.2f" % tilt.y)


func test_says_nothing_while_it_is_pushed_or_falls() -> void:
	check(Attitude.tilt(Vector3.ZERO) == null, "falling")
	check(Attitude.tilt(Vector3(0, -1.5 * G, 0)) == null, "pushed")
	check(Attitude.tilt(Vector3(NAN, -G, 0)) == null, "no number")

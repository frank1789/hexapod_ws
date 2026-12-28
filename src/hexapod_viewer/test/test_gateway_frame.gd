extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")

# What src/hexapod_gateway/test/test_wire.cpp writes into the recorded frames.
const STAMP_NS := 1798406513123456789


func test_recorded_hello() -> void:
	var hello := GatewayFrame.parse_text(Fixtures.text("hello.json"))
	check(GatewayFrame.is_hello(hello), "a hello")
	check_equal(GatewayFrame.channels_of(hello), {1: "colour"}, "channels")


func test_recorded_hud() -> void:
	var message := GatewayFrame.parse_text(Fixtures.text("hud.json"))
	check(not GatewayFrame.is_hello(message), "no hello")
	check_equal(message.get("topic"), "hud", "topic")
	check_equal(message.get("data"), {"text": "ARMED\nSERVOS READY\n640x480 · 30 Hz\nTRIPOD"}, "data")


func test_recorded_status() -> void:
	var message := GatewayFrame.parse_text(Fixtures.text("status.json"))
	check_equal(message.get("topic"), "status", "topic")
	var data: Dictionary = message.get("data", {})
	check_equal(data.size(), 10, "fields")
	check(is_equal_approx(data["camera_age_s"], 0.033), "camera_age_s")
	check(data["motion_enabled_age_s"] == -1, "never heard")
	check(data["camera_width"] == 640, "camera_width")


func test_recorded_picture() -> void:
	var picture := GatewayFrame.parse_picture(Fixtures.bytes("colour.bin"))
	check_equal(picture.get("channel"), 1, "channel")
	check_equal(picture.get("stamp_ns"), STAMP_NS, "stamp")
	check_equal(picture.get("jpeg"), Fixtures.bytes("sample.jpg"), "the JPEG, unchanged")


func test_refuses_text_that_is_no_object() -> void:
	for text in ["", "{", "[1]", "7", "null", "garbage"]:
		check_equal(GatewayFrame.parse_text(text), {}, text)


func test_refuses_another_protocol() -> void:
	check(not GatewayFrame.is_hello({"type": "hello", "protocol": 2.0, "topics": []}), "a later version")
	check(not GatewayFrame.is_hello({"type": "hello", "protocol": 1.0}), "no topics")
	check(not GatewayFrame.is_hello({}), "empty")
	check_equal(GatewayFrame.channels_of({"type": "hello", "protocol": 1.0, "topics": [7, {}]}), {}, "odd topics")
	var later := Fixtures.bytes("colour.bin")
	later[0] = 2
	check_equal(GatewayFrame.parse_picture(later), {}, "a later picture")


func test_refuses_a_picture_without_bytes() -> void:
	check_equal(GatewayFrame.parse_picture(PackedByteArray()), {}, "empty")
	check_equal(GatewayFrame.parse_picture(Fixtures.bytes("colour.bin").slice(0, 12)), {}, "a header alone")

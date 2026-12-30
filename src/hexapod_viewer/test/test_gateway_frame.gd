extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const Labels := preload("res://labels.gd")

# What src/hexapod_gateway/test/test_wire.cpp writes into the recorded frames.
const STAMP_NS := 1798406513123456789
const TEXT_FEEDS := ["hud", "status", "motion", "joints", "gait", "track", "obstacles", "gyro", "accel", "arm_ticket", "joypad", "pose_source", "gait_defaults", "log"]


func test_recorded_hello() -> void:
	var hello := GatewayFrame.parse_text(Fixtures.text("hello.json"))
	check(GatewayFrame.is_hello(hello), "a hello")
	check_equal(GatewayFrame.channels_of(hello), {1: "colour", 2: "depth", 3: "infrared"}, "channels")
	var sources := GatewayFrame.sources_of(hello)
	check_equal(sources.keys(), ["colour"] + TEXT_FEEDS + ["depth", "infrared"], "feeds")
	check_equal(sources["gyro"], "/d455/gyro/sample", "a source")


func test_every_text_feed_has_a_recorded_message() -> void:
	for feed: String in TEXT_FEEDS:
		var message := GatewayFrame.parse_text(Fixtures.text(feed + ".json"))
		check_equal(message.get("topic"), feed, "topic")
		check(typeof(message.get("data")) == TYPE_DICTIONARY, "%s has data" % feed)


# So that a gateway may carry more, and a later one other things, without a new protocol.
func test_ignores_feeds_and_fields_it_does_not_know() -> void:
	var hello := GatewayFrame.parse_text(Fixtures.text("hello.json"))
	hello["later"] = {"what": "ever"}
	hello["topics"].append({"name": "smell", "kind": "text", "source": "/smell", "unit": "ppm"})
	hello["topics"].append({"name": "thermal", "kind": "picture", "source": "/thermal", "channel": 9.0})
	check(GatewayFrame.is_hello(hello), "still a hello")
	check_equal(GatewayFrame.channels_of(hello), {1: "colour", 2: "depth", 3: "infrared", 9: "thermal"}, "channels")


func test_recorded_optional_pictures() -> void:
	var hello := GatewayFrame.parse_text(Fixtures.text("hello.json"))
	var optional := GatewayFrame.optional_pictures_of(hello)
	check_equal(optional.keys(), ["depth", "infrared"], "not the colour one")
	check_equal(optional["depth"], {"near_m": 0.3, "far_m": 4.0, "aligned_to": "colour"}, "the ends of the colours, and where it lies")
	check(is_nan(optional["infrared"]["near_m"]), "which grey does not have")
	check_equal(optional["infrared"]["aligned_to"], "colour", "and it lies over the colour picture as well")
	hello["topics"] = [
		{"name": "a", "channel": 2.0}, {"name": "b", "channel": 3.0, "optional": "yes"}, 7.0,
		{"name": "c", "channel": 4.0, "optional": false}, {"name": "hud", "optional": true},
		{"name": "d", "channel": 5.0, "optional": true, "near_m": "0.3", "aligned_to": 1.0},
	]
	check_equal(GatewayFrame.optional_pictures_of(hello).keys(), ["d"], "only what says so, and is a picture")
	check(is_nan(GatewayFrame.optional_pictures_of(hello)["d"]["near_m"]), "a distance that is none")
	check_equal(GatewayFrame.optional_pictures_of(hello)["d"]["aligned_to"], "", "a name that is none")
	var before_layers := GatewayFrame.parse_text(Fixtures.text("hello_without_commands.json"))
	check_equal(GatewayFrame.optional_pictures_of(before_layers), {}, "an older gateway")


func test_a_source_that_is_no_text_is_left_out() -> void:
	var topics := [{"name": "hud", "source": 5.0}, {"name": 5.0, "source": "/x"}, 7, {"name": "status", "source": "/s"}]
	check_equal(GatewayFrame.sources_of({"type": "hello", "protocol": 1.0, "topics": topics}), {"status": "/s"}, "sources")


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


func test_recorded_step() -> void:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("gait.json"))["data"]
	check_equal([data["step_length"], data["step_height"]], [0.06, 0.03], "the step in use")
	check_equal([data["step_length_min"], data["step_length_max"]], [0.02, 0.1], "the lengths it takes")
	check_equal([data["step_height_min"], data["step_height_max"]], [0.02, 0.05], "the heights it takes")


# A number of JSON would lose its last digits here.
func test_recorded_arm_ticket() -> void:
	var data: Dictionary = GatewayFrame.parse_text(Fixtures.text("arm_ticket.json"))["data"]
	check_equal(data, {"ticket": "13835058055282163713", "valid_ms": 1000.0}, "data")


func test_recorded_picture() -> void:
	var picture := GatewayFrame.parse_picture(Fixtures.bytes("colour.bin"))
	check_equal(picture.get("channel"), 1, "channel")
	check_equal(picture.get("stamp_ns"), STAMP_NS, "stamp")
	check_equal(picture.get("jpeg"), Fixtures.bytes("sample.jpg"), "the JPEG, unchanged")
	for case in [["depth", 2], ["infrared", 3]]:
		picture = GatewayFrame.parse_picture(Fixtures.bytes(case[0] + ".bin"))
		check_equal([picture["channel"], picture["stamp_ns"]], [case[1], STAMP_NS], case[0])
		check_equal(picture["jpeg"], Fixtures.bytes("sample_%s.jpg" % case[0]), "the JPEG of the " + case[0])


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


func test_refuses_a_hello_of_the_wrong_types() -> void:
	for type: Variant in [5.0, null, {}, [], true]:
		check(not GatewayFrame.is_hello({"type": type, "protocol": 1.0, "topics": []}), "type %s" % [type])
	for protocol: Variant in ["1", null, {}, [], true, 1.5]:
		check(not GatewayFrame.is_hello({"type": "hello", "protocol": protocol, "topics": []}), "protocol %s" % [protocol])
	for topics: Variant in ["colour", null, {}, 1.0]:
		check(not GatewayFrame.is_hello({"type": "hello", "protocol": 1.0, "topics": topics}), "topics %s" % [topics])


# Taken as a hello, it would connect and then show no picture, without a word.
func test_refuses_a_channel_that_is_no_byte() -> void:
	for channel: Variant in [{}, null, "1", [], true, -1.0, 256.0, 1.5]:
		var hello := {"type": "hello", "protocol": 1.0, "topics": [{"name": "colour", "channel": channel}]}
		check(not GatewayFrame.is_hello(hello), "channel %s" % [channel])
		check_equal(GatewayFrame.channels_of(hello), {}, "channels of %s" % [channel])
	for name: Variant in [5.0, null, {}]:
		var hello := {"type": "hello", "protocol": 1.0, "topics": [{"name": name, "channel": 1.0}]}
		check(not GatewayFrame.is_hello(hello), "name %s" % [name])


func test_the_sign_of_life_is_no_hello_and_no_message() -> void:
	var message := GatewayFrame.parse_text(Fixtures.text("alive.json"))
	check_equal(message.get("type"), "alive", "type")
	# A double holds a time since 1970 to a quarter of a microsecond.
	check(absf(message.get("stamp_ns") - float(STAMP_NS)) < 1000.0, "the clock, within a microsecond")
	check(not message.has("topic"), "no topic")
	check(not GatewayFrame.is_hello(message), "no hello")


func test_refuses_a_picture_without_bytes() -> void:
	check_equal(GatewayFrame.parse_picture(PackedByteArray()), {}, "empty")
	check_equal(GatewayFrame.parse_picture(Fixtures.bytes("colour.bin").slice(0, 12)), {}, "a header alone")


func test_recorded_offers_of_commands() -> void:
	var offered := GatewayFrame.commands_of(GatewayFrame.parse_text(Fixtures.text("hello.json")))
	check_equal(offered["types"].keys(), ["stop", "arm", "gait_settings", "servo_speed"], "types")
	var walk: Dictionary = offered["types"]["gait_settings"]
	check_equal([walk["gaits"], walk["speed_min"], walk["speed_max"]], [["tripod", "ripple", "wave"], 0.05, 2.0], "bounds")
	check_equal(walk["fields"], ["gait", "speed", "step_length", "step_height"], "fields")
	for case in [["hello_without_commands", ""], ["hello_commands_off", "commands_off"], ["hello_to_strangers", "address_not_allowed"]]:
		var hello := GatewayFrame.parse_text(Fixtures.text(case[0] + ".json"))
		check(GatewayFrame.is_hello(hello), "%s is a hello" % case[0])
		check_equal(GatewayFrame.commands_of(hello), {"reason": case[1], "types": {}}, case[0])


func test_odd_offers_are_none() -> void:
	for odd: Variant in [null, 7.0, "all", [], {}, {"allowed": 1.0}, {"allowed": "yes", "types": [{"name": "arm"}]},
			{"allowed": true}, {"allowed": true, "types": {}}, {"allowed": true, "types": [7.0, {}, {"name": 5.0}]},
			{"allowed": false, "types": [{"name": "arm"}]}]:
		var hello := {"type": "hello", "protocol": 1.0, "topics": [], "commands": odd}
		check_equal(GatewayFrame.commands_of(hello)["types"], {}, "%s" % [odd])


func test_recorded_commands_are_what_the_viewer_can_write() -> void:
	for line in Fixtures.text("commands.jsonl").split("\n"):
		var frame := GatewayFrame.parse_text(line)
		check(typeof(frame.get("type")) == TYPE_STRING and frame["id"] == int(frame["id"]), line)


func test_recorded_answers() -> void:
	var lines := Fixtures.text("answers.jsonl").split("\n")
	check_equal(lines.size(), 19, "answers")
	var reasons := {}
	for line in lines:
		var answer := GatewayFrame.answer_of(GatewayFrame.parse_text(line))
		check(not answer.is_empty(), line)
		check_equal(answer["is_accepted"], answer["reason"].is_empty(), "either accepted or a reason: " + line)
		if not answer["is_accepted"]:
			reasons[answer["reason"]] = true
			check(Labels.REFUSALS.has(answer["reason"]), "words for " + answer["reason"])
	check_equal(reasons.size(), Labels.REFUSALS.size(), "every reason was recorded")
	check_equal(GatewayFrame.answer_of(GatewayFrame.parse_text(lines[4]))["id"], -1, "an id nobody could read")
	check_equal(GatewayFrame.answer_of(GatewayFrame.parse_text(lines[13]))["detail"], "no valid pose is arriving", "detail")


func test_other_frames_are_no_answers() -> void:
	for frame in ["alive.json", "hud.json", "hello.json"]:
		check_equal(GatewayFrame.answer_of(GatewayFrame.parse_text(Fixtures.text(frame))), {}, frame)
	check_equal(GatewayFrame.answer_of({"type": "answer", "id": "7", "result": 5.0})["is_accepted"], false, "odd types")

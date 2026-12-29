extends RefCounted
## Takes the frames of the gateway apart: version 1 of doc/gateway-protocol.md.
##
## The recorded frames of src/hexapod_gateway/test/fixtures test this file and the C++
## that writes them, so the two cannot drift apart unnoticed.

const JsonValues := preload("res://json_values.gd")

const PROTOCOL := 1
const PICTURE_HEADER_SIZE := 12
# The channel is one byte of the header.
const LARGEST_CHANNEL := 255


## The JSON object of a text frame; empty for anything else.
static func parse_text(text: String) -> Dictionary:
	var json := JSON.new()
	if json.parse(text) != OK or typeof(json.data) != TYPE_DICTIONARY:
		return {}
	return json.data


## The pictures a hello announces, as channel number -> name. Empty unless it is a hello
## of this version. What it does not know, it ignores.
static func channels_of(hello: Dictionary) -> Dictionary:
	var channels := {}
	for topic: Variant in hello["topics"] if is_hello(hello) else []:
		if typeof(topic) == TYPE_DICTIONARY and topic.has("channel"):
			channels[int(topic["channel"])] = topic["name"]
	return channels


## The pictures of a hello that come only when they are asked for, as name -> how far the ends
## of its colours are and which picture it lies over exactly, {near_m, far_m, aligned_to}. NAN,
## and an empty text, where the gateway does not say.
static func optional_pictures_of(hello: Dictionary) -> Dictionary:
	var pictures := {}
	for topic: Variant in hello["topics"] if is_hello(hello) else []:
		if typeof(topic) != TYPE_DICTIONARY or not topic.has("channel"):
			continue
		if typeof(topic.get("optional")) == TYPE_BOOL and topic["optional"]:
			pictures[topic["name"]] = {
				"near_m": JsonValues.number(topic, "near_m"), "far_m": JsonValues.number(topic, "far_m"),
				"aligned_to": JsonValues.text(topic, "aligned_to"),
			}
	return pictures


## Where the feeds of a hello come from, as name -> ROS topic.
static func sources_of(hello: Dictionary) -> Dictionary:
	var sources := {}
	for topic: Variant in hello["topics"] if is_hello(hello) else []:
		if (
			typeof(topic) == TYPE_DICTIONARY
			and typeof(topic.get("name")) == TYPE_STRING
			and typeof(topic.get("source")) == TYPE_STRING
		):
			sources[topic["name"]] = topic["source"]
	return sources


## What this client may ask of the robot: {reason, types}. `types` is command -> its bounds,
## and empty when it may ask nothing; then `reason` says why, in the word of the gateway. An
## older gateway says nothing about commands, and has an empty reason.
static func commands_of(hello: Dictionary) -> Dictionary:
	var types := {}
	var said: Variant = hello.get("commands") if is_hello(hello) else null
	if typeof(said) != TYPE_DICTIONARY:
		return {"reason": "", "types": types}
	var is_allowed: bool = typeof(said.get("allowed")) == TYPE_BOOL and said["allowed"]
	if is_allowed and typeof(said.get("types")) == TYPE_ARRAY:
		for type: Variant in said["types"]:
			if typeof(type) == TYPE_DICTIONARY and typeof(type.get("name")) == TYPE_STRING:
				types[type["name"]] = type
	return {"reason": JsonValues.text(said, "reason"), "types": types}


## The answer to a command as {id, command, is_accepted, reason, detail}; empty for any other
## frame. The id is -1 when the gateway could not read the one it was sent.
static func answer_of(message: Dictionary) -> Dictionary:
	if JsonValues.text(message, "type") != "answer":
		return {}
	var id := JsonValues.number(message, "id")
	return {
		"id": -1 if is_nan(id) else int(id),
		"command": JsonValues.text(message, "command"),
		"is_accepted": JsonValues.text(message, "result") == "accepted",
		"reason": JsonValues.text(message, "reason"),
		"detail": JsonValues.text(message, "detail"),
	}


## Whether it is a hello of this version, every type in it the right one. GDScript stops at
## a comparison of, say, a number with a text, so the type is always asked first.
static func is_hello(message: Dictionary) -> bool:
	return (
		_says_hello(message)
		and _is_whole(message.get("protocol"))
		and message["protocol"] == PROTOCOL
		and typeof(message.get("topics")) == TYPE_ARRAY
		and message["topics"].all(_is_topic)
	)


## A hello of a gateway that is older or newer than this viewer.
static func is_hello_of_another_protocol(message: Dictionary) -> bool:
	return _says_hello(message) and _is_whole(message.get("protocol")) and message["protocol"] != PROTOCOL


static func _says_hello(message: Dictionary) -> bool:
	return typeof(message.get("type")) == TYPE_STRING and message["type"] == "hello"


# A picture nobody could be shown would otherwise be ignored without a word.
static func _is_topic(topic: Variant) -> bool:
	if typeof(topic) != TYPE_DICTIONARY or not topic.has("channel"):
		return true
	var channel: Variant = topic["channel"]
	return _is_whole(channel) and channel >= 0 and channel <= LARGEST_CHANNEL and typeof(topic.get("name")) == TYPE_STRING


## JSON knows one kind of number, which the engine reads as a float.
static func _is_whole(value: Variant) -> bool:
	return typeof(value) == TYPE_INT or (typeof(value) == TYPE_FLOAT and value == floor(value))


## A binary frame as {channel, stamp_ns, jpeg}; empty when it is none of this version.
static func parse_picture(frame: PackedByteArray) -> Dictionary:
	if frame.size() <= PICTURE_HEADER_SIZE or frame.decode_u8(0) != PROTOCOL:
		return {}
	return {
		"channel": frame.decode_u8(1),
		"stamp_ns": frame.decode_s64(4),
		"jpeg": frame.slice(PICTURE_HEADER_SIZE),
	}

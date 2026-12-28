extends RefCounted
## Takes the frames of the gateway apart: version 1 of doc/gateway-protocol.md.
##
## The recorded frames of src/hexapod_gateway/test/fixtures test this file and the C++
## that writes them, so the two cannot drift apart unnoticed.

const PROTOCOL := 1
const PICTURE_HEADER_SIZE := 12


## The JSON object of a text frame; empty for anything else.
static func parse_text(text: String) -> Dictionary:
	var json := JSON.new()
	if json.parse(text) != OK or typeof(json.data) != TYPE_DICTIONARY:
		return {}
	return json.data


## The pictures a hello announces, as channel number -> name. Empty unless it is a hello
## of this version.
static func channels_of(hello: Dictionary) -> Dictionary:
	var channels := {}
	for topic: Variant in hello["topics"] if is_hello(hello) else []:
		if typeof(topic) == TYPE_DICTIONARY and topic.has("channel"):
			channels[int(topic["channel"])] = str(topic.get("name", ""))
	return channels


static func is_hello(message: Dictionary) -> bool:
	return (
		message.get("type") == "hello"
		and message.get("protocol") == PROTOCOL
		and typeof(message.get("topics")) == TYPE_ARRAY
	)


## A binary frame as {channel, stamp_ns, jpeg}; empty when it is none of this version.
static func parse_picture(frame: PackedByteArray) -> Dictionary:
	if frame.size() <= PICTURE_HEADER_SIZE or frame.decode_u8(0) != PROTOCOL:
		return {}
	return {
		"channel": frame.decode_u8(1),
		"stamp_ns": frame.decode_s64(4),
		"jpeg": frame.slice(PICTURE_HEADER_SIZE),
	}

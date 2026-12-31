extends RefCounted
## The WebSocket to the gateway. Listens, and tries again whenever it is lost. What it sends
## is a command it is given: it repeats none and keeps none for later. For a change of the walk,
## and for no other command, walk_requests.gd does, for two seconds at most. And which of the
## optional pictures it wants, which is between it and the gateway.
##
## Mostly nothing is sent, so a machine at the other end that vanished without a word is
## not noticed by TCP. A link on which nothing at all arrives is therefore given up. The
## gateway says every other second that it is alive, so quiet topics are not that.

## `age_ms` as GatewayClock.age_ms() has it; NAN when the frame does not say when it left.
signal message_arrived(topic: String, data: Dictionary, age_ms: float)
signal picture_arrived(name: String, jpeg: PackedByteArray, stamp_ns: int)
## To a command of this link, see GatewayFrame.answer_of().
signal answer_arrived(answer: Dictionary)

enum State { WAITING, CONNECTING, CONNECTED }

const Backoff := preload("res://backoff.gd")
const GatewayClock := preload("res://gateway_clock.gd")
const GatewayFrame := preload("res://gateway_frame.gd")
const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")

const SILENCE_LIMIT_MS := 10000
# One picture must fit; the engine's own 64 KiB would drop the larger ones.
const INBOUND_BUFFER_SIZE := 4 * 1024 * 1024
const NOT_SENT := -1

var state := State.WAITING
## Why the last attempt ended, for the person who waits.
var problem := ""
## The clock of this gateway, told by its frames.
var clock := GatewayClock.new()
## What may be asked of the robot here, see GatewayFrame.commands_of(); empty without a hello.
var commands := {}

var _url := ""
var _peer: WebSocketPeer
var _backoff := Backoff.new()
var _retry_at_ms := 0
var _heard_at_ms := 0
var _channels := {}
var _sources := {}
var _optional := {}
# The optional pictures this connection was asked for.
var _watched := {}
# Goes on counting when the link is lost, so no answer is taken for that to another command.
var _last_id := 0


## Leave the gateway there may be, and go to this one at the next poll.
func open(url: String) -> void:
	_drop()
	_url = url
	_backoff.reset()
	_retry_at_ms = 0
	problem = ""


## The ROS topic a feed comes from, as the hello said; empty when it did not.
func source_of(feed: String) -> String:
	return _sources.get(feed, "")


## Ask for something the hello offered. Returns the id its answer will carry, or NOT_SENT: a
## gateway that did not offer it may be one that throws it away without a word.
func ask(command: String, fields := {}) -> int:
	if state != State.CONNECTED or not commands["types"].has(command):
		return NOT_SENT
	return _send(command, fields)


## Whether the hello announced this picture as one that has to be asked for.
func offers(feed: String) -> bool:
	return _optional.has(feed)


## What the hello says of an optional picture, see GatewayFrame.optional_pictures_of().
func about(feed: String) -> Dictionary:
	return _optional.get(feed, {})


func is_watching(feed: String) -> bool:
	return _watched.has(feed)


## Have an optional picture sent, or no longer. Can be said again and again: a frame goes out
## only when it changes something. No command of the robot, so `commands` is not asked.
func watch(feed: String, is_wanted: bool) -> void:
	if not offers(feed) or is_watching(feed) == is_wanted:
		return
	if _send("watch" if is_wanted else "unwatch", {"topic": feed}) == NOT_SENT:
		return
	if is_wanted:
		_watched[feed] = true
	else:
		_watched.erase(feed)


func _send(type: String, fields: Dictionary) -> int:
	var frame := {"type": type, "id": _last_id + 1}
	frame.merge(fields)
	if _peer.send_text(JSON.stringify(frame)) != OK:
		return NOT_SENT
	_last_id += 1
	return _last_id


## Call once per rendered frame. Emits the signals.
func poll(now_ms: int) -> void:
	if _url.is_empty():
		return
	if _peer == null:
		if now_ms >= _retry_at_ms:
			_connect(now_ms)
		return
	_peer.poll()
	match _peer.get_ready_state():
		WebSocketPeer.STATE_OPEN:
			# A handler may open another gateway, which takes this peer away.
			while _peer != null and _peer.get_available_packet_count() > 0:
				_heard_at_ms = now_ms
				_take(_peer.get_packet(), _peer.was_string_packet(), now_ms)
		WebSocketPeer.STATE_CLOSED:
			# The engine does not say whether nobody was there or a 403 or 503 came back.
			_retry_later(now_ms, Labels.NO_ANSWER_OR_REFUSED if state == State.CONNECTING else Labels.CONNECTION_LOST)
			return
	if _peer != null and now_ms - _heard_at_ms >= SILENCE_LIMIT_MS:
		_retry_later(now_ms, _what_was_silent())


func _connect(now_ms: int) -> void:
	_peer = WebSocketPeer.new()
	_peer.inbound_buffer_size = INBOUND_BUFFER_SIZE
	_heard_at_ms = now_ms
	state = State.CONNECTING
	if _peer.connect_to_url(_url) != OK:
		_retry_later(now_ms, Labels.NOT_AN_ADDRESS)


func _take(packet: PackedByteArray, is_text: bool, now_ms: int) -> void:
	if state != State.CONNECTED:
		_take_hello(GatewayFrame.parse_text(packet.get_string_from_utf8()) if is_text else {}, now_ms)
		return
	if not is_text:
		var picture := GatewayFrame.parse_picture(packet)
		if _channels.has(picture.get("channel")):
			picture_arrived.emit(_channels[picture["channel"]], picture["jpeg"], picture["stamp_ns"])
		return
	# The sign of life of the gateway goes no further: it brought the time, and itself.
	var message := GatewayFrame.parse_text(packet.get_string_from_utf8())
	clock.heard(str(message.get("topic", message.get("type"))), message.get("stamp_ns"), now_ms)
	if typeof(message.get("topic")) == TYPE_STRING and typeof(message.get("data")) == TYPE_DICTIONARY:
		var stamp_ns := JsonValues.number(message, "stamp_ns")
		var age_ms := clock.age_ms(int(stamp_ns), now_ms) if is_finite(stamp_ns) else NAN
		message_arrived.emit(message["topic"], message["data"], age_ms)
		return
	var answer := GatewayFrame.answer_of(message)
	if not answer.is_empty():
		answer_arrived.emit(answer)


## The first frame of a connection. Anything else than a hello ends it, and says why.
func _take_hello(message: Dictionary, now_ms: int) -> void:
	if GatewayFrame.is_hello(message):
		_channels = GatewayFrame.channels_of(message)
		_sources = GatewayFrame.sources_of(message)
		_optional = GatewayFrame.optional_pictures_of(message)
		commands = GatewayFrame.commands_of(message)
		clock.reset()
		_backoff.reset()
		problem = ""
		state = State.CONNECTED
	elif GatewayFrame.is_hello_of_another_protocol(message):
		_retry_later(now_ms, Labels.OTHER_PROTOCOL)
	else:
		_retry_later(now_ms, Labels.NO_GATEWAY)


func _what_was_silent() -> String:
	if state == State.CONNECTED:
		return Labels.FELL_SILENT
	if _peer.get_ready_state() == WebSocketPeer.STATE_OPEN:
		return Labels.NO_HELLO
	return Labels.NO_ANSWER


func _retry_later(now_ms: int, reason: String) -> void:
	_drop()
	problem = reason
	_retry_at_ms = now_ms + _backoff.next_ms()


func _drop() -> void:
	if _peer != null:
		_peer.close()
	_peer = null
	_channels = {}
	_optional = {}
	_watched = {}
	commands = {}
	state = State.WAITING

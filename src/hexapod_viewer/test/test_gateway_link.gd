extends "res://test/suite.gd"
## The link against a server in this process. The clock is made up: ten seconds of silence
## take no time.

const Fixtures := preload("res://test/fixtures.gd")
const GatewayLink := preload("res://gateway_link.gd")

const LIMIT_MS := GatewayLink.SILENCE_LIMIT_MS
const PATIENCE_MS := 3000
# In every recorded frame, see test_wire.cpp of the gateway.
const STAMP_NS := 1798406513123456789
# In arm_ticket.json: more than a number of JSON would carry unharmed.
const TICKET := "13835058055282163713"
const STAMP_MS := 1798406513123.456789
# Together far beyond the limit, each a second within it.
const BEATS := 4
const BEAT_EVERY_MS := LIMIT_MS - 1000


## A server of one client that says what a test tells it to.
class FakeGateway:
	extends RefCounted
	var _listener := TCPServer.new()
	var _peer := WebSocketPeer.new()
	var heard := []

	func _init() -> void:
		_listener.listen(0, "127.0.0.1")

	func url() -> String:
		return "ws://127.0.0.1:%d/ws" % _listener.get_local_port()

	func poll() -> void:
		if _listener.is_connection_available():
			_peer.accept_stream(_listener.take_connection())
		_peer.poll()
		while _peer.get_available_packet_count() > 0:
			heard.append(_peer.get_packet().get_string_from_utf8())

	func is_open() -> bool:
		return _peer.get_ready_state() == WebSocketPeer.STATE_OPEN

	func say(text: String) -> void:
		_peer.send_text(text)

	func show(picture: PackedByteArray) -> void:
		_peer.send(picture)


func test_the_hello_connects() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	gateway.say(Fixtures.text("hello.json"))
	check(_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED), "connected")
	check_equal(link.problem, "", "problem")


func test_a_gateway_that_only_says_it_is_alive_is_kept() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var heard := []
	link.message_arrived.connect(func(topic: String, _data: Dictionary, _age_ms: float) -> void: heard.append(topic))
	gateway.say(Fixtures.text("hello.json"))
	_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED)
	var now := 0
	for beat in BEATS:
		now += BEAT_EVERY_MS
		gateway.say(Fixtures.text("alive.json"))
		check(_until(gateway, link, now, func() -> bool: return link._heard_at_ms == now), "beat %d heard" % beat)
		check_equal(link.state, GatewayLink.State.CONNECTED, "state after beat %d" % beat)
	check_equal(heard, [], "nothing the window would show")
	link.poll(now + LIMIT_MS)
	check_equal(link.state, GatewayLink.State.WAITING, "state after real silence")
	check_equal(link.problem, "the gateway fell silent", "problem")


func test_tells_the_clock_and_the_sources() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	gateway.say(Fixtures.text("hello.json"))
	_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED)
	check_equal(link.source_of("hud"), "/dashboard/hud", "source")
	check_equal(link.source_of("smell"), "", "one it did not name")
	check(is_nan(link.clock.clock_ms(0)), "no clock before the first stamp")
	gateway.say(Fixtures.text("alive.json"))
	_until(gateway, link, 0, func() -> bool: return not is_nan(link.clock.clock_ms(0)))
	check(absf(link.clock.clock_ms(0) - STAMP_MS) < 1.0, "the clock of the frame")


# The clock is learnt from the frames themselves, so the first is as young as it can be.
func test_says_how_old_a_message_is() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var ages := []
	link.message_arrived.connect(func(_topic: String, _data: Dictionary, age_ms: float) -> void: ages.append(age_ms))
	gateway.say(Fixtures.text("hello.json"))
	gateway.say(Fixtures.text("motion.json"))
	_until(gateway, link, 0, func() -> bool: return ages.size() == 1)
	gateway.say(Fixtures.text("motion.json"))
	_until(gateway, link, 700, func() -> bool: return ages.size() == 2)
	gateway.say('{"topic":"motion","data":{"enabled":false}}')
	_until(gateway, link, 700, func() -> bool: return ages.size() == 3)
	check_equal(ages.size(), 3, "all arrived")
	check(absf(ages[0]) < 1.0, "the first")
	check(absf(ages[1] - 700) < 1.0, "the same stamp 700 ms later")
	check(is_nan(ages[2]), "without a stamp")


func test_hands_on_the_stamp_of_a_picture() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var stamps := []
	link.picture_arrived.connect(func(_name: String, _jpeg: PackedByteArray, stamp_ns: int) -> void: stamps.append(stamp_ns))
	gateway.say(Fixtures.text("hello.json"))
	gateway.show(Fixtures.bytes("colour.bin"))
	_until(gateway, link, 0, func() -> bool: return not stamps.is_empty())
	check_equal(stamps, [STAMP_NS], "stamps")


func test_says_that_nobody_answered() -> void:
	# It accepts the connection and never the WebSocket.
	var listener := TCPServer.new()
	listener.listen(0, "127.0.0.1")
	var link := GatewayLink.new()
	link.open("ws://127.0.0.1:%d/ws" % listener.get_local_port())
	link.poll(0)
	link.poll(LIMIT_MS)
	check_equal(link.state, GatewayLink.State.WAITING, "state")
	check_equal(link.problem, "no answer", "problem")


# What the gateway does with 403 and 503. The engine does not say which.
func test_says_that_it_was_refused() -> void:
	var listener := TCPServer.new()
	listener.listen(0, "127.0.0.1")
	var link := GatewayLink.new()
	link.open("ws://127.0.0.1:%d/ws" % listener.get_local_port())
	var visitor: StreamPeerTCP = null
	var deadline := Time.get_ticks_msec() + PATIENCE_MS
	while link.problem.is_empty() and Time.get_ticks_msec() < deadline:
		link.poll(0)
		if visitor == null and listener.is_connection_available():
			visitor = listener.take_connection()
			visitor.put_data("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\n\r\n".to_ascii_buffer())
		OS.delay_msec(1)
	check(visitor != null, "it came")
	check_equal(link.problem, "no answer, or refused", "problem")


func test_says_that_no_hello_came() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	link.poll(LIMIT_MS)
	check_equal(link.state, GatewayLink.State.WAITING, "state")
	check_equal(link.problem, "connected, but no hello came", "problem")


func test_a_first_frame_that_is_no_hello_is_named() -> void:
	for frame in [
		"garbage",
		'{"type":5}',
		'{"type":"alive"}',
		'{"type":"hello","protocol":"1","topics":[]}',
		'{"type":"hello","protocol":1,"topics":[{"name":"colour","channel":{}}]}',
		'{"type":"hello","protocol":1,"topics":[{"name":"colour","channel":null}]}',
	]:
		check_equal(_problem_after(frame), "what answers there is no gateway", frame)


func test_another_protocol_is_named() -> void:
	check_equal(
			_problem_after('{"type":"hello","protocol":2,"topics":[]}'),
			"the gateway speaks another protocol: update this viewer", "problem")


func test_odd_frames_after_the_hello_change_nothing() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var heard := []
	link.message_arrived.connect(func(topic: String, _data: Dictionary, _age_ms: float) -> void: heard.append(topic))
	gateway.say(Fixtures.text("hello.json"))
	for frame in ["garbage", '{"type":5}', '{"type":null}', '{"topic":"hud","data":7}', '{"topic":5,"data":{}}']:
		gateway.say(frame)
	gateway.say('{"topic":"last","data":{}}')
	check(_until(gateway, link, 0, func() -> bool: return "last" in heard), "the last one arrived")
	check_equal(heard, ["last"], "heard")
	check_equal(link.state, GatewayLink.State.CONNECTED, "state")


func test_a_command_is_asked_once_and_its_answer_handed_on() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var answers := []
	link.answer_arrived.connect(func(answer: Dictionary) -> void: answers.append(answer))
	check_equal(link.ask("stop"), GatewayLink.NOT_SENT, "before the hello")
	gateway.say(Fixtures.text("hello.json"))
	_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED)
	check_equal(link.ask("stop"), 1, "id of the first")
	check_equal(link.ask("gait_settings", {"gait": "wave", "speed": 0.5}), 2, "id of the second")
	check_equal(link.ask("servo_speed", {"interval_ms": 200}), 3, "id of the third")
	check_equal(link.ask("arm", {"ticket": TICKET}), 4, "id of the fourth")
	check_equal(link.ask("goal"), GatewayLink.NOT_SENT, "what the hello did not offer")
	_until(gateway, link, 0, func() -> bool: return gateway.heard.size() == 4)
	check_equal(gateway.heard, [
		'{"id":1,"type":"stop"}', '{"gait":"wave","id":2,"speed":0.5,"type":"gait_settings"}',
		'{"id":3,"interval_ms":200,"type":"servo_speed"}', '{"id":4,"ticket":"%s","type":"arm"}' % TICKET,
	], "what was sent, whole numbers as whole numbers")
	gateway.say('{"type":"answer","id":1,"command":"stop","result":"accepted","detail":"stopped"}')
	_until(gateway, link, 0, func() -> bool: return not answers.is_empty())
	check_equal(answers.size(), 1, "one answer")
	check_equal([answers[0]["id"], answers[0]["is_accepted"]], [1, true], "it")


# The recorded frames are what the gateway is tested with, so the two agree on them.
func test_asks_for_a_layer_once_and_for_no_other() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	var pictures := []
	link.picture_arrived.connect(func(name: String, _jpeg: PackedByteArray, _stamp_ns: int) -> void: pictures.append(name))
	link.watch("depth", true)
	check(not link.is_watching("depth"), "before the hello there is nobody to ask")
	# Commands are off there: a layer is no command.
	gateway.say(Fixtures.text("hello_commands_off.json"))
	_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED)
	check_equal(link.about("depth"), {"near_m": 0.3, "far_m": 4.0, "aligned_to": "colour"}, "what is said of it")
	link.watch("depth", false)
	link.watch("colour", true)
	link.watch("smell", true)
	for time in 3:
		link.watch("depth", true)
	check(link.is_watching("depth") and not link.is_watching("colour"), "watching")
	link.watch("depth", false)
	link.watch("infrared", true)
	_until(gateway, link, 0, func() -> bool: return gateway.heard.size() == 3)
	var expected := Array(Fixtures.text("watch.jsonl").split("\n")).map(JSON.parse_string)
	check_equal(gateway.heard.map(JSON.parse_string), expected, "what was sent")
	gateway.show(Fixtures.bytes("infrared.bin"))
	_until(gateway, link, 0, func() -> bool: return not pictures.is_empty())
	check_equal(pictures, ["infrared"], "what came")


# The next connection knows nothing of it. The window says again what it wants, see main.gd.
func test_a_lost_connection_watches_nothing() -> void:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	gateway.say(Fixtures.text("hello.json"))
	_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED)
	link.watch("depth", true)
	link.poll(LIMIT_MS)
	check_equal([link.is_watching("depth"), link.offers("depth"), link.about("depth")], [false, false, {}], "after it")


# Such a gateway throws a command away without a word: a stop would only seem to be sent.
func test_nothing_is_sent_to_a_gateway_that_does_not_offer_it() -> void:
	for hello in ["hello_without_commands.json", "hello_commands_off.json", "hello_to_strangers.json"]:
		var gateway := FakeGateway.new()
		var link := _opened(gateway)
		gateway.say(Fixtures.text(hello))
		check(_until(gateway, link, 0, func() -> bool: return link.state == GatewayLink.State.CONNECTED), "%s connects" % hello)
		for command in ["stop", "arm", "gait_settings", "servo_speed"]:
			check_equal(link.ask(command), GatewayLink.NOT_SENT, "%s after %s" % [command, hello])


func _opened(gateway: FakeGateway) -> GatewayLink:
	var link := GatewayLink.new()
	link.open(gateway.url())
	check(_until(gateway, link, 0, func() -> bool:
		return gateway.is_open() and link._peer.get_ready_state() == WebSocketPeer.STATE_OPEN), "opened")
	return link


func _problem_after(first_frame: String) -> String:
	var gateway := FakeGateway.new()
	var link := _opened(gateway)
	gateway.say(first_frame)
	_until(gateway, link, 0, func() -> bool: return not link.problem.is_empty())
	return link.problem


## Poll both ends, the link at the made up time, until it is so or patience ends.
func _until(gateway: FakeGateway, link: GatewayLink, now_ms: int, condition: Callable) -> bool:
	var deadline := Time.get_ticks_msec() + PATIENCE_MS
	while not condition.call():
		if Time.get_ticks_msec() > deadline:
			return false
		gateway.poll()
		link.poll(now_ms)
		OS.delay_msec(1)
	return true

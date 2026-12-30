extends "res://test/suite.gd"
## What is sent when, with a clock of its own.

const WalkRequests := preload("res://walk_requests.gd")

const START_MS := 50000
const FRAME_MS := 16
const ACCEPTED := {"is_accepted": true, "reason": "", "detail": ""}
const TOO_MANY := {"is_accepted": false, "reason": "rate_limited", "detail": ""}


# As the gateway counts: it holds one second's worth and fills up at its rate.
class Allowance:
	var left := 10.0
	var _at_ms := START_MS

	func take(now_ms: int) -> bool:
		left = minf(10.0, left + 10.0 * (now_ms - _at_ms) / 1000.0)
		_at_ms = now_ms
		if left < 1.0:
			return false
		left -= 1.0
		return true


func test_the_first_goes_at_once_and_the_next_no_sooner_than_allowed() -> void:
	var requests := WalkRequests.new()
	check(not requests.is_due(START_MS), "nothing to send")
	requests.wish({"speed": 0.5}, START_MS)
	check(requests.is_due(START_MS), "at once")
	_send(requests, 1, START_MS)
	requests.take_answer(_answer(1, ACCEPTED))
	requests.wish({"speed": 0.6}, START_MS + 1)
	check(not requests.is_due(START_MS + WalkRequests.APART_MS - 1), "too soon")
	check(requests.is_due(START_MS + WalkRequests.APART_MS), "in time")


func test_the_newest_takes_the_place_of_the_one_that_waits() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	_send(requests, 1, START_MS)
	for speed: float in [0.6, 0.7, 0.8]:
		requests.wish({"speed": speed}, START_MS + 10)
	requests.wish({"step_length": 0.05}, START_MS + 10)
	requests.take_answer(_answer(1, ACCEPTED))
	check_equal(_send(requests, 2, START_MS + 200), {"speed": 0.8, "step_length": 0.05}, "one frame, and no 0.6 or 0.7")
	check(not requests.is_due(START_MS + 1000), "nothing is left")


func test_the_last_goes_when_the_finger_lifts() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	_send(requests, 1, START_MS)
	requests.wish({"speed": 0.6}, START_MS + 1)
	check(not requests.is_due(START_MS + 1), "while it is dragged")
	check(requests.is_due(START_MS + 1, true), "without waiting for the time or the answer")
	check_equal(_send(requests, 2, START_MS + 1), {"speed": 0.6}, "the last")
	check(not requests.is_due(START_MS + 2, true), "once")


func test_a_slow_link_gets_one_at_a_time() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	_send(requests, 1, START_MS)
	requests.wish({"speed": 0.6}, START_MS + 500)
	check(not requests.is_due(START_MS + 500), "the first has no answer yet")
	check(requests.is_due(START_MS + WalkRequests.ANSWER_LIMIT_MS), "nor will it have one")
	requests.take_answer(_answer(1, ACCEPTED))
	check(requests.is_due(START_MS + 501), "now it has")


func test_what_came_too_soon_goes_again() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5, "step_length": 0.05}, START_MS)
	_send(requests, 1, START_MS)
	requests.wish({"speed": 0.6}, START_MS + 20)
	check(requests.take_answer(_answer(1, TOO_MANY)), "no news for anybody")
	check_equal(_send(requests, 2, START_MS + 200), {"speed": 0.6, "step_length": 0.05}, "but not over a newer one")
	requests.wish({"speed": 0.7}, START_MS + 210)
	_send(requests, 3, START_MS + 210)
	requests.take_answer(_answer(2, TOO_MANY))
	check_equal(_send(requests, 4, START_MS + 400), {"step_length": 0.05}, "nor over a newer one that was sent")


func test_any_other_refusal_is_final() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	_send(requests, 1, START_MS)
	check(not requests.take_answer(_answer(1, {"is_accepted": false, "reason": "out_of_range", "detail": ""})), "to be shown")
	check(requests.is_settled() and not requests.is_due(START_MS + 1000), "not sent again")
	check(not requests.take_answer(_answer(9, TOO_MANY)), "the answer to an arm")


# A page in the background does not run. What it still had must not reach a robot that somebody
# else uses by the time it is looked at again.
func test_what_waited_too_long_is_dropped() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	_send(requests, 1, START_MS)
	requests.wish({"speed": 0.6}, START_MS + 10)
	check(not requests.drop_late(START_MS + 9 + WalkRequests.KEPT_MS), "in time")
	check(requests.drop_late(START_MS + 10 + WalkRequests.KEPT_MS), "too late")
	check(not requests.is_due(START_MS + 60000, true), "gone")
	check(not requests.drop_late(START_MS + 60000), "and said once")


func test_refusals_do_not_go_on_for_ever() -> void:
	var requests := WalkRequests.new()
	requests.wish({"speed": 0.5}, START_MS)
	var id := 0
	for now_ms in range(START_MS, START_MS + 10000, FRAME_MS):
		requests.drop_late(now_ms)
		if requests.is_due(now_ms):
			id += 1
			_send(requests, id, now_ms)
			requests.take_answer(_answer(id, TOO_MANY))
	check(id > 5 and id <= WalkRequests.KEPT_MS / WalkRequests.APART_MS + 1, "%d times" % id)
	check(requests.is_settled(), "given up")


# Ten seconds of a slider that moves in every frame, on links of different speed.
func test_a_long_drag_stays_within_what_the_gateway_takes() -> void:
	for delay_ms: int in [0, 5, 80, 300, 900]:
		var requests := WalkRequests.new()
		var allowance := Allowance.new()
		var coming := []
		var sent := 0
		var refused := 0
		var robot := {}
		var last := {}
		var least_left := 10.0
		var end := START_MS + 10000
		for now_ms in range(START_MS, end + 3000, FRAME_MS):
			while not coming.is_empty() and coming[0][0] <= now_ms:
				requests.take_answer(coming.pop_front()[1])
			var is_last := now_ms <= end and now_ms + FRAME_MS > end
			if now_ms <= end:
				last = {"speed": float(now_ms)}
				requests.wish(last, now_ms)
			if requests.is_due(now_ms, is_last):
				sent += 1
				var fields := _send(requests, sent, now_ms)
				var is_taken := allowance.take(now_ms)
				least_left = minf(least_left, allowance.left)
				refused += 0 if is_taken else 1
				if is_taken:
					robot.merge(fields, true)
				coming.append([now_ms + delay_ms, _answer(sent, ACCEPTED if is_taken else TOO_MANY)])
		check_equal([refused, robot], [0, last], "answers after %d ms: none refused, and the last arrived" % delay_ms)
		check(sent <= 81, "%d sent in ten seconds" % sent)
		check(sent >= 10000 / maxi(delay_ms + 2 * FRAME_MS, WalkRequests.APART_MS + FRAME_MS), "%d sent, no fewer than the link lets through" % sent)
		check(least_left >= 7.0, "an arm in between is taken: %.1f left" % least_left)


# Whoever else commands uses up what all viewers share, or the rate was set lower.
func test_the_last_value_arrives_through_refusals() -> void:
	var requests := WalkRequests.new()
	var robot := {}
	var id := 0
	for now_ms in range(START_MS, START_MS + 3000, FRAME_MS):
		if now_ms <= START_MS + 1000:
			requests.wish({"speed": float(now_ms)}, now_ms)
		if requests.is_due(now_ms, now_ms > START_MS + 1000 and now_ms <= START_MS + 1000 + FRAME_MS):
			id += 1
			var fields := _send(requests, id, now_ms)
			var is_taken := id % 4 == 0
			if is_taken:
				robot = fields
			requests.take_answer(_answer(id, ACCEPTED if is_taken else TOO_MANY))
	check_equal(robot, {"speed": float(START_MS + 1000 - 1000 % FRAME_MS)}, "the last")
	check(requests.is_settled(), "and nothing is left")


func _send(requests: WalkRequests, id: int, now_ms: int) -> Dictionary:
	var fields := requests.take(now_ms)
	requests.note_sent(fields, id, now_ms)
	return fields


func _answer(id: int, answer: Dictionary) -> Dictionary:
	return answer.merged({"id": id})

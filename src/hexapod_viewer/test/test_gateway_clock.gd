extends "res://test/suite.gd"

const GatewayClock := preload("res://gateway_clock.gd")

const NS_PER_MS := 1000000
## What the gateway's clock says when ours says 0: decades apart, as they are.
const AHEAD_MS := 1798406513000
const TRANSIT_MS := 5
const TOLERANCE_MS := 1.0


## A frame that left at `sent_ms` of our clock and arrived so much later.
func _frame(clock: GatewayClock, sent_ms: int, transit_ms: int) -> void:
	clock.heard(float((AHEAD_MS + sent_ms) * NS_PER_MS), sent_ms + transit_ms)


func _stamp(taken_ms: int) -> int:
	return (AHEAD_MS + taken_ms) * NS_PER_MS


func test_knows_nothing_before_the_first_frame() -> void:
	var clock := GatewayClock.new()
	check(is_nan(clock.clock_ms(0)), "clock")
	check(is_nan(clock.age_ms(_stamp(0), 0)), "age")


func test_ignores_a_stamp_that_is_none() -> void:
	var clock := GatewayClock.new()
	for stamp: Variant in [null, "1", {}, []]:
		clock.heard(stamp, 0)
	check(is_nan(clock.clock_ms(0)), "clock")


func test_tells_the_age_whatever_our_own_clock_says() -> void:
	var clock := GatewayClock.new()
	_frame(clock, 1000, TRANSIT_MS)
	check(absf(clock.age_ms(_stamp(1000), 1300) - 300) <= TRANSIT_MS + TOLERANCE_MS, "300 ms old")
	check(absf(clock.age_ms(_stamp(1000), 9000) - 8000) <= TRANSIT_MS + TOLERANCE_MS, "and it ages by itself")


# The frames of a client that reads too slowly all arrive late. That must show.
func test_a_late_frame_does_not_make_an_old_picture_young() -> void:
	const LATE_MS := 10000
	var clock := GatewayClock.new()
	_frame(clock, 0, TRANSIT_MS)
	for second in 60:
		_frame(clock, second * 1000, LATE_MS)
	var now := 60 * 1000 + LATE_MS
	var age := clock.age_ms(_stamp(now - LATE_MS), now)
	check(absf(age - LATE_MS) <= TRANSIT_MS + 10.0, "got %.1f" % age)


func test_a_faster_frame_corrects_a_slow_first_one() -> void:
	var clock := GatewayClock.new()
	_frame(clock, 0, 2000)
	_frame(clock, 3000, TRANSIT_MS)
	check(absf(clock.age_ms(_stamp(3000), 3000 + TRANSIT_MS)) <= TOLERANCE_MS, "young again")


# Ours gains 50 ms in a thousand seconds: without the leak pictures would look old one day.
func test_follows_a_clock_that_drifts() -> void:
	const DRIFT := 0.00005
	var clock := GatewayClock.new()
	var ours := 0
	for minute in 600:
		ours = minute * 60000
		clock.heard(float(roundi(AHEAD_MS + ours * (1.0 - DRIFT)) * NS_PER_MS), ours)
	var now_there := roundi(AHEAD_MS + ours * (1.0 - DRIFT))
	check(absf(clock.age_ms(now_there * NS_PER_MS, ours)) < 10.0, "after ten hours: %.1f" % clock.age_ms(now_there * NS_PER_MS, ours))


func test_reset_forgets() -> void:
	var clock := GatewayClock.new()
	_frame(clock, 0, 0)
	clock.reset()
	check(is_nan(clock.clock_ms(0)), "clock")

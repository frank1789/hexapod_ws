extends "res://test/suite.gd"

const GatewayClock := preload("res://gateway_clock.gd")
const PictureState := preload("res://picture_state.gd")

const FEED := "hud"
const NS_PER_MS := 1000000
## What the gateway's clock says when ours says 0: decades apart, as they are.
const AHEAD_MS := 1798406513000
const TRANSIT_MS := 5
const TOLERANCE_MS := 1.0


## A frame that left at `sent_ms` of our clock and arrived so much later.
func _frame(clock: GatewayClock, sent_ms: int, transit_ms: int) -> void:
	clock.heard(FEED, float((AHEAD_MS + sent_ms) * NS_PER_MS), sent_ms + transit_ms)


func _stamp(taken_ms: int) -> int:
	return (AHEAD_MS + taken_ms) * NS_PER_MS


func test_knows_nothing_before_the_first_frame() -> void:
	var clock := GatewayClock.new()
	check(is_nan(clock.clock_ms(0)), "clock")
	check(is_nan(clock.age_ms(_stamp(0), 0)), "age")


func test_ignores_a_stamp_that_is_none() -> void:
	var clock := GatewayClock.new()
	for stamp: Variant in [null, "1", {}, []]:
		clock.heard(FEED, stamp, 0)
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
		clock.heard(FEED, float(roundi(AHEAD_MS + ours * (1.0 - DRIFT)) * NS_PER_MS), ours)
	var now_there := roundi(AHEAD_MS + ours * (1.0 - DRIFT))
	check(absf(clock.age_ms(now_there * NS_PER_MS, ours)) < 10.0, "after ten hours: %.1f" % clock.age_ms(now_there * NS_PER_MS, ours))


# The camera and the gateway on one machine, whose clock is set back by two seconds.
func test_a_clock_set_back_does_not_make_a_live_picture_old() -> void:
	const STEP_MS := 2000
	var clock := GatewayClock.new()
	for i in 10:
		_frame(clock, i * 100, TRANSIT_MS)
	for i in range(10, 15):
		clock.heard(FEED, float(_stamp(i * 100 - STEP_MS)), i * 100 + TRANSIT_MS)
	var age := clock.age_ms(_stamp(1400 - STEP_MS), 1400 + TRANSIT_MS)
	check(absf(age) <= TRANSIT_MS + TOLERANCE_MS, "got %.1f" % age)
	check_equal(PictureState.of(age, 0, false), PictureState.LIVE, "state")
	check(absf(clock.clock_ms(1405) - (AHEAD_MS + 1400 - STEP_MS)) <= TOLERANCE_MS, "and the clock on show follows")


func test_a_clock_set_forward_is_followed_at_once() -> void:
	const STEP_MS := 3600000
	var clock := GatewayClock.new()
	_frame(clock, 0, TRANSIT_MS)
	clock.heard(FEED, float(_stamp(100 + STEP_MS)), 100 + TRANSIT_MS)
	var age := clock.age_ms(_stamp(100 + STEP_MS), 100 + TRANSIT_MS)
	check(absf(age) <= TOLERANCE_MS, "got %.1f" % age)


# A client that was held up gets the newest frame of each feed, in the order of the feeds and
# not of the stamps. That is no clock set back, and must not hide how late they are.
func test_another_feed_with_an_older_stamp_is_no_step() -> void:
	const LATE_MS := 3000
	var clock := GatewayClock.new()
	_frame(clock, 0, TRANSIT_MS)
	_frame(clock, 2000, LATE_MS)
	clock.heard("alive", float(_stamp(500)), 2000 + LATE_MS)
	var age := clock.age_ms(_stamp(2000), 2000 + LATE_MS)
	check(absf(age - LATE_MS) <= TRANSIT_MS + TOLERANCE_MS, "got %.1f" % age)


# It cannot be told from a picture that is old, and that is what it is taken for.
func test_a_camera_whose_clock_is_behind_is_not_live() -> void:
	const BEHIND_MS := 1500
	var clock := GatewayClock.new()
	_frame(clock, 1000, TRANSIT_MS)
	var age := clock.age_ms(_stamp(1000 - BEHIND_MS), 1000 + TRANSIT_MS)
	check(absf(age - BEHIND_MS) <= TRANSIT_MS + TOLERANCE_MS, "got %.1f" % age)
	check_equal(PictureState.of(age, 0, false), PictureState.NOT_LIVE, "state")


func test_reset_forgets() -> void:
	var clock := GatewayClock.new()
	_frame(clock, 0, 0)
	clock.reset()
	check(is_nan(clock.clock_ms(0)), "clock")

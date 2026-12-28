extends "res://test/suite.gd"

const Fixtures := preload("res://test/fixtures.gd")
const GatewayClock := preload("res://gateway_clock.gd")
const PictureFeed := preload("res://picture_feed.gd")
const PictureState := preload("res://picture_state.gd")

const NOW_MS := 5000
const NS_PER_MS := 1000000


func _clock() -> GatewayClock:
	var clock := GatewayClock.new()
	clock.heard("alive", NOW_MS * NS_PER_MS, NOW_MS)
	return clock


func test_only_the_newest_is_decoded() -> void:
	var feed := PictureFeed.new()
	check(feed.take() == null, "nothing came")
	feed.offer(Fixtures.bytes("sample.jpg"), 0, NOW_MS)
	feed.offer(Fixtures.bytes("sample_depth.jpg"), 0, NOW_MS)
	check_equal(feed.take().get_size(), Vector2i(32, 24), "the second")
	check(feed.take() == null, "once")
	check_equal([feed.arrived, feed.shown], [2, 1], "counted")


func test_what_is_skipped_is_not_decoded_and_still_says_that_it_comes() -> void:
	var feed := PictureFeed.new()
	feed.offer(Fixtures.bytes("sample.jpg"), NOW_MS * NS_PER_MS, NOW_MS)
	feed.skip()
	check(feed.take() == null, "gone")
	check_equal([feed.arrived, feed.shown], [1, 0], "counted")
	check_equal(feed.state(NOW_MS, _clock()), PictureState.LIVE, "state")


func test_an_old_one_is_not_live() -> void:
	var feed := PictureFeed.new()
	check_equal(feed.state(NOW_MS, _clock()), PictureState.NO_DATA, "never")
	check(is_nan(feed.age_ms(NOW_MS, _clock())), "no age")
	feed.offer(Fixtures.bytes("sample_depth.jpg"), (NOW_MS - 1500) * NS_PER_MS, NOW_MS)
	check(absf(feed.age_ms(NOW_MS, _clock()) - 1500.0) < 1.0, "age")
	check_equal(feed.state(NOW_MS, _clock()), PictureState.NOT_LIVE, "it came late")


func test_unreadable_until_a_good_one_comes() -> void:
	var feed := PictureFeed.new()
	feed.offer("no picture".to_utf8_buffer(), 0, NOW_MS)
	check(feed.take() == null, "nothing to show")
	check_equal(feed.state(NOW_MS, GatewayClock.new()), PictureState.UNREADABLE, "state")
	feed.offer(Fixtures.bytes("sample_infrared.jpg"), 0, NOW_MS)
	check(feed.take() != null, "a good one")
	check_equal(feed.state(NOW_MS, GatewayClock.new()), PictureState.LIVE, "state after it")


func test_what_was_forgotten_begins_again() -> void:
	var feed := PictureFeed.new()
	feed.offer(Fixtures.bytes("sample_depth.jpg"), 0, NOW_MS)
	feed.forget()
	check(feed.take() == null, "nothing waits")
	check_equal(feed.state(NOW_MS, GatewayClock.new()), PictureState.NO_DATA, "as if it never came")


func test_the_rate_is_of_what_was_shown() -> void:
	var feed := PictureFeed.new()
	feed.measure(NOW_MS)
	for number in 5:
		feed.offer(Fixtures.bytes("sample_depth.jpg"), 0, NOW_MS)
		feed.take()
	feed.offer(Fixtures.bytes("sample_depth.jpg"), 0, NOW_MS)
	feed.measure(NOW_MS + 500)
	check_equal(feed.rate_hz, 0.0, "too soon to say")
	feed.measure(NOW_MS + PictureFeed.RATE_EVERY_MS)
	check_equal(feed.rate_hz, 5.0, "rate")

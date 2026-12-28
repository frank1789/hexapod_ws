extends "res://test/suite.gd"

const PictureState := preload("res://picture_state.gd")

const LIVE_MS := PictureState.LIVE_LIMIT_MS
const GONE_MS := PictureState.AgedValue.LIMIT_MS
const NEVER := -1


func test_a_picture_older_than_a_second_is_not_live() -> void:
	check_equal(LIVE_MS, 1000, "the limit the documents name")
	check_equal(PictureState.of(LIVE_MS, 0, false), PictureState.LIVE, "at the limit")
	check_equal(PictureState.of(LIVE_MS + 1, 0, false), PictureState.NOT_LIVE, "it arrives, but late")


func test_a_silent_camera_is_not_live_whatever_the_age_says() -> void:
	check_equal(PictureState.of(NAN, 0, false), PictureState.LIVE, "no clock yet")
	check_equal(PictureState.of(NAN, LIVE_MS + 1, false), PictureState.NOT_LIVE, "no clock and no picture")
	check_equal(PictureState.of(0.0, GONE_MS - 1, false), PictureState.NOT_LIVE, "just before it is gone")
	check_equal(PictureState.of(0.0, GONE_MS, false), PictureState.NO_DATA, "gone")
	check_equal(PictureState.of(NAN, NEVER, false), PictureState.NO_DATA, "never")


func test_unreadable() -> void:
	check_equal(PictureState.of(0.0, 0, true), PictureState.UNREADABLE, "arriving")
	check_equal(PictureState.of(0.0, GONE_MS, true), PictureState.NO_DATA, "gone since")


# The camera may be on another machine, whose clock may be wrong.
func test_an_age_from_the_future_is_unknown() -> void:
	check(PictureState.is_known(-50.0), "within what two machines differ by")
	check(not PictureState.is_known(-5000.0), "five seconds ahead")
	check(not PictureState.is_known(NAN), "no clock")
	check_equal(PictureState.of(-5000.0, 0, false), PictureState.LIVE, "it arrives")

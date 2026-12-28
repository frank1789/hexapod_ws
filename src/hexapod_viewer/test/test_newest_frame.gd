extends "res://test/suite.gd"

const NewestFrame := preload("res://newest_frame.gd")


func test_empty_gives_nothing() -> void:
	check(NewestFrame.new().take() == null, "nothing was offered")


func test_only_the_newest_is_taken() -> void:
	var frames := NewestFrame.new()
	for number in [1, 2, 3]:
		frames.offer(number)
	check_equal(frames.take(), 3, "the newest")
	check_equal(frames.skipped(), 2, "the two before it")


func test_a_frame_is_taken_once() -> void:
	var frames := NewestFrame.new()
	frames.offer(1)
	frames.take()
	check(frames.take() == null, "it was taken already")


func test_a_taken_frame_does_not_count_as_skipped() -> void:
	var frames := NewestFrame.new()
	frames.offer(1)
	frames.take()
	frames.offer(2)
	check_equal(frames.skipped(), 0, "skipped")
	check_equal(frames.take(), 2, "the next one")

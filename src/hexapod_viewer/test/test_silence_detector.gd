extends "res://test/suite.gd"

const SilenceDetector := preload("res://silence_detector.gd")


func test_never_heard_is_silent() -> void:
	var detector := SilenceDetector.new(2000)
	check(detector.is_silent(0), "at the start")
	check(detector.is_silent(50), "shortly after it")


func test_silent_from_the_limit_on() -> void:
	var detector := SilenceDetector.new(2000)
	detector.heard(1000)
	check(not detector.is_silent(1000), "just heard")
	check(not detector.is_silent(2999), "a millisecond before the limit")
	check(detector.is_silent(3000), "at the limit")


func test_heard_at_time_zero_counts() -> void:
	var detector := SilenceDetector.new(2000)
	detector.heard(0)
	check(not detector.is_silent(1), "heard at zero")


func test_comes_back() -> void:
	var detector := SilenceDetector.new(2000)
	detector.heard(0)
	check(detector.is_silent(5000), "gone")
	detector.heard(5000)
	check(not detector.is_silent(5001), "back")

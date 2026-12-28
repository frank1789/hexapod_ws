extends "res://test/suite.gd"

const TimeWindow := preload("res://time_window.gd")

const WINDOW_MS := 1000
const CAPACITY := 4


func _filled(count: int, every_ms: int) -> TimeWindow:
	var window := TimeWindow.new(WINDOW_MS, CAPACITY)
	for i in count:
		window.add(Vector3(i, 0, 0), i * every_ms)
	return window


func _firsts(window: TimeWindow) -> Array:
	return range(window.size()).map(func(i: int) -> int: return int(window.value_at(i).x))


func test_keeps_the_order() -> void:
	var window := _filled(3, 10)
	check_equal(_firsts(window), [0, 1, 2], "values")
	check_equal(window.time_at(2), 20, "time of the newest")


func test_the_oldest_goes_when_it_is_full() -> void:
	check_equal(_firsts(_filled(6, 10)), [2, 3, 4, 5], "after one and a half rounds")


func test_forgets_what_left_the_window() -> void:
	var window := _filled(4, 400)
	window.trim(1200)
	check_equal(_firsts(window), [1, 2, 3], "at 1200, and 200 is as old as is allowed at 1200")
	window.trim(1401)
	check_equal(_firsts(window), [2, 3], "a moment later the next one goes")
	window.trim(99999)
	check_equal(window.size(), 0, "all")
	window.add(Vector3(9, 0, 0), 100000)
	check_equal(_firsts(window), [9], "and starts again")

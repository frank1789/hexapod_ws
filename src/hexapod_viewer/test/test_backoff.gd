extends "res://test/suite.gd"

const Backoff := preload("res://backoff.gd")


func test_doubles_up_to_the_limit() -> void:
	var backoff := Backoff.new()
	var waits: Array[int] = []
	for i in 7:
		waits.append(backoff.next_ms())
	check_equal(waits, [500, 1000, 2000, 4000, 8000, 8000, 8000] as Array[int], "waits")


func test_starts_again_after_a_success() -> void:
	var backoff := Backoff.new()
	backoff.next_ms()
	backoff.next_ms()
	backoff.reset()
	check_equal(backoff.next_ms(), 500, "after the reset")

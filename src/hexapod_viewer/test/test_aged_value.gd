extends "res://test/suite.gd"

const AgedValue := preload("res://aged_value.gd")

const HEARD_MS := 1000
const LIMIT_MS := AgedValue.LIMIT_MS


func test_never_heard_is_nothing() -> void:
	check(AgedValue.new().fresh(0) == null, "at the start")
	check(AgedValue.new().fresh(HEARD_MS) == null, "later")


func test_an_old_one_is_nothing() -> void:
	check_equal(LIMIT_MS, 5000, "the limit the documents name")
	var value := AgedValue.new()
	value.take(7.5, HEARD_MS)
	check_equal(value.fresh(HEARD_MS), 7.5, "just heard")
	check_equal(value.fresh(HEARD_MS + LIMIT_MS - 1), 7.5, "a millisecond before the limit")
	check(value.fresh(HEARD_MS + LIMIT_MS) == null, "at the limit")
	value.take(8.5, HEARD_MS + LIMIT_MS)
	check_equal(value.fresh(HEARD_MS + LIMIT_MS), 8.5, "back")


func test_a_shorter_limit() -> void:
	var value := AgedValue.new()
	value.take(true, HEARD_MS)
	check_equal(value.fresh(HEARD_MS + 999, 1000), true, "within")
	check(value.fresh(HEARD_MS + 1000, 1000) == null, "beyond")

extends "res://test/suite.gd"

const JsonValues := preload("res://json_values.gd")


func test_a_number_or_nothing() -> void:
	check_equal(JsonValues.number({"a": 1.5}, "a"), 1.5, "a number")
	for value: Variant in ["1", null, [], {}, true]:
		check(is_nan(JsonValues.number({"a": value}, "a")), "%s" % [value])
	check(is_nan(JsonValues.number({}, "a")), "missing")


func test_lists() -> void:
	check_equal(JsonValues.numbers({"a": [1.0, 2.0]}, "a"), PackedFloat64Array([1.0, 2.0]), "numbers")
	var holed := JsonValues.numbers({"a": [1.0, null]}, "a")
	check(holed.size() == 2 and is_nan(holed[1]), "a null keeps its place")
	check_equal(JsonValues.numbers({"a": 5.0}, "a"), PackedFloat64Array(), "no list")
	check_equal(JsonValues.texts({"a": ["x", "y"]}, "a"), PackedStringArray(["x", "y"]), "texts")
	check_equal(JsonValues.texts({"a": ["x", 5.0]}, "a"), PackedStringArray(), "one is no text")
	check_equal(JsonValues.texts({}, "a"), PackedStringArray(), "missing")


func test_axes() -> void:
	check_equal(JsonValues.axes({"x": 1.0, "y": 2.0, "z": 3.0}), Vector3(1, 2, 3), "whole")
	check(JsonValues.axes({"x": 1.0, "y": 2.0}) == null, "one missing")
	check(JsonValues.axes({"x": 1.0, "y": null, "z": 3.0}) == null, "one not finite")

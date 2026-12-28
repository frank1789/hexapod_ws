extends RefCounted
## What a test file extends. Every method whose name starts with test_ is one test.

var checks := 0
var failures := PackedStringArray()


func check(condition: bool, what: String) -> void:
	checks += 1
	if not condition:
		failures.append(what)


func check_equal(actual: Variant, expected: Variant, what: String) -> void:
	check(typeof(actual) == typeof(expected) and actual == expected, "%s: got %s, expected %s" % [what, actual, expected])

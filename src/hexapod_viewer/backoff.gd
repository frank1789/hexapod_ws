extends RefCounted
## How long to wait before the next attempt: twice as long each time, up to a limit.

const FIRST_MS := 500
const LONGEST_MS := 8000

var _next_ms := FIRST_MS


func next_ms() -> int:
	var wait := _next_ms
	_next_ms = mini(_next_ms * 2, LONGEST_MS)
	return wait


func reset() -> void:
	_next_ms = FIRST_MS

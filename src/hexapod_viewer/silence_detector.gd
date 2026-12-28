extends RefCounted
## Says whether a topic has gone silent. Times are milliseconds of any clock that does
## not jump; the caller passes them in, so that a test needs no waiting.

const NEVER := -1

var _limit_ms: int
var _heard_at_ms := NEVER


func _init(limit_ms: int) -> void:
	_limit_ms = limit_ms


func heard(now_ms: int) -> void:
	_heard_at_ms = now_ms


## True for a topic never heard, too: nothing has arrived either way.
func is_silent(now_ms: int) -> bool:
	return _heard_at_ms == NEVER or now_ms - _heard_at_ms >= _limit_ms

extends RefCounted
## A value and when it came. An old one is no value: it is not handed out any more.

## Past this a reading is shown as "not available".
const LIMIT_MS := 5000

var _value: Variant = null
var _heard_at_ms := 0


func take(value: Variant, now_ms: int) -> void:
	_value = value
	_heard_at_ms = now_ms


## The value, or null when none came or it is too old.
func fresh(now_ms: int, limit_ms := LIMIT_MS) -> Variant:
	return _value if now_ms - _heard_at_ms < limit_ms else null

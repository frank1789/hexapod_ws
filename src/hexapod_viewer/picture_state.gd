extends RefCounted
## Whether the picture on the screen may look live, and how old it is.

enum { LIVE, NOT_LIVE, NO_DATA, UNREADABLE }

const LIVE_LIMIT_MS := 1000
# Two machines agree on the time to some milliseconds. A picture from further in the future
# than this says that they do not, and its age means nothing. A camera whose clock is behind
# cannot be told from a picture that is old, so then a live one says NOT LIVE: the safe mistake.
const CLOCKS_AGREE_MS := 200

const AgedValue := preload("res://aged_value.gd")


## `age_ms` by the clocks of the robot, NAN when unknown; `silent_ms` since the last picture
## arrived here, below zero when none ever did.
static func of(age_ms: float, silent_ms: int, unreadable: bool) -> int:
	if silent_ms < 0 or silent_ms >= AgedValue.LIMIT_MS:
		return NO_DATA
	if unreadable:
		return UNREADABLE
	if silent_ms > LIVE_LIMIT_MS or (is_known(age_ms) and age_ms > LIVE_LIMIT_MS):
		return NOT_LIVE
	return LIVE


static func is_known(age_ms: float) -> bool:
	return not is_nan(age_ms) and age_ms >= -CLOCKS_AGREE_MS

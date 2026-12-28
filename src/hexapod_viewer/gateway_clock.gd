extends RefCounted
## What the clock of the gateway says now, from the stamps of what it sent.
##
## The clock of the machine this runs on is not asked: a tablet may be minutes off. Every
## text frame says when it left the gateway, so clock minus arrival is how far that clock is
## ahead of our ticks, less the time the frame was on its way. The largest difference seen
## belongs to the frame that travelled fastest, and is the one kept: a frame that waited in a
## full buffer changes nothing, and the pictures that waited with it show their age.
##
## Nothing here can measure how long that fastest frame took, so an age is too small by it.

## The kept difference shrinks by this share of the time, or two clocks that drift apart
## would one day make every picture look old.
const LEAK := 0.0001
const NS_PER_MS := 1e6

var _ahead_ms := NAN
var _kept_at_ms := 0


func heard(stamp_ns: Variant, now_ms: int) -> void:
	if typeof(stamp_ns) != TYPE_FLOAT and typeof(stamp_ns) != TYPE_INT:
		return
	var ahead := float(stamp_ns) / NS_PER_MS - now_ms
	_ahead_ms = ahead if is_nan(_ahead_ms) else maxf(_ahead_ms - LEAK * (now_ms - _kept_at_ms), ahead)
	_kept_at_ms = now_ms


## Forget it all: another gateway has another clock.
func reset() -> void:
	_ahead_ms = NAN


## Milliseconds since 1970 on the clock of the gateway; NAN before the first frame.
func clock_ms(now_ms: int) -> float:
	return now_ms + _ahead_ms


## How long ago something was stamped; NAN when that is not known. Below zero when the
## clock that stamped it is ahead of that of the gateway.
func age_ms(stamp_ns: int, now_ms: int) -> float:
	return now_ms + _ahead_ms - stamp_ns / NS_PER_MS

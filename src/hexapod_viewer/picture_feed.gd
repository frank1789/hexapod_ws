extends RefCounted
## One of the pictures the gateway sends: what arrived, the newest of it decoded, and whether
## that may look live.

const NewestFrame := preload("res://newest_frame.gd")
const PictureDecoder := preload("res://picture_decoder.gd")
const PictureState := preload("res://picture_state.gd")

const RATE_EVERY_MS := 1000
const NEVER := -1

## Since the start.
var arrived := 0
var shown := 0
## Decoded a second, lately.
var rate_hz := 0.0

var _frames := NewestFrame.new()
var _stamp_ns := 0
var _arrived_at_ms := NEVER
var _is_unreadable := false
var _rate_from_ms := 0
var _shown_before := 0


func offer(jpeg: PackedByteArray, stamp_ns: int, now_ms: int) -> void:
	_frames.offer(jpeg)
	_stamp_ns = stamp_ns
	_arrived_at_ms = now_ms
	arrived += 1


## The newest picture that was not taken yet; null when there is none or it cannot be read.
func take() -> Image:
	var jpeg: Variant = _frames.take()
	if jpeg == null:
		return null
	var image := PictureDecoder.decode(jpeg)
	_is_unreadable = image == null
	if image != null:
		shown += 1
	return image


## Let what waits go without decoding it: something else is on the screen.
func skip() -> void:
	_frames.take()


## Nobody looks any more. What is asked for again begins as if nothing had ever come.
func forget() -> void:
	skip()
	_arrived_at_ms = NEVER
	_is_unreadable = false


## NAN when unknown. `clock` is the GatewayClock of the link.
func age_ms(now_ms: int, clock: RefCounted) -> float:
	return NAN if _arrived_at_ms == NEVER else clock.age_ms(_stamp_ns, now_ms)


## One of PictureState.
func state(now_ms: int, clock: RefCounted) -> int:
	var silent_ms := NEVER if _arrived_at_ms == NEVER else now_ms - _arrived_at_ms
	return PictureState.of(age_ms(now_ms, clock), silent_ms, _is_unreadable)


func measure(now_ms: int) -> void:
	var elapsed := now_ms - _rate_from_ms
	if elapsed >= RATE_EVERY_MS:
		rate_hz = (shown - _shown_before) * 1000.0 / elapsed
		_shown_before = shown
		_rate_from_ms = now_ms

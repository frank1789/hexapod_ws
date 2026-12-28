extends RefCounted
## The values of the last seconds, three numbers each, in a ring that never grows.

var _window_ms: int
var _times := PackedInt64Array()
var _values := PackedVector3Array()
var _first := 0
var _count := 0


func _init(window_ms: int, capacity: int) -> void:
	_window_ms = window_ms
	_times.resize(capacity)
	_values.resize(capacity)


## Beyond the capacity the oldest goes, even when it is still inside the window.
func add(value: Vector3, now_ms: int) -> void:
	var place := (_first + _count) % _times.size()
	_times[place] = now_ms
	_values[place] = value
	if _count < _times.size():
		_count += 1
	else:
		_first = (_first + 1) % _times.size()


## Forget what has left the window.
func trim(now_ms: int) -> void:
	while _count > 0 and now_ms - _times[_first] > _window_ms:
		_first = (_first + 1) % _times.size()
		_count -= 1


func size() -> int:
	return _count


## 0 is the oldest.
func value_at(index: int) -> Vector3:
	return _values[(_first + index) % _times.size()]


func time_at(index: int) -> int:
	return _times[(_first + index) % _times.size()]

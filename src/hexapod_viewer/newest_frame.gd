extends RefCounted
## Holds the newest message and forgets the ones before it.
##
## More pictures can arrive between two rendered frames than there is time to decode, after
## a pause of the network above all. Arrivals are only kept; one is decoded per frame.

var _newest: Variant = null
var _skipped := 0


func offer(message: Variant) -> void:
	if _newest != null:
		_skipped += 1
	_newest = message


## The newest message not taken yet, or null.
func take() -> Variant:
	var newest: Variant = _newest
	_newest = null
	return newest


## How many messages a newer one replaced before anybody took them.
func skipped() -> int:
	return _skipped

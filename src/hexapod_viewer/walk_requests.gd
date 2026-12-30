extends RefCounted
## Decides when a change of the walk goes out while a slider is dragged: at once, then at most
## one every APART_MS, and the last one always. Never a queue: a newer value takes the place of
## the one of the same field that still waits.
##
## The gateway takes ten commands a second from one viewer (command_rate_hz) and thirty from all.
## Eight leave room for an arm in between. A stop does not come through here, and is never counted.

const APART_MS := 125
## Without an answer for this long the next one goes all the same. One at a time until then, so
## that a slow link is not filled with values of the past.
const ANSWER_LIMIT_MS := 1500
## What could not go out for this long is dropped: a page that slept must not change the walk of
## a robot that somebody else uses by now.
const KEPT_MS := 2000

const RATE_LIMITED := "rate_limited"

var _waiting := {}
var _waiting_since_ms := 0
var _sent_at_ms := -APART_MS
# What was sent and has no answer yet: {id: {fields, since_ms, sent_ms}}.
var _on_the_way := {}
# The newest command that carried each field: {field: id}.
var _newest := {}


func wish(fields: Dictionary, now_ms: int) -> void:
	_waiting.merge(fields, true)
	_waiting_since_ms = now_ms


## Whether nothing waits and nothing is on its way.
func is_settled() -> bool:
	return _waiting.is_empty() and _on_the_way.is_empty()


## Whether something goes out now. `is_last`: the finger was lifted, so there is nothing to wait for.
func is_due(now_ms: int, is_last := false) -> bool:
	if _waiting.is_empty():
		return false
	if is_last:
		return true
	var has_an_answer_to_come := _on_the_way.values().any(
			func(sent: Dictionary) -> bool: return now_ms - sent["sent_ms"] < ANSWER_LIMIT_MS)
	return now_ms - _sent_at_ms >= APART_MS and not has_an_answer_to_come


## What to send, all in one. note_sent() has to follow with the id it was given.
func take(now_ms: int) -> Dictionary:
	var fields := _waiting
	_waiting = {}
	_sent_at_ms = now_ms
	return fields


func note_sent(fields: Dictionary, id: int, now_ms: int) -> void:
	_on_the_way[id] = {"fields": fields, "since_ms": _waiting_since_ms, "sent_ms": now_ms}
	for field: String in fields:
		_newest[field] = id


## Whether the refusal is no news for anybody: it came too soon after another, and goes again, or a
## newer value was sent since. Anything else is final.
func take_answer(answer: Dictionary) -> bool:
	var id: int = answer["id"]
	if not _on_the_way.has(id):
		return false
	var sent: Dictionary = _on_the_way[id]
	_on_the_way.erase(id)
	if answer["is_accepted"] or answer["reason"] != RATE_LIMITED:
		return false
	for field: String in sent["fields"]:
		if _newest[field] == id and not _waiting.has(field):
			if _waiting.is_empty():
				_waiting_since_ms = sent["since_ms"]
			_waiting[field] = sent["fields"][field]
	return true


## Drop what waited for too long. Returns whether there was something.
func drop_late(now_ms: int) -> bool:
	if _waiting.is_empty() or now_ms - _waiting_since_ms < KEPT_MS:
		return false
	_waiting = {}
	return true


func forget() -> void:
	_waiting = {}
	_on_the_way = {}
	_newest = {}

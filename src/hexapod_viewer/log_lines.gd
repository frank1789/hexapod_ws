extends RefCounted
## The lines of the log of the robot that this viewer has seen, put together from the frames of the
## feed `log`. Each frame holds the last lines, so most of them arrive again and again: the numbers
## tell which are new, and which went by unseen.

const JsonValues := preload("res://json_values.gd")

## The levels of a line, the least serious first.
const LEVELS: Array[String] = ["debug", "info", "warn", "error", "fatal"]
## How many lines are kept here; the files of the robot have all of them.
const KEPT := 500

## Any source.
const ANY := ""

## Goes up whenever something that may be on the screen changes.
var revision := 0
## The name of the file they are written to; empty when there is none, or it was not said.
var file := ""
## Why they are not written, as the logger says it; empty when they are.
var problem := ""

var is_paused: bool:
	get:
		return _is_paused

# {t_ms, level, source, text}, or {missing} for lines that were never seen. Oldest first.
var _lines: Array[Dictionary] = []
# What arrived during a pause, to be added when it ends.
var _held: Array[Dictionary] = []
var _is_paused := false
var _run := ""
var _next := 0


func take(data: Dictionary) -> void:
	var run := JsonValues.text(data, "run")
	var first := JsonValues.number(data, "first")
	var raw: Variant = data.get("lines")
	if run.is_empty() or not is_finite(first) or first < 0.0 or typeof(raw) != TYPE_ARRAY:
		return
	var said := [JsonValues.text(data, "file"), JsonValues.text(data, "problem")]
	if said != [file, problem]:
		file = said[0]
		problem = said[1]
		revision += 1
	var number := int(first)
	if run != _run:
		# Of another run of the logger: its numbers begin again, and what was seen stays.
		_run = run
		_next = number
	elif number > _next:
		_add({"missing": number - _next})
		_next = number
	for entry: Variant in raw:
		if number >= _next:
			_next = number + 1
			_add(_line_of(entry))
		number += 1


## A line that cannot be read is said to be missing, not left out in silence.
static func _line_of(entry: Variant) -> Dictionary:
	if typeof(entry) != TYPE_DICTIONARY:
		return {"missing": 1}
	var t_ms := JsonValues.number(entry, "t_ms")
	var level := JsonValues.text(entry, "level")
	if not is_finite(t_ms) or not LEVELS.has(level):
		return {"missing": 1}
	return {
		"t_ms": t_ms, "level": level, "source": JsonValues.text(entry, "source"), "text": JsonValues.text(entry, "text"),
	}


func _add(line: Dictionary) -> void:
	var to := _held if _is_paused else _lines
	to.append(line)
	if to.size() > KEPT:
		to.pop_front()
	revision += 1


## While it is paused nothing moves: what comes is kept, and counted by held().
func pause(is_on: bool) -> void:
	if is_on == _is_paused:
		return
	_is_paused = is_on
	if not is_on:
		var held := _held.duplicate()
		_held.clear()
		for line: Dictionary in held:
			_add(line)
	revision += 1


func held() -> int:
	return _held.size()


func size() -> int:
	return _lines.size()


## Every source that said something, sorted.
func sources() -> Array[String]:
	var found: Array[String] = []
	for line: Dictionary in _lines:
		if line.has("source") and not found.has(line["source"]):
			found.append(line["source"])
	found.sort()
	return found


## The newest first: at least as serious as `level`, and from `source` unless that is ANY.
## Missing lines are always among them: nobody knows what they were.
func shown(level: String, source: String) -> Array[Dictionary]:
	var least := LEVELS.find(level)
	var chosen := _lines.filter(func(line: Dictionary) -> bool:
		return line.has("missing") or (LEVELS.find(line["level"]) >= least and source in [ANY, line["source"]]))
	chosen.reverse()
	return chosen

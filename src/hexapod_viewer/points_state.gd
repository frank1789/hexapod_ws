extends RefCounted
## What the 3D view says of the points of the room, and whether there are any to show. Free of nodes and of the network:
## points_layer.gd tells it what those answered.
##
## The points are a recording and never live, so what is said of them begins with when that was.

const JsonValues := preload("res://json_values.gd")
const Labels := preload("res://labels.gd")
const PointsFile := preload("res://points_file.gd")

enum { OFF, ASKING, LOADING, SHOWN, FAILED }

const OK_CODE := 200
const FORBIDDEN := 403
const NOT_FOUND := 404
## "2026-12-31T18:02:00Z"
const DATE_LENGTH := 20
const SECONDS_OF := {"min": 60, "h": 3600, "d": 86400}

## Milliseconds since 1970 on the clock of the gateway; NAN when it is not known.
var clock_ms := NAN

var _state := OFF
var _why := ""
# Of the points that are here, shown or not.
var _count := 0
var _is_made_up := false
var _tag := ""
var _recorded_s := NAN
# Of the sheet that came last, and the points it belongs to.
var _sheet_tag := ""
var _sheet_recorded_s := NAN


## The switch was pressed.
func ask() -> void:
	_state = ASKING
	_sheet_tag = ""
	_sheet_recorded_s = NAN


## The switch was let go. What is here stays here.
func leave() -> void:
	_state = OFF


## Another gateway has another room.
func forget() -> void:
	_state = OFF
	_count = 0
	_tag = ""
	_recorded_s = NAN


## What came of asking for the sheet. Returns whether the points have to be fetched: they are not when something is
## wrong, and not when they are the ones that are here. A gateway without a sheet may still have points.
func take_sheet(is_answered: bool, code: int, body: String) -> bool:
	if not is_answered or code not in [OK_CODE, NOT_FOUND]:
		_fail(_why_not(is_answered, code))
		return false
	if code == OK_CODE:
		_read_sheet(body)
	if _count > 0 and not _tag.is_empty() and _sheet_tag == _tag:
		_recorded_s = _sheet_recorded_s
		_state = SHOWN
		return false
	_state = LOADING
	return true


## What came of asking for the points: nothing when they did. `is_too_long` for more bytes than anybody reads.
func take_refusal(is_answered: bool, code: int, is_too_long := false) -> bool:
	if is_too_long:
		_fail(Labels.POINTS_TOO_LONG % PointsFile.MOST_POINTS)
		return true
	if not is_answered or code != OK_CODE:
		_fail(_why_not(is_answered, code))
		return true
	return false


## The points were read. `tag` is the checksum the gateway sent with them: only the sheet that has it says when these
## were recorded, whatever was put in their place between the two answers. Returns whether they can be shown.
func take_points(file: Dictionary, tag: String) -> bool:
	_count = 0
	_tag = ""
	_recorded_s = NAN
	var problem: PointsFile.Problem = file["problem"]
	if problem != PointsFile.Problem.NONE:
		var why: String = Labels.POINTS_PROBLEMS[PointsFile.Problem.find_key(problem)]
		_fail(why % [file["count"], PointsFile.MOST_POINTS] if problem == PointsFile.Problem.TOO_MANY else why)
		return false
	_count = file["count"]
	_is_made_up = file["is_made_up"]
	_tag = tag
	if not tag.is_empty() and tag == _sheet_tag:
		_recorded_s = _sheet_recorded_s
	_state = SHOWN
	return true


func is_busy() -> bool:
	return _state in [ASKING, LOADING]


func is_shown() -> bool:
	return _state == SHOWN


## Whether the switch stands at on.
func is_wanted() -> bool:
	return is_busy() or is_shown()


func words() -> String:
	match _state:
		ASKING:
			return Labels.POINTS_ASKING
		LOADING:
			return Labels.POINTS_LOADING
		FAILED:
			return Labels.POINTS_NONE % _why
		SHOWN:
			var what := Labels.POINTS_MADE_UP if _is_made_up else Labels.POINTS_MEASURED
			return Labels.POINTS_SHOWN % [what % _count, _recorded()]
	return Labels.POINTS_HIDDEN % _count if _count > 0 else Labels.POINTS_OFF


func _recorded() -> String:
	if is_nan(_recorded_s):
		return Labels.POINTS_NO_DATE
	var date := Time.get_datetime_string_from_unix_time(int(_recorded_s), true).left(-3)
	return Labels.POINTS_RECORDED % [date, _age()]


## In the largest unit of which there are two, or the smallest. Not available where the clock of the gateway is not
## known, or is behind that of the recording.
func _age() -> String:
	var seconds := clock_ms / 1000.0 - _recorded_s
	if is_nan(seconds) or seconds < 0.0:
		return Labels.POINTS_NO_AGE
	var unit := "min"
	for larger: String in ["h", "d"]:
		if seconds >= 2 * SECONDS_OF[larger]:
			unit = larger
	return Labels.POINTS_AGE[unit] % int(seconds / SECONDS_OF[unit])


func _read_sheet(body: String) -> void:
	# Not parse_string(), which writes an error for what somebody else wrote wrongly.
	var json := JSON.new()
	if json.parse(body) != OK or typeof(json.data) != TYPE_DICTIONARY:
		return
	_sheet_tag = JsonValues.text(json.data, "crc32")
	var date := JsonValues.text(json.data, "recorded_utc")
	if date.length() != DATE_LENGTH:
		return
	var seconds := Time.get_unix_time_from_datetime_string(date.trim_suffix("Z"))
	# The engine makes something of many texts; only a date comes back as it went in.
	if Time.get_datetime_string_from_unix_time(seconds) + "Z" == date:
		_sheet_recorded_s = seconds


func _why_not(is_answered: bool, code: int) -> String:
	if not is_answered:
		return Labels.POINTS_NO_ANSWER
	match code:
		NOT_FOUND:
			return Labels.POINTS_NO_FILE
		FORBIDDEN:
			return Labels.POINTS_UNKNOWN_NAME
	return Labels.POINTS_OTHER_ANSWER % code


func _fail(why: String) -> void:
	_state = FAILED
	_why = why

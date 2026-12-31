extends RefCounted
## Which of the two the one button of the strip is, ARM or STOP, and what a press of it sends.
##
## It is STOP unless the robot has been known to be stopped, and could be armed, for SETTLED_MS. A
## finger on its way down to stop the robot must not land on ARM because somebody else, or the tap
## before, stopped it a moment ago. The other way round it changes at once.
##
## A press means what the button showed when it began, whatever it shows when it ends. A stop goes out
## as the finger comes down; an arm as it lifts, with the ticket held when it came down, and not at
## all when the robot was armed or stopped in between, or the system broke the press off. Once an arm
## went out it is STOP again: the next tap has to stop what that arm may have set going.

enum Outcome { NOTHING, ARM, OVERTAKEN }

const STOP := "stop"
const ARM := "arm"
## Longer than between two taps, and than it takes to see the word change and hold back. And never
## shorter than ARMED_LIMIT_MS of command_panel.gd: a report is out of date by the time it has settled, so
## one alone never makes an ARM. A test holds the two together.
const SETTLED_MS := 1000
const NEVER := -1

var shown := STOP
## Of the press on ARM that let_go() just ended.
var ticket := ""

var _can_arm_since_ms := NEVER
# How the press that goes on would end now.
var _outcome := Outcome.NOTHING


## `can_arm`: the robot says that it is stopped, and an arm could be sent.
func see(can_arm: bool, now_ms: int) -> void:
	if not can_arm:
		restart()
		return
	if _can_arm_since_ms == NEVER:
		_can_arm_since_ms = now_ms
	if now_ms - _can_arm_since_ms >= SETTLED_MS:
		shown = ARM


## The finger came down. Returns what the press means; a stop has to go out now.
func press(held_ticket: String) -> String:
	ticket = held_ticket
	_outcome = Outcome.ARM if shown == ARM else Outcome.NOTHING
	return shown


## The robot was armed or stopped, or the connection is gone: a press that wanted to arm is void.
func overtake() -> void:
	if _outcome == Outcome.ARM:
		_outcome = Outcome.OVERTAKEN


## The press ended without anybody lifting a finger. Returns whether that kept an arm back.
func break_off() -> bool:
	return let_go() != Outcome.NOTHING


## STOP from now on, until it settles anew.
func restart() -> void:
	_can_arm_since_ms = NEVER
	shown = STOP


## The finger was lifted. Returns what is left to do.
func let_go() -> Outcome:
	var outcome := _outcome
	_outcome = Outcome.NOTHING
	return outcome

extends RefCounted
## The controls of the joypad: how each is drawn, and which fields of joypad/state are its own. What
## each does is in labels.gd under the same name.
##
## A test holds the fields against those of a recorded frame, so that none is left without a row.

enum Shape { START, SELECT, HOME, TRIANGLE, CIRCLE, CROSS, SQUARE, SHOULDER, TRIGGER, STICK, STICK_PRESS, ARROWS }

## In the order of the guide: what lets the robot move and what stops it come first.
const CONTROLS := {
	"start": {"shape": Shape.START, "fields": ["start"]},
	"playstation": {"shape": Shape.HOME, "fields": ["playstation"]},
	"left_stick": {"shape": Shape.STICK, "fields": ["left_x", "left_y"], "mark": "L"},
	"l3": {"shape": Shape.STICK_PRESS, "fields": ["l3"], "mark": "L3"},
	"square": {"shape": Shape.SQUARE, "fields": ["square"]},
	"circle": {"shape": Shape.CIRCLE, "fields": ["circle"]},
	"triangle": {"shape": Shape.TRIANGLE, "fields": ["triangle"]},
	"r2": {"shape": Shape.TRIGGER, "fields": ["r2"], "mark": "R2"},
	"l2": {"shape": Shape.TRIGGER, "fields": ["l2"], "mark": "L2"},
	"l1": {"shape": Shape.SHOULDER, "fields": ["l1"], "mark": "L1"},
	"r1": {"shape": Shape.SHOULDER, "fields": ["r1"], "mark": "R1"},
	"right_stick": {"shape": Shape.STICK, "fields": ["right_x", "right_y"], "mark": "R"},
	"select": {"shape": Shape.SELECT, "fields": ["select"]},
	"arrows": {"shape": Shape.ARROWS, "fields": ["up", "right", "down", "left"]},
	"cross": {"shape": Shape.CROSS, "fields": ["cross"]},
	"r3": {"shape": Shape.STICK_PRESS, "fields": ["r3"], "mark": "R3"},
}

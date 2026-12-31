extends RefCounted
## Where each control stands on the drawing of the joypad, where the label beside it goes, and the
## line that joins the two. Only sums: joypad_drawing.gd draws what this works out.
##
## A new control needs one entry in PLACES, and its words. Its line leaves the pad straight, at
## `exit`, and bends only in the lane between the pad and the labels. The labels of a side stand in
## the order of the exits, so no two lines can meet there.

const Controls := preload("res://joypad_controls.gd")

enum Side { LEFT, RIGHT, ABOVE, BELOW }

## The pad is this large, and the places are measured in it from its upper left corner.
const PAD := Vector2(1000, 760)
## A line keeps at least this far from every control that is not its own, or it seems to belong to it.
const BERTH := 24.0
## `at` is the middle, `width` that of what is drawn, `side` where its label goes. `exit` is where
## the line leaves the pad, a y at the left and the right and an x above and below; without it, as
## the middle. The entries of one side stand in the order of their exits.
##
## Between the handles, below y 655, there is room for what is no button but the whole pad, such as
## its tilt: a place at (400, 705) and Side.LEFT fits.
const PLACES := {
	"l2": {"at": Vector2(250, 50), "width": 86.0, "side": Side.ABOVE},
	"r2": {"at": Vector2(750, 50), "width": 86.0, "side": Side.ABOVE},
	"l1": {"at": Vector2(230, 141), "width": 134.0, "side": Side.LEFT},
	# Not as high as that of Start: at one height the two lines look like one across the pad.
	"select": {"at": Vector2(412, 340), "width": 76.0, "side": Side.LEFT, "exit": 248.0},
	"arrows": {"at": Vector2(205, 350), "width": 136.0, "side": Side.LEFT},
	"l3": {"at": Vector2(238, 546), "width": 80.0, "side": Side.LEFT},
	"left_stick": {"at": Vector2(365, 500), "width": 114.0, "side": Side.LEFT, "exit": 612.0},
	"r1": {"at": Vector2(770, 141), "width": 134.0, "side": Side.RIGHT},
	"start": {"at": Vector2(588, 340), "width": 76.0, "side": Side.RIGHT, "exit": 218.0},
	"triangle": {"at": Vector2(795, 281), "width": 68.0, "side": Side.RIGHT},
	"circle": {"at": Vector2(867, 350), "width": 68.0, "side": Side.RIGHT},
	"cross": {"at": Vector2(795, 419), "width": 68.0, "side": Side.RIGHT},
	"square": {"at": Vector2(723, 350), "width": 68.0, "side": Side.RIGHT, "exit": 480.0},
	"r3": {"at": Vector2(762, 546), "width": 80.0, "side": Side.RIGHT},
	"right_stick": {"at": Vector2(635, 500), "width": 114.0, "side": Side.RIGHT, "exit": 612.0},
	"playstation": {"at": Vector2(500, 410), "width": 64.0, "side": Side.BELOW},
}
## The left half of the outline, from the middle of the top round to the middle of the bottom.
const OUTLINE: Array[Vector2] = [
	Vector2(500, 192), Vector2(390, 189), Vector2(330, 182), Vector2(250, 177), Vector2(160, 190), Vector2(100, 238),
	Vector2(62, 350), Vector2(34, 490), Vector2(16, 630), Vector2(34, 724), Vector2(92, 754), Vector2(152, 726),
	Vector2(206, 676), Vector2(280, 652), Vector2(365, 650), Vector2(440, 640), Vector2(500, 636),
]
const STEPS_OF_CURVE := 6

## With less than this the words do not fit beside the pad, and numbers stand there instead.
const WORDS_LEAST_WIDTH := 900.0
const WORDS := {"pad_share": 0.44, "pad_most": 520.0, "lane": 44.0, "gap": 14.0, "between": 24.0}
const NUMBERS := {"pad_share": 1.0, "pad_most": 440.0, "lane": 16.0, "gap": 1.0, "between": 0.0, "column": 20.0}
## The last bit of a line, straight into its label.
const STUB := 8.0
## From the line to the words, and from the lane to the labels above and below.
const CLEAR := 6.0


## The controls as they are met going round the pad, clockwise from the top left. The numbers follow
## it, and so does the list.
static func in_order(places := PLACES) -> Array:
	var left := _of_side(places, Side.LEFT)
	left.reverse()
	var below := _of_side(places, Side.BELOW)
	below.reverse()
	return _of_side(places, Side.ABOVE) + _of_side(places, Side.RIGHT) + below + left


static func number(control: String) -> int:
	return in_order().find(control) + 1


static func has_words(width: float) -> bool:
	return width >= WORDS_LEAST_WIDTH


## {size, pad, places, labels, leaders} for a drawing of this width; the last three are by control.
## `measure` says how large a label is that may be so wide: (control, width) -> Vector2, and
## `joint` how far below its top the line meets it. A label is as wide as its column at the sides.
static func arrange(width: float, measure: Callable, joint: float, places := PLACES) -> Dictionary:
	var how: Dictionary = WORDS if has_words(width) else NUMBERS
	var lane: float = how["lane"]
	var pad_width: float = minf(width * how["pad_share"], how["pad_most"])
	if how.has("column"):
		pad_width = minf(pad_width, width - 2 * (lane + how["column"]))
	var column: float = how.get("column", (width - pad_width) / 2 - lane)
	var zoom := pad_width / PAD.x
	var pad := Rect2(Vector2((width - pad_width) / 2, 0), PAD * zoom)
	var labels := {}
	for side: int in [Side.LEFT, Side.RIGHT]:
		var x := pad.position.x - lane - column if side == Side.LEFT else pad.end.x + lane
		_put_beside(labels, _of_side(places, side), places, Vector2(x, column), zoom, how["gap"], measure, joint)
	for side: int in [Side.ABOVE, Side.BELOW]:
		_put_in_row(labels, _of_side(places, side), pad, side, how["between"], measure)
	# So far the pad begins at 0, and some labels stand above it.
	var top := pad.position.y
	var bottom := pad.end.y
	for label: Rect2 in labels.values():
		top = minf(top, label.position.y)
		bottom = maxf(bottom, label.end.y)
	var down := Vector2(0, -top)
	pad.position += down
	var drawn := {}
	var leaders := {}
	for control: String in places:
		labels[control].position += down
		drawn[control] = place_of(places[control], Controls.CONTROLS.get(control, {}).get("shape", -1), pad)
		leaders[control] = _leader(places[control], drawn[control], labels[control], pad, joint)
	return {"size": Vector2(width, bottom - top), "pad": pad, "places": drawn, "labels": labels, "leaders": leaders}


## What is drawn of a control, on the pad that is there.
static func place_of(place: Dictionary, shape: int, pad: Rect2) -> Rect2:
	var extent := Controls.extent(shape)
	var size: Vector2 = extent.size * place["width"] / extent.size.x * pad.size.x / PAD.x
	return Rect2(_on(pad, place["at"]) - size / 2, size)


## The outline of the pad, closed and smooth.
static func outline(pad: Rect2) -> PackedVector2Array:
	var corners := OUTLINE.duplicate()
	for i in range(OUTLINE.size() - 2, 0, -1):
		corners.append(Vector2(PAD.x - OUTLINE[i].x, OUTLINE[i].y))
	var count := corners.size()
	var points := PackedVector2Array()
	for i in count:
		for step in STEPS_OF_CURVE:
			points.append(_on(pad, corners[i].cubic_interpolate(
					corners[(i + 1) % count], corners[i - 1], corners[(i + 2) % count], float(step) / STEPS_OF_CURVE)))
	return points


static func _of_side(places: Dictionary, side: int) -> Array:
	return places.keys().filter(func(control: String) -> bool: return places[control]["side"] == side)


static func _exit(place: Dictionary) -> float:
	var is_beside: bool = place["side"] in [Side.LEFT, Side.RIGHT]
	return place.get("exit", place["at"].y if is_beside else place["at"].x)


## Under each other with the same gap, around the middle of where their lines leave the pad.
## `column` is its x and its width.
static func _put_beside(labels: Dictionary, controls: Array, places: Dictionary, column: Vector2, zoom: float,
		gap: float, measure: Callable, joint: float) -> void:
	if controls.is_empty():
		return
	var heights: Array[float] = []
	var filled := 0.0
	for control: String in controls:
		heights.append(measure.call(control, column.y).y)
		filled += heights[-1]
	var first := _exit(places[controls[0]]) * zoom
	var last := _exit(places[controls[-1]]) * zoom
	if controls.size() > 1:
		# At least as long as the exits are apart, so that the lines are nearly level.
		gap = maxf(gap, (last - first + heights[-1] - filled) / (controls.size() - 1))
	var length := filled + gap * (controls.size() - 1)
	var y := (first + last + heights[-1] - length) / 2 - joint
	for i in controls.size():
		labels[controls[i]] = Rect2(column.x, y, column.y, heights[i])
		y += heights[i] + gap


## Beside each other over the width of the pad, each in the middle of its share.
static func _put_in_row(labels: Dictionary, controls: Array, pad: Rect2, side: int, between: float, measure: Callable) -> void:
	var share := pad.size.x / maxi(controls.size(), 1)
	for i in controls.size():
		var size: Vector2 = measure.call(controls[i], share - between)
		var y := pad.position.y - CLEAR - STUB - size.y if side == Side.ABOVE else pad.end.y + CLEAR + STUB
		labels[controls[i]] = Rect2(Vector2(pad.position.x + share * (i + 0.5) - size.x / 2, y), size)


## From the edge of the control to its label: straight to where it turns, out of the pad, through the
## lane, and level into the label.
static func _leader(place: Dictionary, drawn: Rect2, label: Rect2, pad: Rect2, joint: float) -> PackedVector2Array:
	var side: int = place["side"]
	var out := -1.0 if side in [Side.LEFT, Side.ABOVE] else 1.0
	var middle := drawn.get_center()
	var turn: Vector2
	var edge: Vector2
	var end: Vector2
	var into: Vector2
	if side in [Side.LEFT, Side.RIGHT]:
		turn = Vector2(middle.x, pad.position.y + _exit(place) * pad.size.x / PAD.x)
		edge = Vector2(pad.position.x if out < 0.0 else pad.end.x, turn.y)
		end = Vector2(label.end.x if out < 0.0 else label.position.x, label.position.y + joint)
		into = Vector2(out, 0)
	else:
		turn = Vector2(pad.position.x + _exit(place) * pad.size.x / PAD.x, middle.y)
		edge = Vector2(turn.x, pad.position.y if out < 0.0 else pad.end.y)
		end = Vector2(label.get_center().x, label.end.y if out < 0.0 else label.position.y)
		into = Vector2(0, out)
	var has_turn := not turn.is_equal_approx(middle)
	var way := (turn if has_turn else edge) - middle
	var points: Array[Vector2] = [middle]
	var axis := way.abs().max_axis_index()
	points[0][axis] += sign(way[axis]) * drawn.size[axis] / 2
	if has_turn:
		points.append(turn)
	points.append_array([edge, end - into * STUB, end - into * CLEAR / 2])
	return PackedVector2Array(points)


static func _on(pad: Rect2, point: Vector2) -> Vector2:
	return pad.position + point * pad.size.x / PAD.x

extends RefCounted
## Turns the text of dashboard/hud into something safe to draw.
##
## The sender joins its lines with a line break, and their number changes with what it
## hears, so no line is taken by its position. The text comes from another program:
## control characters are dropped, and its size is limited.

const MAX_LINES := 32
const MAX_COLUMNS := 80
const ELLIPSIS := "…"


## The lines worth drawing; none for an empty text or for anything that is not a text.
static func lines_of(raw: Variant) -> PackedStringArray:
	var lines := PackedStringArray()
	if typeof(raw) != TYPE_STRING:
		return lines
	for part: String in (raw as String).split("\n"):
		var line := _printable(part).strip_edges()
		if line.is_empty():
			continue
		if lines.size() == MAX_LINES:
			lines[MAX_LINES - 1] = ELLIPSIS
			break
		if line.length() > MAX_COLUMNS:
			line = line.left(MAX_COLUMNS - 1) + ELLIPSIS
		lines.append(line)
	return lines


static func _printable(text: String) -> String:
	var kept := ""
	for i in text.length():
		var code := text.unicode_at(i)
		if code >= 0x20 and not (code >= 0x7f and code < 0xa0):
			kept += text[i]
	return kept

extends RefCounted
## Where a picture lies in its panel, and where a part of it lies then. What is drawn over
## the picture goes through here, so it stays with the picture and not with the panel.


## The picture as large as it fits, whole and centred. Empty when either has no size.
static func shown(panel: Vector2, picture: Vector2) -> Rect2:
	if panel.x <= 0 or panel.y <= 0 or picture.x <= 0 or picture.y <= 0:
		return Rect2()
	var fitted := picture * minf(panel.x / picture.x, panel.y / picture.y)
	return Rect2((panel - fitted) / 2, fitted)


## A part given in pixels of a source of some size, which covers the same shown picture
## whatever its own proportions.
static func part(pixels: Rect2, source: Vector2, on: Rect2) -> Rect2:
	if source.x <= 0 or source.y <= 0:
		return Rect2()
	var scale := on.size / source
	return Rect2(on.position + pixels.position * scale, pixels.size * scale)

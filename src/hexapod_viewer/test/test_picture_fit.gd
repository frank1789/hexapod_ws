extends "res://test/suite.gd"

const PictureFit := preload("res://picture_fit.gd")

const PICTURE := Vector2(640, 480)
const DEPTH := Vector2(424, 240)


func test_bars_at_the_sides_of_a_wide_panel_and_above_in_a_high_one() -> void:
	check_equal(PictureFit.shown(Vector2(1000, 480), PICTURE), Rect2(180, 0, 640, 480), "wide")
	check_equal(PictureFit.shown(Vector2(320, 640), PICTURE), Rect2(0, 200, 320, 240), "high")
	check_equal(PictureFit.shown(Vector2(1280, 960), PICTURE), Rect2(0, 0, 1280, 960), "larger")


func test_nothing_without_a_size() -> void:
	check_equal(PictureFit.shown(Vector2(100, 100), Vector2.ZERO), Rect2(), "no picture")
	check_equal(PictureFit.shown(Vector2(0, 100), PICTURE), Rect2(), "no panel")
	check_equal(PictureFit.part(Rect2(0, 0, 1, 1), Vector2.ZERO, Rect2(0, 0, 9, 9)), Rect2(), "no source")


# The right half of the depth is the right half of the shown picture, not of the panel.
func test_a_part_stays_on_the_picture_when_the_panel_changes() -> void:
	var half := Rect2(DEPTH.x / 2, 0, DEPTH.x / 2, DEPTH.y)
	for panel: Vector2 in [Vector2(1000, 480), Vector2(320, 640), Vector2(700, 700), Vector2(333, 777)]:
		var on := PictureFit.shown(panel, PICTURE)
		var part := PictureFit.part(half, DEPTH, on)
		check(part.position.is_equal_approx(Vector2(on.get_center().x, on.position.y)), "corner in %s" % panel)
		check(part.end.is_equal_approx(on.end), "end in %s" % panel)

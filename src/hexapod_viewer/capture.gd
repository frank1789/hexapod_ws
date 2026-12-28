extends Node
## Measures the running viewer, saves what it shows, and closes it:
##
##   hexapod-viewer.x86_64 -- --server=robot --capture=/tmp/viewer.png --seconds=30

const LINE_EVERY_MS := 5000

var path := ""
var seconds := 10

var _frames := 0
var _shown_before := 0
var _arrived_before := 0
var _line_from_ms := 0
var _quit_at_ms := 0


func _ready() -> void:
	_line_from_ms = Time.get_ticks_msec()
	_quit_at_ms = _line_from_ms + seconds * 1000


func _process(_delta: float) -> void:
	_frames += 1
	var now := Time.get_ticks_msec()
	if now - _line_from_ms >= LINE_EVERY_MS:
		var elapsed := (now - _line_from_ms) / 1000.0
		var shown: int = get_parent().pictures_shown
		var arrived: int = get_parent().pictures_arrived
		print("viewer: %.1f fps, %.1f pictures/s arrived, %.1f shown"
				% [_frames / elapsed, (arrived - _arrived_before) / elapsed, (shown - _shown_before) / elapsed])
		_frames = 0
		_shown_before = shown
		_arrived_before = arrived
		_line_from_ms = now
	if now >= _quit_at_ms:
		_quit_at_ms = now + LINE_EVERY_MS
		await RenderingServer.frame_post_draw
		var result := get_viewport().get_texture().get_image().save_png(path)
		get_tree().quit(0 if result == OK else 1)

extends RefCounted
## Decodes the JPEG of a picture.

const JPEG_MAGIC: Array[int] = [0xff, 0xd8, 0xff]
const JPEG_END: Array[int] = [0xff, 0xd9]


## The picture, or null when the bytes are no readable JPEG.
static func decode(data: PackedByteArray) -> Image:
	# Asked first: the engine writes an error for anything else, and shows one that was cut
	# as if it were whole, grey from the cut on.
	if data.size() < JPEG_MAGIC.size() + JPEG_END.size():
		return null
	if Array(data.slice(0, JPEG_MAGIC.size())) != JPEG_MAGIC or Array(data.slice(-JPEG_END.size())) != JPEG_END:
		return null
	var image := Image.new()
	if image.load_jpg_from_buffer(data) != OK or image.is_empty():
		return null
	return image

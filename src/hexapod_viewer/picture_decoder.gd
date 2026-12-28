extends RefCounted
## Decodes the JPEG of a picture.

const JPEG_MAGIC: Array[int] = [0xff, 0xd8, 0xff]


## The picture, or null when the bytes are no readable JPEG.
static func decode(data: PackedByteArray) -> Image:
	# Asked first, because the engine writes an error for anything else.
	if data.size() < JPEG_MAGIC.size() or Array(data.slice(0, JPEG_MAGIC.size())) != JPEG_MAGIC:
		return null
	var image := Image.new()
	if image.load_jpg_from_buffer(data) != OK or image.is_empty():
		return null
	return image

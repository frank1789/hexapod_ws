extends RefCounted
## Reads a file of points, format PTS1 of doc/points-from-camera.md: a header of 64 bytes, the places, the colours.
## Free of nodes. No loop over the points: what there is to convert, Image converts inside the engine.

enum Problem { NONE, NOT_POINTS, CUT_SHORT, EMPTY, TOO_MANY, BAD_VALUES }

const MAGIC := "PTS1"
const HEADER := 64
const BYTES_OF_A_PLACE := 6
const BYTES_OF_A_POINT := 9
## As many as the gateway serves, and as were ever tried.
const MOST_POINTS := 1_000_000
const LONGEST := HEADER + BYTES_OF_A_POINT * MOST_POINTS


## `problem`, and `count`, how many points the header says there are. Without a problem also `is_made_up`, whether
## somebody put points where the camera measured none; `box`, in metres; `gap`, from a point to its neighbour for each
## metre it is from the lens; `places`, x y z 65535 as u16, in shares of the box; and `colours`, r g b 255 as u8, sRGB.
## That is how the engine lays out a compressed vertex, so both go to the graphics card as they are.
static func read(file: PackedByteArray) -> Dictionary:
	if file.size() < HEADER or file.slice(0, MAGIC.length()) != MAGIC.to_ascii_buffer() or file.decode_u32(4) != HEADER:
		return _answer(Problem.NOT_POINTS)
	var count := file.decode_u32(8)
	var made_up := file.decode_u32(12)
	if made_up > 1:
		return _answer(Problem.NOT_POINTS)
	if count == 0:
		return _answer(Problem.EMPTY)
	if count > MOST_POINTS:
		return _answer(Problem.TOO_MANY, count)
	if file.size() != HEADER + count * BYTES_OF_A_POINT:
		return _answer(Problem.CUT_SHORT, count)
	# A place is a share of the box, so with these all of them are numbers.
	var box := AABB(_vector(file, 16), _vector(file, 28))
	var gap := file.decode_float(40)
	if not box.is_finite() or not is_finite(gap) or _least(box.size) < 0.0 or gap < 0.0:
		return _answer(Problem.BAD_VALUES, count)
	var colours_at := HEADER + count * BYTES_OF_A_PLACE
	var answer := _answer(Problem.NONE, count)
	answer["is_made_up"] = made_up == 1
	answer["box"] = box
	answer["gap"] = gap
	answer["places"] = _converted(count, Image.FORMAT_RGB16, file.slice(HEADER, colours_at), Image.FORMAT_RGBA16)
	answer["colours"] = _converted(count, Image.FORMAT_RGB8, file.slice(colours_at), Image.FORMAT_RGBA8)
	return answer


## With a fourth number, the largest there is, behind every three.
static func _converted(count: int, from: Image.Format, bytes: PackedByteArray, to: Image.Format) -> PackedByteArray:
	var image := Image.create_from_data(count, 1, false, from, bytes)
	image.convert(to)
	return image.get_data()


static func _vector(file: PackedByteArray, at: int) -> Vector3:
	return Vector3(file.decode_float(at), file.decode_float(at + 4), file.decode_float(at + 8))


static func _least(size: Vector3) -> float:
	return minf(size.x, minf(size.y, size.z))


static func _answer(problem: Problem, count := 0) -> Dictionary:
	return {"problem": problem, "count": count}

extends RefCounted
## Reads a Gaussian splat with the decoder of the plugin, and looks first whether that can end well: the decoder
## makes room for as many Gaussians as the file claims to have.
##
## The plugin is not in the web viewer, so it is only ever loaded by its path, and this script is not there either.

const SplatState := preload("res://splat_state.gd")

const READER := "res://addons/gdgs/importers/parsers/binary_ply_reader.gd"
const DECODER := "res://addons/gdgs/importers/decoders/standard_ply_decoder.gd"
const BUILDER := "res://addons/gdgs/importers/builders/gaussian_resource_builder.gd"
const MAGIC := "ply"
const END := "end_header"
const LINE_END := 10
## The header of 3D Gaussian Splatting takes 1.5 kB. The plugin reads lines of any length, and the window waits for it.
const LONGEST_HEADER := 65536
## Of what the plugin sends to the graphics card.
const BYTES_OF_A_GAUSSIAN := 240
const GAUSSIANS_AT_A_TIME := 4096
## What standard_ply_decoder.gd cannot do without.
const NEEDED: Array[String] = [
	"x", "y", "z", "f_dc_0", "f_dc_1", "f_dc_2", "opacity", "scale_0", "scale_1", "rot_0", "rot_1", "rot_2", "rot_3",
]


## What the beginning of the file says: `problem`, and `count`, the Gaussians it claims.
static func look_at(path: String) -> Dictionary:
	if not FileAccess.file_exists(path):
		return _answer(SplatState.Problem.NOT_FOUND)
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null:
		return _answer(SplatState.Problem.UNREADABLE)
	var length := file.get_length()
	if not _has_header(file.get_buffer(LONGEST_HEADER)):
		return _answer(SplatState.Problem.NOT_A_SPLAT)
	file.close()
	var reader: GDScript = load(READER)
	var header: Dictionary = reader.read(path, false)
	if not header["ok"]:
		push_warning("splat: %s" % header["message"])
		return _answer(SplatState.Problem.NOT_A_SPLAT)
	var vertex: Dictionary = reader.get_element(header, "vertex")
	if vertex.is_empty() or not vertex["property_map"].has_all(NEEDED):
		return _answer(SplatState.Problem.NOT_A_SPLAT)
	var count: int = vertex["count"]
	if count <= 0:
		return _answer(SplatState.Problem.EMPTY)
	if count > SplatState.MOST_GAUSSIANS:
		return _answer(SplatState.Problem.TOO_MANY, count)
	var needed := 0
	for element: Dictionary in header["elements"]:
		# Each on its own first, or a made-up number overflows the product.
		if element["count"] < 0 or element["count"] > length:
			return _answer(SplatState.Problem.CUT_SHORT)
		needed += element["count"] * element["stride"]
	return _answer(SplatState.Problem.CUT_SHORT if needed > length else SplatState.Problem.NONE, count)


## Whether a header begins here and ends here as well.
static func _has_header(beginning: PackedByteArray) -> bool:
	if beginning.slice(0, MAGIC.length()) != MAGIC.to_ascii_buffer():
		return false
	var line_end := beginning.find(LINE_END)
	while line_end >= 0:
		var next := beginning.find(LINE_END, line_end + 1)
		var line := beginning.slice(line_end + 1, maxi(next, line_end + 1))
		if line == END.to_ascii_buffer() or line == (END + "\r").to_ascii_buffer():
			return true
		line_end = next
	return false


## All of it, which takes minutes for a large file: for a thread. `resource` is what the plugin draws, and `centre`
## is what its builder took away from every place.
static func read(path: String) -> Dictionary:
	var decoded: Dictionary = load(DECODER).decode(path)
	if not decoded["ok"]:
		push_warning("splat: %s" % decoded["message"])
		return _answer(SplatState.Problem.CUT_SHORT if decoded["error"] == ERR_FILE_CORRUPT else SplatState.Problem.NOT_A_SPLAT)
	var places: PackedVector3Array = decoded["canonical"]["positions"]
	var centre := Vector3.ZERO
	for place in places:
		centre += place
	# The builder makes a small size of one that is no number, so this cannot wait for what it builds.
	var sizes := Vector3.ZERO
	for size: Vector3 in decoded["canonical"]["scales_linear"]:
		sizes += size
	# One value that is no number makes the sum none.
	if not sizes.is_finite():
		return _answer(SplatState.Problem.BAD_VALUES)
	var built: Dictionary = load(BUILDER).build(decoded["canonical"])
	if not built["ok"]:
		push_warning("splat: %s" % built["message"])
		return _answer(SplatState.Problem.NOT_A_SPLAT)
	if not _is_finite(built["resource"].point_data_byte):
		return _answer(SplatState.Problem.BAD_VALUES)
	var answer := _answer(SplatState.Problem.NONE, built["resource"].point_count)
	answer["resource"] = built["resource"]
	answer["centre"] = centre / places.size()
	return answer


## Whether every number the graphics card would get is one: size and turn, opacity and all the colour.
static func _is_finite(bytes: PackedByteArray) -> bool:
	var step := BYTES_OF_A_GAUSSIAN * GAUSSIANS_AT_A_TIME
	for begin in range(0, bytes.size(), step):
		var sum := Vector4.ZERO
		for four in bytes.slice(begin, begin + step).to_vector4_array():
			sum += four
		if not sum.is_finite():
			return false
	return true


static func _answer(problem: SplatState.Problem, count := 0) -> Dictionary:
	return {"problem": problem, "count": count}

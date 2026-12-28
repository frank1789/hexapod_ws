extends RefCounted
## Reads the data of a message, which another program wrote: a field may be missing, or be
## something else. A number that is none is NAN, and NAN is shown as "not available".


static func number(data: Dictionary, key: String) -> float:
	return _number(data.get(key))


## A text; empty when it is none.
static func text(data: Dictionary, key: String) -> String:
	var value: Variant = data.get(key)
	return value if typeof(value) == TYPE_STRING else ""


## A list of numbers; empty when it is no list.
static func numbers(data: Dictionary, key: String) -> PackedFloat64Array:
	var list := PackedFloat64Array()
	var raw: Variant = data.get(key)
	if typeof(raw) == TYPE_ARRAY:
		for value: Variant in raw:
			list.append(_number(value))
	return list


## A list of texts; empty when it is no list, or one entry is no text.
static func texts(data: Dictionary, key: String) -> PackedStringArray:
	var raw: Variant = data.get(key)
	if typeof(raw) != TYPE_ARRAY or not raw.all(func(value: Variant) -> bool: return typeof(value) == TYPE_STRING):
		return PackedStringArray()
	return PackedStringArray(raw)


## All three axes, or null when one is missing.
static func axes(data: Dictionary) -> Variant:
	var vector := Vector3(number(data, "x"), number(data, "y"), number(data, "z"))
	return vector if vector.is_finite() else null


static func _number(value: Variant) -> float:
	return float(value) if typeof(value) in [TYPE_FLOAT, TYPE_INT] else NAN

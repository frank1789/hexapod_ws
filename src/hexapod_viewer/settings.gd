extends RefCounted
## What this viewer remembers of its user: a small file, in a browser in the storage of the page.

const PATH := "user://viewer.cfg"


## A file that is missing or cannot be read holds nothing.
static func read(section: String, key: String, otherwise: Variant, path := PATH) -> Variant:
	var settings := ConfigFile.new()
	return settings.get_value(section, key, otherwise) if settings.load(path) == OK else otherwise


static func write(section: String, key: String, value: Variant, path := PATH) -> void:
	var settings := ConfigFile.new()
	# One that cannot be read is replaced.
	if settings.load(path) != OK:
		settings.clear()
	settings.set_value(section, key, value)
	if settings.save(path) != OK:
		push_warning("%s/%s could not be saved" % [section, key])

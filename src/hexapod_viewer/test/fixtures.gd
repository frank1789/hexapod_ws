extends RefCounted
## The recorded frames of the gateway. They are read from its package, not copied, so
## both sides of the protocol are tested with the same bytes.

const DIRECTORY := "../hexapod_gateway/test/fixtures"


static func bytes(name: String) -> PackedByteArray:
	return FileAccess.get_file_as_bytes(ProjectSettings.globalize_path("res://").path_join(DIRECTORY).path_join(name))


static func text(name: String) -> String:
	return bytes(name).get_string_from_utf8().trim_suffix("\n")

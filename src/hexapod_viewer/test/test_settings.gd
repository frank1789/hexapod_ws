extends "res://test/suite.gd"

const Layout := preload("res://layout.gd")
const Settings := preload("res://settings.gd")

const PATH := "user://test_settings.cfg"


func _write_file(text: String) -> void:
	var file := FileAccess.open(PATH, FileAccess.WRITE)
	file.store_string(text)
	file.close()


func test_one_thing_does_not_push_out_another() -> void:
	DirAccess.remove_absolute(PATH)
	check_equal(Settings.read("window", "layout", "none", PATH), "none", "no file")
	Settings.write("gateway", "address", "robot:8090", PATH)
	Settings.write("window", "layout", "video", PATH)
	Settings.write("gateway", "address", "station", PATH)
	check_equal(Settings.read("window", "layout", "none", PATH), "video", "layout")
	check_equal(Settings.read("gateway", "address", "none", PATH), "station", "address")
	DirAccess.remove_absolute(PATH)


func test_a_broken_file_is_no_layout_and_is_replaced() -> void:
	_write_file("[window]\nlayout=\"vid")
	check_equal(Layout.known(Settings.read("window", "layout", Layout.DEFAULT, PATH)), Layout.DEFAULT, "cut off")
	_write_file("[window]\nlayout=7\n")
	check_equal(Layout.known(Settings.read("window", "layout", Layout.DEFAULT, PATH)), Layout.DEFAULT, "a number")
	_write_file("[window\nnonsense")
	Settings.write("window", "layout", "piloting", PATH)
	check_equal(Settings.read("window", "layout", Layout.DEFAULT, PATH), "piloting", "written over it")
	DirAccess.remove_absolute(PATH)

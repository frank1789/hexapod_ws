extends "res://test/suite.gd"

const PictureDecoder := preload("res://picture_decoder.gd")
const Fixtures := preload("res://test/fixtures.gd")

const IN_THE_HEADER := 40


func test_decodes_jpeg() -> void:
	var image := PictureDecoder.decode(Fixtures.bytes("sample.jpg"))
	check(image != null, "decoded")
	check_equal(image.get_size(), Vector2i(64, 48), "size")


func test_refuses_what_is_no_picture() -> void:
	check(PictureDecoder.decode(PackedByteArray()) == null, "empty")
	check(PictureDecoder.decode(PackedByteArray([0xff])) == null, "one byte")
	check(PictureDecoder.decode(Image.create_empty(5, 3, false, Image.FORMAT_RGB8).save_png_to_buffer()) == null, "PNG")
	check(PictureDecoder.decode("not a picture".to_utf8_buffer()) == null, "text")


func test_refuses_a_jpeg_cut_in_its_header() -> void:
	check(PictureDecoder.decode(Fixtures.bytes("sample.jpg").slice(0, IN_THE_HEADER)) == null, "cut")


func test_refuses_a_jpeg_cut_in_its_pixels() -> void:
	var whole := Fixtures.bytes("sample.jpg")
	for missing in [2, 10]:
		check(PictureDecoder.decode(whole.slice(0, whole.size() - missing)) == null, "%d bytes short" % missing)

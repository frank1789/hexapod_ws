"""Tests of scrub_fbx_paths. Run: python3 -m unittest discover -s scripts -v

The files are made up here, byte by byte; none of them comes from Maya.
"""

# cspell:ignore Kaydara QQQB IIIB calcsize

import contextlib
import io
import pathlib
import struct
import tempfile
import unittest

import scrub_fbx_paths as scrub

SOMEBODY = "C:\\Users\\somebody\\Desktop\\Robot.fbx"
PICTURE = "D:\\share\\A Project\\Textures\\Robot_Normal.png"


def text(value, kind=b"S"):
    data = value if isinstance(value, bytes) else value.encode()
    return kind + struct.pack("<I", len(data)) + data


def numbers(data):
    """An array whose bytes happen to look like a path: nobody must touch it."""
    return b"i" + struct.pack("<III", len(data) // 4, 1, len(data)) + data


def fbx(nodes, version=7700):
    """`nodes` are (name, [property], [child node])."""
    head = "<QQQB" if version >= 7500 else "<IIIB"
    size = struct.calcsize(head)

    def node(offset, name, properties, children):
        body = name.encode() + b"".join(properties)
        inside = b""
        for child in children:
            inside += node(offset + size + len(body) + len(inside), *child)
        if children:
            inside += bytes(size)
        end = offset + size + len(body) + len(inside)
        length = sum(map(len, properties))
        return struct.pack(head, end, len(properties), length, len(name)) + body + inside

    data = b"Kaydara FBX Binary  \x00\x1a\x00" + struct.pack("<I", version)
    for one in nodes:
        data += node(len(data), *one)
    return data + bytes(size) + b"the footer"


def robot(*values, version=7700):
    properties = [("P", [text(f"Path{i}"), text(v)], []) for i, v in enumerate(values)]
    return fbx([("Objects", [], [("Video", [text("Clip")], properties)])], version)


class Scrub(unittest.TestCase):
    def test_no_directory_survives_in_any_form(self):
        for path in [
            SOMEBODY,
            SOMEBODY.replace("\\", "/"),
            PICTURE,
            "C:\\Users\\somebody\\project",
            "\\\\server\\somebody\\Robot.mb",
            "//server/share/somebody/Robot.mb",
            "//server",
            "/home/somebody/Robot.mb",
            "/Users/somebody/Robot.mb",
            "..\\..\\somebody\\Robot.mb",
            "Textures\\..\\..\\somebody\\Robot.mb",
            "file:///C:/somebody/Robot.mb",
            "file://server/somebody/Robot.mb",
            "made from C:\\somebody\\Robot.mb",
            "C:\\Users\\Zoë\\somebody\\Robot.mb",
        ]:
            for version in (7400, 7700):
                with self.subTest(path=path, version=version):
                    before = robot("Textures/fine.png", path, version=version)
                    self.assertEqual(len(scrub.find(before)), 1)
                    after = scrub.scrubbed(before)
                    self.assertEqual(scrub.find(after), [])
                    self.assertEqual(len(after), len(before))
                    for word in (b"somebody", b"server", b"share", b"Users", b":\\", b":/"):
                        self.assertNotIn(word, after)

    def test_a_directory_with_a_dot_is_no_file_name(self):
        for path in ["C:/Users/some.body", "D:\\share\\some.body", "//server/some.body"]:
            with self.subTest(path=path):
                after = scrub.scrubbed(robot(path))
                self.assertNotIn(b"some.body", after)
                self.assertEqual(scrub.find(after), [])

    def test_a_picture_is_still_named_below_the_file(self):
        after = scrub.scrubbed(robot(PICTURE, SOMEBODY, "C:\\Users\\somebody1\\Desktop\\Robot.MB"))
        values = [value for _, _, kind, value in scrub.properties(after) if kind == "S"]
        for value, name in zip(
            values[2::2], ["Textures/Robot_Normal.png", "Robot.fbx", "Robot.MB"]
        ):
            self.assertEqual(pathlib.PurePosixPath(value.decode()), pathlib.PurePosixPath(name))

    def test_nothing_else_changes(self):
        lookalike = b"C:\\Users\\somebody\\x!!!"
        shape = ("Geometry", [numbers(lookalike), b"D" + struct.pack("<d", 0.5)], [])
        before = fbx([shape, ("FileName", [text(PICTURE)], []), shape])
        after = scrub.scrubbed(before)
        at = before.index(PICTURE.encode())
        self.assertEqual(after[:at], before[:at])
        self.assertEqual(after[at + len(PICTURE) :], before[at + len(PICTURE) :])
        self.assertEqual(scrub.scrubbed(after), after)

    def test_ordinary_text_is_no_path(self):
        words = ["Hexy_mat\x00\x01Material", "29/12/2026 18:36:26.749", "Maya|baseColor", "a: b"]
        self.assertEqual(scrub.find(robot("https://example.org/a", "Textures\\a.png", *words)), [])

    def test_a_path_it_cannot_write_over_is_an_error(self):
        wide = SOMEBODY.encode("utf-16-le")
        for hidden in [text(wide), text(b"\x01" + wide, b"R"), text(SOMEBODY, b"R")]:
            before = fbx([("Blob", [hidden], [])])
            self.assertEqual(len(scrub.find(before)), 1)
            with self.assertRaises(scrub.FbxError):
                scrub.scrubbed(before)

    def test_what_is_no_whole_binary_fbx_is_an_error(self):
        good = robot(SOMEBODY)
        for data in [b"", b"; FBX 7.7.0 project file", good[:60], good[:-30], b"x" + good]:
            with self.assertRaises(scrub.FbxError):
                scrub.find(data)


class CommandLine(unittest.TestCase):
    def run_on(self, data, *options):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory, "Robot.fbx")
            path.write_bytes(data)
            output = io.StringIO()
            with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
                status = scrub.main([*options, str(path)])
            return status, output.getvalue(), path.read_bytes()

    def test_check_says_where_and_writes_nothing(self):
        before = robot("Textures/fine.png", PICTURE)
        status, output, after = self.run_on(before, "--check")
        self.assertEqual((status, after), (1, before))
        self.assertIn("Objects/Video/P Path1", output)
        # What it prints may end up in a log that is shown around.
        self.assertNotIn("A Project", output)

    def test_scrub_then_check(self):
        status, _, after = self.run_on(robot(SOMEBODY, PICTURE))
        self.assertEqual(status, 0)
        self.assertEqual(self.run_on(after, "--check")[0], 0)

    def test_a_file_that_cannot_be_cured_is_left_as_it_was(self):
        before = fbx([("FileName", [text(PICTURE), text(SOMEBODY, b"R")], [])])
        status, _, after = self.run_on(before)
        self.assertEqual((status, after), (1, before))


if __name__ == "__main__":
    unittest.main()

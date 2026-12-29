#!/usr/bin/env python3
"""Take the directories of the exporting computer out of a binary FBX file.

    scripts/scrub_fbx_paths.py src/hexapod_viewer/model/Hexy.fbx
    scripts/scrub_fbx_paths.py --check src/hexapod_viewer/model/Hexy.fbx

Maya writes where the scene, the project and each picture were, with the name of
the user in it. Every such path is written over with one of the same length that
begins at the file itself: `././Textures/picture.png`. The nodes of the file hold
absolute offsets, so nothing may move, and not one other byte changes.

With --check nothing is written, and the exit code is 1 when a path is there. It
says where, not what: its output can be shown around.
"""

# cspell:ignore Kaydara fdlibc QQQB IIIB

import argparse
import pathlib
import re
import struct
import sys

MAGIC = b"Kaydara FBX Binary  \x00\x1a\x00"
VERSION_WITH_LONG_OFFSETS = 7500
SCALARS = {"Y": 2, "C": 1, "B": 1, "I": 4, "F": 4, "D": 8, "L": 8}
ARRAYS = "fdlibc"
# Pictures lie in this directory beside the file, and Godot looks for them there.
PICTURES = b"Textures"
# Only the name of a scene or a picture is kept: a directory can have a dot in its name, too.
FILE_NAME = re.compile(
    rb"\.(?:fbx|ma|mb|bmp|dds|exr|gif|hdr|jpe?g|png|psd|tga|tiff?|tx|webp)$", re.IGNORECASE
)

# A drive, a share, a file: address, the root of a Unix system, or a way up from the file.
PATH = re.compile(
    rb"(?:file:[\\/]|(?<![A-Za-z0-9])[A-Za-z]:[\\/]|\\\\[^\\]|^//[^/\s]"
    rb"|^/[^/\x00-\x1f]+/|(?:(?<=[\\/])|^)\.\.[\\/])"
    rb"[^\x00-\x1f]*"
)
# In bytes that are no text a match has to be longer, or chance would find one.
PATH_IN_BYTES = re.compile(rb"[A-Za-z]:[\\/][\x20-\x7e]{12,}")
PATH_IN_UTF16 = re.compile(rb"(?:[A-Za-z]\x00:\x00[\\/]\x00|\\\x00\\\x00)(?:[\x20-\x7e]\x00){3,}")


class FbxError(Exception):
    """The file is no binary FBX, or holds a path that cannot be written over."""


def properties(data):
    """Give (where, offset, kind, bytes) of every text and every raw property."""
    if not data.startswith(MAGIC):
        raise FbxError("no binary FBX file")
    try:
        version = struct.unpack_from("<I", data, len(MAGIC))[0]
        head = struct.Struct("<QQQB" if version >= VERSION_WITH_LONG_OFFSETS else "<IIIB")
        found = []
        _read_nodes(data, len(MAGIC) + 4, len(data), "", head, found)
    except (struct.error, IndexError) as error:
        raise FbxError(f"the file is cut off or damaged: {error}") from error
    return found


def _read_nodes(data, at, limit, parent, head, found):
    while at < limit:
        end, count, length, name_length = head.unpack_from(data, at)
        if end == 0:
            return
        name_at = at + head.size
        where = parent + data[name_at : name_at + name_length].decode("latin-1")
        values_at = name_at + name_length
        children_at = values_at + length
        if not at < children_at <= end <= limit:
            raise FbxError(f"the node at byte {at} does not end where it says")
        if _read_values(data, values_at, count, where, found) != children_at:
            raise FbxError(f"the properties of {where} do not end where they say")
        _read_nodes(data, children_at, end, where + "/", head, found)
        at = end
    if not parent:
        raise FbxError("the file has no end")


def _read_values(data, at, count, where, found):
    label = where
    for index in range(count):
        kind = chr(data[at])
        at += 1
        if kind in SCALARS:
            at += SCALARS[kind]
        elif kind in ARRAYS:
            at += 12 + struct.unpack_from("<III", data, at)[2]
        elif kind in "SR":
            size = struct.unpack_from("<I", data, at)[0]
            value = data[at + 4 : at + 4 + size]
            found.append((label, at + 4, kind, value))
            at += 4 + size
            if index == 0 and where.endswith("/P"):
                label = f"{where} {value.decode('latin-1')}"
        else:
            raise FbxError(f"{where} has a property of the unknown kind {kind!r}")
    return at


def find(data):
    """Give (where, offset, path, whether it is text that can be written over) of every path."""
    paths = []
    for where, offset, kind, value in properties(data):
        plain = (PATH if kind == "S" else PATH_IN_BYTES).search(value)
        wide = PATH_IN_UTF16.search(value)
        for match, is_text in [(plain, kind == "S"), (wide, False)]:
            if match:
                paths.append((where, offset + match.start(), match.group(), is_text))
    return paths


def replacement(path):
    """A path of the same length that leads from the file itself to the same name."""
    parts = re.split(rb"[\\/]+", path)
    kept = parts[-1] if FILE_NAME.search(parts[-1]) else b""
    if kept and len(parts) > 1 and parts[-2] == PICTURES:
        kept = PICTURES + b"/" + kept
    # Every form of PATH has two characters or more in front of the name.
    room = len(path) - len(kept)
    return b"./" * (room // 2) + b"/" * (room % 2) + kept


def scrubbed(data):
    result = bytearray(data)
    for where, offset, path, is_text in find(data):
        if not is_text:
            raise FbxError(f"{where} at byte {offset} holds a path that is not plain text")
        result[offset : offset + len(path)] = replacement(path)
    if len(result) != len(data) or find(bytes(result)):
        raise FbxError("a path is still there")
    return bytes(result)


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument(
        "--check", action="store_true", help="write nothing, exit with 1 if one is there"
    )
    parser.add_argument("files", nargs="+", type=pathlib.Path)
    options = parser.parse_args(arguments)
    status = 0
    for file in options.files:
        try:
            data = file.read_bytes()
            paths = find(data)
            if options.check:
                for where, offset, _, _ in paths:
                    print(f"{file}: {where}, byte {offset}: a path of the exporting computer")
                status = 1 if paths else status
            elif paths:
                file.write_bytes(scrubbed(data))
            print(f"{file}: {len(paths)} paths {'found' if options.check else 'written over'}")
        except (FbxError, OSError) as error:
            print(f"{file}: {error}", file=sys.stderr)
            status = 1
    if status and options.check:
        print("take them out with scripts/scrub_fbx_paths.py", file=sys.stderr)
    return status


if __name__ == "__main__":
    sys.exit(main())

"""A recording of a camera that stands still: its depth, its colour, and where the lenses are.

It is a folder with `recording.json`, `depth.npy` and `colour.npy`. Collector takes the messages
of ROS by their fields and refuses what it does not know; write() and read() are the files. No ROS
here, so that a laptop can test and read it. The format is in doc/splat-from-camera.md.
"""

import json
import pathlib

import numpy as np

FORMAT = "hexapod-camera-recording"
VERSION = 1
SHEET = "recording.json"
DEPTH_FILE = "depth.npy"
COLOUR_FILE = "colour.npy"

# The one depth encoding of the camera node, which makes millimetres of any unit of the camera.
DEPTH_ENCODING = "16UC1"
METRES_IN_DEPTH_UNIT = 0.001
COLOUR_ENCODINGS = ("rgb8", "bgr8")


class RecordingError(Exception):
    """What was heard or read is no recording that can be trusted."""


def _stamp_ns(header):
    return header.stamp.sec * 1_000_000_000 + header.stamp.nanosec


def _pixels(message, what, kind, channels):
    """Give the picture of a message as rows of pixels, without what pads its rows."""
    if message.is_bigendian and np.dtype(kind).itemsize > 1:
        raise RecordingError(f"the {what} picture is big-endian, which is not known here")
    width = message.width * channels * np.dtype(kind).itemsize
    data = np.frombuffer(bytes(message.data), dtype=np.uint8)
    if width == 0 or message.height == 0 or message.step < width:
        raise RecordingError(f"the {what} picture has no size, or rows shorter than its pixels")
    if data.size != message.step * message.height:
        raise RecordingError(
            f"the {what} picture has {data.size} bytes, not {message.height} rows of {message.step}"
        )
    rows = data.reshape(message.height, message.step)[:, :width]
    shape = (message.height, message.width) + ((channels,) if channels > 1 else ())
    return np.ascontiguousarray(rows).view(kind).reshape(shape)


class _Stream:
    """The pictures of one lens, and its numbers."""

    def __init__(self, what, encodings, kind, channels):
        self.what = what
        self.encodings = encodings
        self.kind = kind
        self.channels = channels
        self.encoding = None
        self.frame_id = None
        self.pictures = []
        self.stamps_ns = []
        self.lens = None

    def add(self, message):
        if message.encoding not in self.encodings:
            known = ", ".join(self.encodings)
            raise RecordingError(f"the {self.what} picture is '{message.encoding}', not {known}")
        picture = _pixels(message, self.what, self.kind, self.channels)
        seen = (message.encoding, message.header.frame_id)
        if self.pictures and seen != (self.encoding, self.frame_id):
            raise RecordingError(f"the {self.what} picture became {seen} while it was recorded")
        self.encoding, self.frame_id = seen
        self.pictures.append(picture)
        self.stamps_ns.append(_stamp_ns(message.header))
        self.check_size()

    def set_lens(self, info):
        lens = {
            "width": int(info.width),
            "height": int(info.height),
            "k": [float(value) for value in info.k],
            "distortion_model": info.distortion_model,
            "d": [float(value) for value in info.d],
        }
        if self.lens is not None and lens != self.lens:
            raise RecordingError(
                f"the camera_info of the {self.what} changed while it was recorded"
            )
        self.lens = lens
        self.check_size()

    def check_size(self):
        """A picture of another size than its lens says cannot be measured in."""
        if self.lens is None or not self.pictures:
            return
        height, width = self.pictures[-1].shape[:2]
        if (width, height) != (self.lens["width"], self.lens["height"]):
            raise RecordingError(
                f"the {self.what} picture is {width}x{height}, and its camera_info is of "
                f"{self.lens['width']}x{self.lens['height']}"
            )

    def sheet(self, file):
        return {
            "file": file,
            "encoding": self.encoding,
            "frame_id": self.frame_id,
            "stamps_ns": self.stamps_ns,
            "lens": self.lens,
        }


def _extrinsics(message):
    return {
        "rotation_by_columns": [float(value) for value in message.rotation],
        "translation_m": [float(value) for value in message.translation],
    }


class Collector:
    """Takes messages until it has enough of each. Anything it does not know raises."""

    def __init__(self, pictures, gravity_samples):
        """`gravity_samples` is 0 to leave the accelerometer out."""
        if pictures < 1 or gravity_samples < 0:
            raise RecordingError("at least one picture has to be recorded")
        self._wanted = pictures
        self._gravity_wanted = gravity_samples
        self._depth = _Stream("depth", (DEPTH_ENCODING,), "<u2", 1)
        self._colour = _Stream("colour", COLOUR_ENCODINGS, "u1", 3)
        self._to_colour = None
        self._to_accelerometer = None
        self._accelerations = []
        self._accelerometer_frame = None

    def add_depth(self, message):
        if len(self._depth.pictures) < self._wanted:
            self._depth.add(message)

    def add_colour(self, message):
        if len(self._colour.pictures) < self._wanted:
            self._colour.add(message)

    def add_depth_info(self, message):
        self._depth.set_lens(message)

    def add_colour_info(self, message):
        self._colour.set_lens(message)

    def add_depth_to_colour(self, message):
        self._to_colour = _extrinsics(message)

    def add_depth_to_accelerometer(self, message):
        self._to_accelerometer = _extrinsics(message)

    def add_acceleration(self, message):
        if len(self._accelerations) < self._gravity_wanted:
            felt = message.linear_acceleration
            self._accelerations.append([felt.x, felt.y, felt.z])
            self._accelerometer_frame = message.header.frame_id

    def missing(self):
        """Say what has not arrived yet; nothing once the recording is whole."""
        lacking = []
        for stream in (self._depth, self._colour):
            if len(stream.pictures) < self._wanted:
                count = f"{len(stream.pictures)} of {self._wanted}"
                lacking.append(f"{stream.what} pictures: {count}")
            if stream.lens is None:
                lacking.append(f"no camera_info of the {stream.what}")
        if self._to_colour is None:
            lacking.append("no extrinsics from depth to colour")
        if self._gravity_wanted:
            if len(self._accelerations) < self._gravity_wanted:
                count = f"{len(self._accelerations)} of {self._gravity_wanted}"
                lacking.append(f"samples of the accelerometer: {count}")
            if self._to_accelerometer is None:
                lacking.append("no extrinsics from depth to accelerometer")
        return lacking

    def write(self, folder, source):
        """Write the whole recording to a new folder. `source` names the topics."""
        lacking = self.missing()
        if lacking:
            raise RecordingError("the recording is not whole: " + "; ".join(lacking))
        folder = pathlib.Path(folder)
        folder.mkdir(parents=True)
        np.save(folder / DEPTH_FILE, np.stack(self._depth.pictures))
        np.save(folder / COLOUR_FILE, np.stack(self._colour.pictures))
        gravity = None
        if self._gravity_wanted:
            gravity = {
                "frame_id": self._accelerometer_frame,
                "unit": "m/s^2",
                "samples": self._accelerations,
                "depth_to_accelerometer": self._to_accelerometer,
            }
        sheet = {
            "format": FORMAT,
            "version": VERSION,
            "source": source,
            "depth": {
                **self._depth.sheet(DEPTH_FILE),
                "metres_per_unit": METRES_IN_DEPTH_UNIT,
                "no_data": 0,
            },
            "colour": self._colour.sheet(COLOUR_FILE),
            "depth_to_colour": self._to_colour,
            "accelerometer": gravity,
        }
        # Last: a folder without it is a recording that was cut short.
        (folder / SHEET).write_text(json.dumps(sheet, indent=2) + "\n", encoding="utf-8")


def _load(path, sheet, kind, dimensions):
    """Read one file of pictures, and hold it against what the sheet says of it."""
    try:
        pictures = np.load(path, allow_pickle=False)
    except (OSError, ValueError, EOFError) as error:
        raise RecordingError(f"{path} cannot be read: {error}") from error
    size = (sheet["lens"]["height"], sheet["lens"]["width"])
    if pictures.dtype != np.dtype(kind) or pictures.ndim != dimensions:
        raise RecordingError(f"{path} holds {pictures.dtype} in {pictures.ndim} dimensions")
    if pictures.shape[1:3] != size or not len(pictures) or pictures.shape[3:] not in ((), (3,)):
        raise RecordingError(f"{path} holds {pictures.shape}, and its lens is of {size}")
    return pictures


def read(folder):
    """Give the sheet, the depth pictures and the colour pictures, red first."""
    folder = pathlib.Path(folder)
    path = folder / SHEET
    try:
        sheet = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        raise RecordingError(f"{path} cannot be read: {error}") from error
    if not isinstance(sheet, dict) or (sheet.get("format"), sheet.get("version")) != (
        FORMAT,
        VERSION,
    ):
        raise RecordingError(f"{path} is not version {VERSION} of a {FORMAT}")
    try:
        if sheet["depth"]["encoding"] != DEPTH_ENCODING:
            raise RecordingError(f"the depth is '{sheet['depth']['encoding']}'")
        if sheet["depth"]["metres_per_unit"] != METRES_IN_DEPTH_UNIT:
            raise RecordingError("the depth is not in millimetres")
        if sheet["colour"]["encoding"] not in COLOUR_ENCODINGS:
            raise RecordingError(f"the colour is '{sheet['colour']['encoding']}'")
        stamps = sheet["depth"]["stamps_ns"]
        if not stamps or not all(isinstance(stamp, int) for stamp in stamps) or not sheet["source"]:
            raise RecordingError(f"{path} does not say when or from what it was recorded")
        depth = _load(folder / DEPTH_FILE, sheet["depth"], "<u2", 3)
        colour = _load(folder / COLOUR_FILE, sheet["colour"], "u1", 4)
    except (KeyError, TypeError) as error:
        raise RecordingError(f"{path} lacks or garbles {error}") from error
    if sheet["colour"]["encoding"] == "bgr8":
        colour = colour[..., ::-1]
    return sheet, depth, colour

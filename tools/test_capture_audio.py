import csv
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import capture_audio


def _frame(frame_type, first_index, payload=b""):
    return struct.pack(
        "<4sBHQ",
        capture_audio.MAGIC,
        frame_type,
        len(payload),
        first_index,
    ) + payload


class _FakeSerial:
    def __init__(self):
        self.buffer = bytearray(b"console output\r\n")
        self.timeout = 0.1
        self.capture_started = False

    @property
    def in_waiting(self):
        return len(self.buffer)

    def __enter__(self):
        return self

    def __exit__(self, *_args):
        return False

    def write(self, data):
        if data == b"S" and not self.capture_started:
            self.capture_started = True
            self.buffer.extend(_frame(capture_audio.FRAME_READY, 0))
            self.buffer.extend(
                _frame(
                    capture_audio.FRAME_METADATA,
                    0,
                    struct.pack("<III", 48000, 3, 8),
                )
            )
            self.buffer.extend(
                _frame(capture_audio.FRAME_RAW, 0, struct.pack("<4i", 10, 11, 12, 13))
            )
            self.buffer.extend(
                _frame(capture_audio.FRAME_S24, 0, struct.pack("<4i", -5, -4, -3, -2))
            )
            self.buffer.extend(
                _frame(
                    capture_audio.FRAME_ZERO_STUFFED,
                    0,
                    struct.pack("<2f", 0.25, -0.5),
                )
            )
            self.buffer.extend(
                _frame(capture_audio.FRAME_RAW, 4, struct.pack("<4i", 14, 15, 16, 17))
            )
            self.buffer.extend(
                _frame(capture_audio.FRAME_S24, 4, struct.pack("<4i", -1, 0, 1, 2))
            )
            self.buffer.extend(
                _frame(
                    capture_audio.FRAME_ZERO_STUFFED,
                    6,
                    struct.pack("<f", 0.75),
                )
            )
            self.buffer.extend(_frame(capture_audio.FRAME_DONE, 8))
        return len(data)

    def flush(self):
        pass

    def read(self, size):
        size = min(size, 7)
        data = bytes(self.buffer[:size])
        del self.buffer[:size]
        return data


class CaptureAudioTests(unittest.TestCase):
    def test_capture_writes_indexed_zero_stuffed_stream(self):
        fake_serial = _FakeSerial()

        with tempfile.TemporaryDirectory() as temp_dir:
            output_root = Path(temp_dir)
            with patch.object(
                capture_audio.serial,
                "Serial",
                return_value=fake_serial,
            ):
                capture_audio.capture("TEST", output_root, 3)

            capture_dir = next(output_root.iterdir())
            expected = {
                "raw.csv": [10, 11, 12, 13, 14, 15, 16, 17],
                "converted_s24.csv": [-5, -4, -3, -2, -1, 0, 1, 2],
            }
            for filename, values in expected.items():
                with open(capture_dir / filename, newline="") as capture_file:
                    rows = list(csv.reader(capture_file))[1:]
                self.assertEqual(
                    [int(row[0]) for row in rows],
                    list(range(8)),
                )
                self.assertEqual([int(row[1]) for row in rows], values)

            with open(
                capture_dir / "decimated_zero_stuffed_48k.csv",
                newline="",
            ) as capture_file:
                rows = list(csv.reader(capture_file))[1:]
            self.assertEqual(
                [int(row[0]) for row in rows],
                list(range(8)),
            )
            self.assertEqual(
                [float(row[1]) for row in rows],
                [0.25, 0.0, 0.0, -0.5, 0.0, 0.0, 0.75, 0.0],
            )


if __name__ == "__main__":
    unittest.main()

import csv
from decimal import Decimal
from pathlib import Path
import tempfile
import unittest

from build_pwm_profile import DEPTH, DURATION, read_profile


class ProfileTests(unittest.TestCase):
    def make_capture(self, directory, records):
        path = Path(directory) / "test.csv"
        with path.open("w", newline="", encoding="utf-8") as stream:
            writer = csv.writer(stream)
            writer.writerow(["Time [s]", "PB3(SCLK)", "PB4(MISO)"])
            writer.writerows(records)
        return path

    def test_timestamps_and_states(self):
        with tempfile.TemporaryDirectory() as directory:
            source = self.make_capture(directory, [
                ("0", 0, 1), ("0.1", 0, 0),
                ("0.100005", 1, 0), ("0.100006125", 1, 1),
                ("7.1", 1, 1),
            ])
            words, manifest = read_profile(source)
        self.assertEqual(words[:2], [(500 << 2) | 2, (613 << 2) | 3])
        self.assertEqual(len(words), DEPTH)
        self.assertEqual(set(words[2:]), {(DURATION << 2) | 3})
        self.assertEqual(manifest["source_start_s"], "0.1")
        self.assertFalse(manifest["pwm_command_boundary_measured"])

    def test_invalid_capture_rejected(self):
        cases = [
            [("0", 0, 0), ("0.1", 1, 1), ("8", 1, 1)],
            [("0", 0, 1), ("0.1", 0, 0), ("0.1", 1, 0), ("8", 1, 0)],
            [("0", 0, 1), ("0.1", 0, 0), ("1", 1, 0)],
            [("0", 0, 1), ("0.1", 0, 0), ("0.10000001", 1, 0), ("8", 1, 0)],
            [("0", 0, 1), ("0.1", 0, 0), ("1", 2, 0), ("8", 1, 0)],
        ]
        with tempfile.TemporaryDirectory() as directory:
            for records in cases:
                with self.subTest(records=records), self.assertRaises(ValueError):
                    read_profile(self.make_capture(directory, records))

    @unittest.skipUnless(Path(__file__).with_name("pwm.csv").is_file(),
                         "raw measurement CSV is external; provide fpga/pwm.csv for source-to-ROM verification")
    def test_real_capture_every_edge(self):
        source = Path(__file__).with_name("pwm.csv")
        words, manifest = read_profile(source)
        with source.open(encoding="utf-8-sig") as stream:
            rows = list(csv.DictReader(stream))
        origin = Decimal(manifest["source_start_s"])
        previous = (int(rows[0]["PB3(SCLK)"]) << 1) | int(rows[0]["PB4(MISO)"])
        position = 0
        for row in rows[1:]:
            state = (int(row["PB3(SCLK)"]) << 1) | int(row["PB4(MISO)"])
            time = Decimal(row["Time [s]"])
            if state != previous and origin < time < origin + 7:
                word = words[position]
                self.assertEqual(word & 3, state)
                error = abs(Decimal(word >> 2) / 100_000_000 - (time - origin))
                self.assertLessEqual(error, Decimal("0.000000005"))
                position += 1
            previous = state
        self.assertEqual(position, manifest["transitions"])
        self.assertEqual(position, 26655)


if __name__ == "__main__":
    unittest.main()

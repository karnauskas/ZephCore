"""Pin port selection for the adafruit_nrfutil west runner."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "zephcore/scripts/west_runners"))
from nrf_dfu_ports import ADAFRUIT_VID, ZEPHCORE_VID, bootloader_port, select_start_port  # noqa: E402


class StartPortTest(unittest.TestCase):
    def test_single_firmware_port(self):
        ports = {"/dev/cu.usbmodem1": ZEPHCORE_VID, "/dev/cu.Bluetooth": None}
        self.assertEqual(select_start_port(ports), ("/dev/cu.usbmodem1", False))

    def test_already_in_bootloader(self):
        self.assertEqual(select_start_port({"COM7": ADAFRUIT_VID}), ("COM7", True))

    def test_ambiguous_or_missing_needs_port(self):
        for ports in ({}, {"a": ZEPHCORE_VID, "b": ZEPHCORE_VID}, {"a": ADAFRUIT_VID, "b": ADAFRUIT_VID}):
            with self.assertRaises(ValueError):
                select_start_port(ports)

    def test_requested_port(self):
        ports = {"a": ZEPHCORE_VID, "b": ZEPHCORE_VID, "c": ADAFRUIT_VID}
        self.assertEqual(select_start_port(ports, "b"), ("b", False))
        self.assertEqual(select_start_port(ports, "c"), ("c", True))
        with self.assertRaises(ValueError):
            select_start_port(ports, "z")


class BootloaderPortTest(unittest.TestCase):
    def test_new_name(self):
        before = {"/dev/cu.usbmodem1": ZEPHCORE_VID}
        self.assertIsNone(bootloader_port(before, before, "/dev/cu.usbmodem1", False))
        now = {"/dev/cu.usbmodem2": ADAFRUIT_VID}
        self.assertEqual(bootloader_port(before, now, "/dev/cu.usbmodem1", True), "/dev/cu.usbmodem2")

    def test_same_name_only_after_it_went_away(self):
        before = {"/dev/ttyACM0": ZEPHCORE_VID}
        now = {"/dev/ttyACM0": ADAFRUIT_VID}
        self.assertIsNone(bootloader_port(before, now, "/dev/ttyACM0", False))
        self.assertEqual(bootloader_port(before, now, "/dev/ttyACM0", True), "/dev/ttyACM0")

    def test_prefers_bootloader_vid_among_new_ports(self):
        before = {"a": ZEPHCORE_VID}
        now = {"x": None, "y": ADAFRUIT_VID}
        self.assertEqual(bootloader_port(before, now, "a", True), "y")
        self.assertIsNone(bootloader_port(before, {"x": None, "z": None}, "a", True))


if __name__ == "__main__":
    unittest.main()

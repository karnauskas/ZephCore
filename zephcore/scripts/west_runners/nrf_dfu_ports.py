# SPDX-License-Identifier: MIT
"""Serial port selection for Adafruit-bootloader DFU.

Ports are given as {device: usb_vid or None}. The application and the
bootloader enumerate with different VIDs, so the bootloader may appear under a
new device name (macOS, Windows) or under the same name after the application's
port has gone away (Linux ttyACM reuse).
"""

ZEPHCORE_VID = 0x2FE3
ADAFRUIT_VID = 0x239A


def select_start_port(ports, requested=None):
	"""Return (device, in_bootloader) to start from, or raise ValueError."""
	if requested:
		if requested not in ports:
			raise ValueError(f"serial port {requested} not found")
		return requested, ports[requested] == ADAFRUIT_VID
	apps = sorted(d for d, vid in ports.items() if vid == ZEPHCORE_VID)
	boots = sorted(d for d, vid in ports.items() if vid == ADAFRUIT_VID)
	if len(apps) == 1:
		return apps[0], False
	if not apps and len(boots) == 1:
		return boots[0], True
	raise ValueError(f"found {len(apps)} ZephCore and {len(boots)} bootloader "
			 "serial ports; pass --port")


def bootloader_port(before, now, app, app_gone):
	"""Return the bootloader's device after a touch on app, or None yet."""
	new = [d for d in now if d not in before or (app_gone and d == app)]
	if not new:
		return None
	boots = [d for d in new if now[d] == ADAFRUIT_VID]
	if len(boots) == 1:
		return boots[0]
	return sorted(new)[0] if len(new) == 1 else None

# SPDX-License-Identifier: MIT
"""West flash runner: Adafruit nRF52 bootloader serial DFU via adafruit-nrfutil.

Enters the bootloader with a 1200-baud touch on the firmware's CDC port, waits
for the bootloader's port and sends build/zephyr/zephyr.zip. No UF2 drive is
mounted.
"""

import sys
import time
from pathlib import Path

from runners.core import RunnerCaps, ZephyrBinaryRunner

sys.path.insert(0, str(Path(__file__).resolve().parent))
from nrf_dfu_ports import PROBE, bootloader_port, is_ack, select_start_port  # noqa: E402

try:
	import serial
	from serial.tools import list_ports
except ImportError:
	serial = None


def _ports():
	return {p.device: p.vid for p in list_ports.comports()}


class AdafruitNrfutilBinaryRunner(ZephyrBinaryRunner):
	"""Runner front-end for adafruit-nrfutil serial DFU."""

	def __init__(self, cfg, port=None, baud=115200, wait=10.0):
		super().__init__(cfg)
		self.port = port
		self.baud = baud
		self.wait = wait

	@classmethod
	def name(cls):
		return 'adafruit_nrfutil'

	@classmethod
	def capabilities(cls):
		return RunnerCaps(commands={'flash'})

	@classmethod
	def do_add_parser(cls, parser):
		parser.add_argument('--port', help='firmware or bootloader serial port '
				    '(default: the only ZephCore or Adafruit bootloader port)')
		parser.add_argument('--baud', type=int, default=115200, help='DFU baud rate')
		parser.add_argument('--wait', type=float, default=10.0,
				    help='seconds to wait for the bootloader port')

	@classmethod
	def do_create(cls, cfg, args):
		return AdafruitNrfutilBinaryRunner(cfg, port=args.port, baud=args.baud,
						   wait=args.wait)

	def _touch(self, device):
		try:
			s = serial.Serial(device, 1200)
		except serial.SerialException as e:
			raise RuntimeError(f'cannot open {device} for the 1200-baud touch '
					   f'(is a serial monitor using it?): {e}') from None
		try:
			s.dtr = False
			s.close()
		except (serial.SerialException, OSError):
			pass  # the device may reset before the port closes

	def _wait_answer(self, device, deadline):
		"""Wait until the bootloader acknowledges PROBE, or the deadline."""
		while time.monotonic() < deadline:
			try:
				with serial.Serial(device, self.baud, timeout=0.2) as s:
					s.write(PROBE)
					data = b''
					until = time.monotonic() + 1.0
					while time.monotonic() < until and not is_ack(data):
						data += s.read(16)
					if is_ack(data):
						return True
			except serial.SerialException:
				pass  # enumerated but not yet openable
			time.sleep(0.25)
		return False

	def _enter_bootloader(self):
		ports = _ports()
		try:
			device, in_bootloader = select_start_port(ports, self.port)
		except ValueError as e:
			raise RuntimeError(str(e)) from None
		if in_bootloader:
			self.logger.info(f'Bootloader already on {device}')
			return device
		self.logger.info(f'1200-baud touch on {device}')
		self._touch(device)
		gone = False
		deadline = time.monotonic() + self.wait
		while time.monotonic() < deadline:
			time.sleep(0.25)
			now = _ports()
			gone = gone or device not in now
			found = bootloader_port(ports, now, device, gone)
			if found:
				self.logger.info(f'Bootloader on {found}')
				return found
		raise RuntimeError(f'no bootloader serial port appeared within {self.wait:g} s')

	def do_run(self, command, **kwargs):
		if serial is None:
			raise RuntimeError('could not import pyserial')
		nrfutil = self.require('adafruit-nrfutil')
		package = Path(self.cfg.build_dir) / 'zephyr' / 'zephyr.zip'
		if not package.is_file():
			raise RuntimeError(f'{package} not found: install adafruit-nrfutil and '
					   'rebuild with --pristine to generate the DFU package')
		device = self._enter_bootloader()
		if not self._wait_answer(device, time.monotonic() + self.wait):
			raise RuntimeError(f'bootloader on {device} does not answer DFU packets: close any '
					   'program using the port, double-tap reset and run west flash again')
		self.check_call([nrfutil, 'dfu', 'serial', '--package', str(package),
				 '-p', device, '-b', str(self.baud), '--singlebank'])

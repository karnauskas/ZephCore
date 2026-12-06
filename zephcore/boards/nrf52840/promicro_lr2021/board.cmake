# SPDX-License-Identifier: MIT

board_set_flasher_ifnset(adafruit_nrfutil)
board_finalize_runner_args(adafruit_nrfutil)
include(${ZEPHYR_BASE}/boards/common/uf2.board.cmake)

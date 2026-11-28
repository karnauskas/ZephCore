# Architecture decision records

One decision per file: Context / Decision / Consequences / Status. Recorded 2026-09-25 at the end of the
restructure; most describe decisions taken earlier. The system view is in [../DESIGN.md](../DESIGN.md).

| # | Decision |
|---|---|
| [0001](0001-esp32-boot-and-flash-layout.md) | ESP32 boot: simple boot for plain builds, MCUboot for OTA builds and releases |
| [0002](0002-esp32s3-native-usb-companion.md) | ESP32-S3 companions use native USB; `start dfu` restores USB-Serial-JTAG |
| [0003](0003-devicetree-overlay-precedence.md) | Devicetree overlays: board.overlay first, conf-paired after it |
| [0004](0004-ble-privacy.md) | BLE privacy off on nRF/MG24, on for ESP32-S3 (identity advertising) |
| [0005](0005-zephyr-main-pin.md) | Track Zephyr `main`, pinned; the migration changes not to undo |
| [0006](0006-sx126x-rx-duty-cycle-and-busy-gating.md) | SX126x RX duty cycle and four-layer RX-busy gating |
| [0007](0007-adaptive-contention-window.md) | Adaptive contention window instead of static tx/rx delays |
| [0008](0008-storage-and-settings-backend.md) | Storage layout, power-loss writes, BLE bonds in NVS |
| [0009](0009-wifi-companion-boards.md) | WiFi companion boards and contact counts |
| [0010](0010-adaptive-advertisements.md) | Opt-in adaptive periodic mesh advertisements |
| [0013](0013-backward-clock-corrections-slew.md) | A backward clock correction is slewed at 1/12, never stepped; only `clkreboot` steps back |
| [0014](0014-repeater-twin-guard.md) | A repeater does not re-flood a damaged copy (1-24 bits off) of a flood it forwarded; `twin.guard`, default on |
| [0015](0015-forwarder-role.md) | Forwarder role: two radios, one node, forward only (never repeat); `prefs_b.json` and `fwd` rules |
| [0016](0016-sx126x-on-shared-lora-radio.md) | The native radios (SX126x, LR11xx, LR20xx) run on upstream's `lora_radio.c`: generic hooks in patch 0021, ZephCore operations in `lora_radio_zc.c` |
| [0011](0011-lithuania-radio-defaults.md) | Match Atviras Tinklas radio defaults |
| [0011](0011-esp32-companion-ble-ota.md) | ESP32 companions update over BLE with MCUmgr (sysbuild builds; `ble_ota: false` opts a board out) |
| [0012](0012-clock-fusion-diagnostics.md) | Add drift and confidence to mesh clock fusion |
| [0013](0013-adaptive-power-budget.md) | Opt-in adaptive power budget |
| [0014](0014-radio-startup-recovery.md) | Validate startup and retain last-known-good modem configuration |
| [0015](0015-companion-location-privacy.md) | Companion location privacy |
| [0016](0016-mqtt-websocket-auth.md) | MQTT WebSockets and node identity authentication |
| [0017](0017-recovery-and-power-observations.md) | Opt-in recovery and raw power observations; automatic policy deferred |
| [0018](0018-lithuania-radio-defaults.md) | Match Atviras Tinklas radio defaults |
| [0019](0019-observer-mqtt-slots.md) | Resource-bounded observer MQTT slots and compatible broker presets |
| [0020](0020-forwarding-filters.md) | Shared forwarding filters with JSON-only preferences |
| [0021](0021-power-saving-controls.md) | Power-saving controls and guarded RX profiles |
| [0022](0022-six-mqtt-slots.md) | Correct MQTT capacity detection and support six PSRAM collectors |
| [0023](0023-packet-filter-abuse-controls.md) | Source-aware packet filtering, flow/reply controls and duplicate cancellation |
| [0024](0024-unified-forwarding-filter.md) | One forwarding filter with a master switch |
| [0025](0025-emergency-caps-and-table-reclaim.md) | Emergency type caps and one-off source reclaim |

# ADR 0026 — Correct MQTT capacity detection and support six PSRAM slots

Status: Accepted, 2026-11-21. Amends ADR 0023's capacity and TLS budgets.

## Context

XIAO ESP32-S3 observers exposed only two collectors despite 8 MB PSRAM and
425,984 bytes in the chosen SRAM region. The Kconfig call
`$(dt_chosen_reg_size_int,zephyr,sram)` split the chosen property at its comma,
looked up `zephyr`, and returned zero. PSRAM builds therefore selected the
two-slot fallback, while non-PSRAM builds selected one. Previous build reports
incorrectly labeled these as five and two slots; ADR 0023's historical table
is corrected accordingly.

The same reviewed reference revision,
[agessaman/MeshCore 860011d2](https://github.com/agessaman/MeshCore/blob/860011d2dc4d01ecc3719f795821e4a755970a53/src/helpers/MQTTPresets.h),
defines six persistent slots and six runtime slots with PSRAM. Our five-slot
ceiling also prevented matching that interface.

## Decision

Use Zephyr's canonical `$(DT_CHOSEN_Z_SRAM)` variable in the chosen-register
query, as upstream's `arch/Kconfig` does. Gate on memory capability, not board
names. Observer defaults/limits are six with PSRAM plus at least 256 KiB chosen
SRAM, two with sufficient SRAM or PSRAM, and one otherwise. Repeater uplinks
keep their one-slot default. Existing independent workers and bounded queues
remain unchanged.

Persist six slots under `zc.uplink`, including dormant slots on lower-capacity
builds. Old five-slot JSON retains its settings and initializes slot six to
`none`. The 404-byte legacy migration prefix and frozen binary codecs do not
change. CLI syntax already handles six indexed slots.

Six-slot builds reserve six TLS/WebSocket contexts and 300,000 bytes for the
shared TLS heap in PSRAM: six times the existing one-session 50,000-byte budget.
Queue payloads also remain external; worker stacks and kernel controls stay
internal. Existing network-context and descriptor budgets cover six MQTT
connections plus DNS/SNTP. No packet-path heap allocation is introduced.

## Validation and limits

Host tests compile the production parser with six active slots, test the sixth
collector and slot bounds, and round-trip sixth-slot settings with a smaller
active budget. Old five-slot JSON is covered. CI checks the actual generated
Kconfig budgets for TTGO (1), Heltec V3 (2), Heltec V4 and XIAO ESP32-S3 (6).

Compilation reserves resources for six connections even when some slots are
disabled. Successful builds do not establish simultaneous live TLS memory peaks
or packet-delivery rates. Hardware validation of six connected collectors remains
outstanding; no arbitrary larger connection count is claimed.

The quick host profile passes 218 cases. The production publisher boundary also
runs with six slots, pinning delivery to all six queues, sixth-slot filtering
and slot-specific reconnect. Isolated observer builds pass with these actual
generated budgets and linker-region sizes (bytes):

| Board | Slots | DRAM0 used / available | External DRAM region used |
| --- | ---: | ---: | ---: |
| XIAO ESP32-S3 | 6 | 375,600 / 399,108 | 2,184,352 |
| Heltec V4 | 6 | 380,360 / 399,108 | 2,184,352 |
| Heltec V3 | 2 | 384,248 / 399,108 | — |
| TTGO LoRa32 | 1 | 194,304 / 196,608 | — |

The Heltec V3 repeater-uplink sysbuild also passes and retains one active slot.
On XIAO, a controlled comparison with the old two-slot capacity bug adds 85,792
DRAM0 bytes and 257,888 external-region bytes; the flash region remains 875,780
bytes (ELF text decreases by 96 bytes). Region accounting includes alignment
and mapped gaps; these are compile measurements, not runtime heap/stack peaks.
No original `zephyr/` source was modified for validation.

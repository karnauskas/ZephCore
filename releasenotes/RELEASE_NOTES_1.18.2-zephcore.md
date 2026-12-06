# ZephCore 1.18.2-zephcore

Firmware updates over Bluetooth for ESP32 companions, and packets the radio never checked are no
longer repeated.

> [!NOTE]
> A normal upgrade keeps your identity, settings, contacts and phone pairing.

---

New devices now start at 10 dBm TX power instead of 22 dBm, unless the board
sets its own default. Devices that already saved a TX power keep it;
`set tx default` now selects 10 dBm.

Repeater uplink USB help now lists MQTT presets and collector settings.
Repeater, observer, room-server and KISS-modem builds no longer print Kconfig
warnings about Bluetooth settings; Bluetooth settings now load only for BLE
companions. Board ports set the BLE model name with `CONFIG_ZEPHCORE_BLE_MODEL`.
MQTT status messages now report the firmware build in `client_version`, e.g.
`zephcoretomqtt/1.1/1.18.2-zephcore-7dc38e3f` (`-dirty` for an uncommitted build).
Observers and repeater uplinks now include their name in the MQTT offline
message. CoreScope no longer replaces the node's name with its public key after
a disconnect.
`set uplink.enable on` now survives the reboot it asks for; before, it was
never saved and the uplink came back disabled. Repeater uplinks also answer
`get wifi.status`.
A repeater can start its uplink using a preset endpoint after reboot.
The uplink also accepts `set wifi.ssid` and `set wifi.psk`.

Repeaters and room servers no longer send a LoRa advert at startup.

Path hash mode `0` now selects mode `1` (two bytes per hop). This also applies
to factory defaults and older saved settings.

Give a pingbot a nickname with `set pingbot.nick @foo` and call it with
`!ping @foo` in `#test`. Unnamed bots answer bare `!ping`. The nickname also
applies to `!sping`: a named bot answers only `!sping @foo`.

MeshCore web-configurator backups now receive a plain numeric `adc.multiplier`;
voltage details move to `get adc.status`. Adaptive delay diagnostics are omitted
from exports, and incomplete region replies disable the GUI region editor instead
of exposing a partial tree. Repeater/room-server import and export use the site's
JSON file and existing USB CLI; internal `prefs.json` remains separate.

Observer and repeater-uplink TLS builds disable the P-256-only PSA driver to
avoid the partial ECC acceleration build error while retaining P-384 support.

New and reset preferences default both `advert.interval` and
`flood.advert.interval` to `0`. Existing saved intervals are preserved. With both
at zero, repeaters are hidden from node discovery.

Repeater and room-server builds without a LoRa device now compile: the unused
mesh event loop is excluded along with its radio-dependent role state.

MQTT status `firmware_version` now includes the Git commit and `-dirty` marker
for observers and repeater uplinks, matching text version responses.

Observer and repeater uplink time sync now defaults to `lt.pool.ntp.org`.
The server can be overridden with the `CONFIG_ZEPHCORE_NTP_SERVER` build setting.

`help`, `.help` and `?` now describe the commands available for the running role. USB
prints the full list; app and mesh replies include `help <start>` continuations.

The XIAO ESP32-S3 + WIO-SX1262 now reports `Xiao S3 WIO` as its hardware
model, matching original firmware in MQTT, board queries and BLE information.

## Additional packet filters

Repeater forwarding gains opt-in hop/rate, advert-origin,
path, channel and readable-content filters, with dry-run and airtime diagnostics.
REQ budgets are independent per observable source/destination pair, so one poller
cannot consume the whole type's allowance. Added configurable group-text flow
scoring, repeater reply-trigger controls, and cancellation of eligible pending
flood duplicates. New enforcement starts off; the existing three filter switches
and saved choices are preserved. Settings use `prefs.json` only. Off-grid companions
can include the same engine with `boards/common/packet_filter.conf`; default companion
images omit filtering. `filter 1byte`, `filter data` and `filter public` now share
the same build flag and help section as the other filters. Saved switch values
remain preserved when the feature is compiled out.

Start with `filter dryrun on`, then `filter on`, and inspect `filter status` and
`filter stats`. Enable scoring/cancellation separately with `filter flow on` and
`filter cancel on`. Source attribution is limited by the wire format; full tables
pass new sources rather than starving unrelated traffic. Flow thresholds remain
hardware-unverified. See [CLI details](../docs/CLI_commands.md#advanced-forwarding-and-abuse-filters).

## Bluetooth updates for ESP32 companions

ESP32 companions can now be updated from a phone over Bluetooth, the way nRF companions already
can. Send `start ota` (or pick DFU / BLE OTA on the device's screen menu): the node opens an
update window for 10 minutes and keeps running. Then, in **nRF Connect Device Manager** (iOS and
Android), connect to the node, pair with its PIN if asked, and upload the `<board>-update.bin`
from the release (choose "Confirm only"). The node restarts on the new firmware by itself and
keeps your identity, settings, contacts and pairing. An update takes about a minute from a phone.

- Use the `-update.bin`, not the `-merged.bin`: the merged file is for flashing over USB.
- The Nordic DFU app used for nRF boards does not work here; use nRF Connect Device Manager.
- The first update to this version still goes over USB or the web flasher. From then on, updates
  can go over Bluetooth.
- `stop ota` closes the window early. Only a phone paired with the node's PIN can upload.
- Available on the Heltec V4, V4.3, V4 R8 and Wireless Tracker V2, LilyGo T3S3, Meshnology W12,
  Station G2, and the XIAO ESP32-S3 and ESP32-C3. The Heltec V3, Heltec Wireless Tracker, LilyGo
  T-Lora C6 and XIAO ESP32-C6 do not have the memory for it next to their WiFi companion, and the
  classic ESP32 boards (T-Beam) cannot boot an update this way; they update over USB as before.

On boards without an over-the-air update, `start ota` used to answer as if it was rebooting into
an update mode and then did nothing; it now says that the build has no OTA. Selecting DFU on the
screen menu of an ESP32 board no longer blanks the screen and leaves the node in an undefined
state.

## Other changes

- **Packets the radio never checked are no longer repeated.** A LoRa header can say a packet
  carries no CRC, and the radio then passes it on without checking it. MeshCore always sends a CRC,
  so such a packet is a misread header or noise; it is now dropped like a packet with a bad CRC, on
  every radio type. It is rare (one in about 48 000 receptions on a busy repeater) and it does not
  explain the damaged packet copies seen on map.meshcore.hu.
- **Companions ignore empty contact slots.** A temporary contact slot that had been cleared could
  still be matched as a sender with no key, so a crafted message could be taken as coming from it.
  Such slots are now skipped everywhere a contact is looked up (from upstream MeshCore).
- **Repeater and room server duplicate counters stop at 65535** in the stats the app shows, instead
  of starting again from 0 on a busy node (from upstream MeshCore).
- **ProMicro boards flash over serial DFU.** For a source build of `promicro_sx1262` or
  `promicro_lr2021`, `west flash` now puts the board into its bootloader with a 1200-baud touch and
  sends the update with `adafruit-nrfutil`, without mounting the UF2 drive. A board already in DFU
  mode is found too. `west flash -r uf2` keeps the old drag-and-drop route.

- **Zephyr updated to a newer main.** The base system moves forward by about 1,100 upstream commits, including Bluetooth host fixes. Nothing changes in how the nodes are used.

## Compact ping replies

Public `!ping` replies now use `@[Alice] Pong -97(good)/-0.25(fair) ABCD,1234`
after the normal sender prefix. RSSI/SNR have short quality hints, hop IDs have
no labels or counts, and direct replies omit IDs.

## Duty cycle and packet handling

A repeater now stays within its duty-cycle budget when other nodes' requests pass
through it. Before, any forwarded request let every queued packet bypass the budget.
Only this node's own management replies may still go out while the budget is used up.
RSSI readings in antenna statistics, pingbot replies and uplink reports now always
belong to the packet being handled, and received packets wait instead of being lost
while the packet pool is full.

LEDs are off by default on new devices and after `set leds default`; turn them on
with `set leds on`. Devices that already saved an LED setting keep it.

## Power and resilience

- MQTT broker workers on observers and repeater uplinks now sleep until a packet
  is queued or a keep-alive is due, instead of waking every 100 ms.
- `set mqtt.batch <seconds>` (observer and repeater uplink, default 0) lets the
  MQTT worker sleep between publishes so WiFi can power-save; packets reach the
  collector up to that many seconds late. Watch `dropped` in `get mqtt.status`.
- With RX power saving armed, the radio's periodic noise-floor sample now runs at
  a quarter of the usual rate (at least once a minute).
- Companions without an app connected, a contact dump running or a lit display
  now wake every 30 seconds for housekeeping instead of every 5.
- `stats-pool` (USB) shows packet-pool free slots, the low-water mark and refused
  allocations.
- `filter cap <type> <limit> <seconds>` adds an optional emergency ceiling per
  packet type for floods of spoofed sources (off by default), and a full filter
  table now makes room for new sources by reusing one-off ones.

## One forwarding filter

The `filter 1byte|data|public` switches and the advanced forwarding rules are now
one filter. `filter off` turns off every rule, `filter dryrun on` makes every rule
only count, and `filter reset` restores all filter settings, including
`1byte off, data on, public off`. `filter` and `filter status` now print one
summary, for example `> Filter: on, 1byte off, data on, public off, rules: none`:
the master switch, the three switches, every advanced rule you have set, and drop
totals. `filter stats data` (also `1byte`, `public`) reports the switches' drops.

The master switch is on by default, so upgraded nodes forward exactly as before.
Advanced rules now have no effect until you set them: hop ceilings and rate and
reply limits default to `0`, which means off (`filter hops <type> 0` used to block
that type). If advanced filtering was off before the upgrade, its saved rule values
are cleared. If it was on, they are kept; if dry-run was also on, `data` now only
counts until you run `filter dryrun off`.

The `#wardriving` policy is now part of the forwarding filter: use
`filter wardriving allow|scoped|block` (`set wardriving` still works). It now also
applies to off-grid companions, appears in `filter` and `filter stats wardriving`,
and follows `filter off`, `filter dryrun` and `filter reset`. Saved settings carry over.

ACL forwarding priority now applies only to admins and no longer bypasses rate,
channel or content rules. Replayed logins and requests no longer use up a client's
reply allowance. A replayed old advert can no longer block a node's next advert under
`filter advert`. A soft rate cutoff can now let the last packet up to the limit through.

## Antenna measurement statistics

Companions and repeaters now offer antenna measurements through local and
authorized remote MeshCore CLI sessions. Remote replies use short key prefixes
to fit all readings in one response. Use
`antenna reset`, `antenna probe`, then `antenna` and `antenna <0..7>` to compare
direct neighbours. Up to eight neighbours have RSSI/SNR minimum, mean and maximum
readings, with quality words describing each mean on the same scale as ping
replies. Remote replies use four-byte key prefixes and omit age to fit the labels.
Probe replies also report how the neighbour heard your transmission
(SNR only). Statistics live in RAM and clear on reboot; probes run only on request.

`antenna link <0..7>` and `antenna links` show how well each stored neighbour's
relays reach you: how often it delivers new floods first, how often it only
repeats, and the RSSI/SNR of those packets. The last-hop hash of a flood is not a
verified identity, so a relay counts only when it matches one stored neighbour.

Collection is off by default to save power: enable it with
`set antenna.stats on` (saved; `get antenna.stats` shows the state). Neighbours
first heard at excellent signal (RSSI -70 dBm or better, or SNR 10 dB or better)
are not added, leaving the eight slots for the distant nodes you are measuring.

## Runtime TX-power changes

Fixed radio replies stopping after `set tx`, including on the XIAO nRF52840.
A changed power setting needs a full modem configuration; the common radio
adapter now exits RX before that configuration, as required by the driver.
Normal direction-only switches keep their existing fast path.

## Observer MQTT slots and compatible presets

Observers can configure independent MQTT broker slots using `set mqttN.preset`,
`get mqtt.presets`, per-slot packet filters and `get mqttN.diag`. The preset
catalog matches Gessaman observer revision `860011d2`, including transports,
authentication, topic styles and retain policies. Supported slot counts follow
available SRAM/PSRAM resources; query `get mqtt.capacity` on the running build.
Existing single-broker credentials migrate into `prefs.json` and keep their
primary connection. Fresh observers default to the Let's Mesh US/EU presets.
The observer remains listen-only. Hardware multi-session validation is pending.

## Forwarding filters

Repeaters and off-grid companions now support `filter`, `filter 1byte on|off`,
`filter data on|off` and `filter public on|off` through local and authorized remote
CLI. Defaults are `1byte off`, `data on`, `public off`: group data and reserved/raw
payloads are no longer forwarded by default; use `filter data off` to restore
their previous forwarding policy. Public filtering authenticates the channel MAC
without decrypting and preserves unrelated channels sharing its hash byte.
Choices save immediately in `prefs.json` and survive upgrades. Local reception
is unchanged; rooms and observers remain non-forwarding.

## Power-saving controls

Added `get/set radio.rxps` profiles, manual timing and requested/effective RX
status for companions, repeaters, room servers and observers. Settings save in
`prefs.json`; RXPS remains off by default. `set rxduty` now applies live.
Timing guards retain continuous RX when duty cycling cannot safely fit the
configured preamble. Experimental levels 9–10 are unavailable.

Capable ESP32 room servers now use the repeater light-sleep policy. Fresh server
GPS settings default to daily acquisition; saved intervals remain unchanged.
Companion authorized remote CLI supports power-saving and GPS controls.
Hardware battery-current, wake and reception-loss measurements remain pending.

## Same-path ping replies

Companions and repeaters now support `!sping` in public `#test`. Enable it with
`set spingbot on` (default off); `get spingbot` shows the setting. Replies use
the same compact Pong format as `!ping` and follow the recorded hop path in
reverse using direct routing, with no flood fallback. The setting persists
independently from `pingbot`. Hardware reverse-route testing is pending.

## Firmware build revision

Text `ver` responses and observer `get version` now include the Git commit,
with `-dirty` for local changes. Incremental builds refresh this metadata without
reconfiguring. Protocol, BLE and release version strings keep their existing
format; source archives without usable Git metadata show `unknown`.

## Observer identity restore

Observer USB CLI now supports `set prv.key <128-character hex>` to restore a
64-byte expanded Ed25519 private key. Validation and storage errors are reported;
run `reboot` after a successful save to apply the identity to MQTT and topics.
Existing WiFi, broker and other settings remain intact.

Observer USB CLI also supports `get prv.key` (`get priv.key` alias), returning
the full active expanded private key as 128 hex characters for backup/restore.
A saved replacement becomes the active exported identity after reboot.

MQTT slot server/port queries now show the selected preset endpoint instead of
empty custom overrides and port 0. Custom port queries honor URL port precedence.

Enabled PEM CA parsing in MQTT builds. Preset brokers supply PEM roots; without
that parser, TLS rejected them with `EINVAL` (`-22`) before MQTT could connect.

## Six MQTT collectors on PSRAM observers

Fixed the SRAM-capacity query that incorrectly limited PSRAM observers to two
collectors. XIAO ESP32-S3 and Heltec V4 observers now expose six MQTT slots,
matching the reference firmware. Larger non-PSRAM targets expose two; small
non-PSRAM targets retain one. Existing settings are preserved and slot six
starts disabled. Query the build's limit with `get mqtt.capacity`.

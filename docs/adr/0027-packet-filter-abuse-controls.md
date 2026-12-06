# 0027: Bounded packet filters with source fairness

Status: Accepted, 2026-11-22. Controls, defaults and reset amended by [ADR 0028](0028-unified-forwarding-filter.md).

## Evidence and problem

The existing SaveMeshcore controls only select one-byte-path, data and Public-channel
forwarding exclusions. They have no independent request budgets, content rules,
flow scoring, local reply controls or pending-forward cancellation.

Reviewed Dutch-MeshCore revision
[`0c5ddd761af764a07cefdebf843974dbb193f364`](https://github.com/Dutch-MeshCore/MeshCore/tree/0c5ddd761af764a07cefdebf843974dbb193f364):
`docs/packet_filter_reference.md`, `examples/simple_repeater/Filter.{h,cpp}`,
`AdvertLimiter.h`, `Limiter.h`, `RateLimiter.h`, `MessageContent.h`, `MessageAge.h`,
`PathBlock.h`, `SenderRules.h` and `FilterStats.h`. Its `Filter::allowPacketForward`
uses one limiter per packet type. A noisy source can therefore exhaust a shared
allowance and deny unrelated traffic. Its advert cache uses four-byte origin
prefixes; channel blocking uses channel-hash matching without authenticating the
channel. Those identities can collide. This integration implements the requested
M3, M5, M8 and M10 additions rather than inheriting those weaknesses.

## Decision

Keep the existing `filter 1byte|data|public` settings and defaults. Add an independent
`PacketFilter` policy, disabled by default, shared by repeater and off-grid companion
forwarding on every board that enables the feature. `CONFIG_ZEPHCORE_PACKET_FILTER`
defaults on for repeaters; companion builds opt in with `packet_filter.conf`. Default
companion builds, rooms and observers omit the advanced state and commands.
The same flag gates the three legacy forwarding checks and every `filter` CLI/help
entry. Their existing three JSON keys remain serialized in disabled builds to
preserve saved choices across feature composition changes.
Settings live under `zc.packet_filter` in `prefs.json`; binary codecs remain frozen.
No wire fields change. New fields do not require a legacy binary format migration.

Per-type rate configuration normally selects budgets in a 32-entry fixed table
(16 on builds with at most 64 KiB chosen SRAM). Scored
group flows use separate rate and score entries; reply classes have independent entries. REQ,
RESPONSE, TXT_MSG and PATH use the observable destination/source byte pair plus
packet type. ANON_REQ uses destination byte plus the complete source public key;
adverts use the complete origin public key. Readable plain group text uses channel
key plus a digest of its displayed sender. ACK, TRACE, non-plain/opaque group traffic
and unidentifiable packets have no safe source key: they bypass rate/flow attribution,
not hop/path/channel/framing checks. There is no aggregate type bucket.

One-byte request identities can collide; they are not authentication. Displayed
sender names can be changed or spoofed. Advert full keys avoid prefix collisions.
Existing entries retain their allowance while active. Free or expired entries accept
new keys, using each stored entry's own expiry rather than the incoming class's
window. At capacity an untracked key passes and increments `table_full`, rather
than sharing a global bucket or evicting an active legitimate flow. Identity churn
can consequently evade limiting; this is bounded fairness, not Sybil resistance.
Counters per cached source disappear when that entry is reused; aggregate counters
remain until `clear stats` or reboot.

The advert cache normally holds 64 full public keys (16 on those small-SRAM builds), not the reference's 256 four-byte
prefixes, to bound RAM without confusing prefix collisions. It replaces the entry
with the greatest monotonic age. A repeat within the advert window is rejected
before charging that source's normal rate budget. An advert opens or refreshes
the window only after passing the rate check and, with a valid clock, only when
its own timestamp lies within the window (amended 2026-11-28: a replayed old
advert could otherwise block the origin's new one). Cache contents never persist.

Block named channels only after MAC verification; a channel-hash collision alone
never establishes membership. Content rules decrypt Public or explicitly watched
`#name` channels only. The malformed Public scan and age rule follow the reference's
unset-clock cutoff (2026-01-01). General GRP_TXT ciphertext framing is validated even
with the optional malformed-content scan off. Rule lists retain their order;
matching names are text, not verified identities. Timers use monotonic milliseconds.

M3 is an opt-in heuristic for readable plain group text. A separate per-flow score
adds 3 for a rapid long (at least 64 encrypted payload bytes) or repeated-body
message, 2 for a rapid same-length message, otherwise 1. The first message has no
score. Default rapid interval is 20 seconds, threshold 12, decay one point per
30 seconds. Idle gaps do not add points. These are configurable starting values,
not hardware-calibrated abuse classifications; a sustained legitimate bot can match.

M8 limits reply-triggering repeater requests by complete requester key and request
class, including direct routes. REQ classes use the decrypted request code;
anonymous classes have a separate namespace. Default is five triggering requests
per 60 seconds while advanced filtering is on; zero disables it. A request can
produce a path return plus a response, so this bounds those replies to twice the
configured request allowance, not one packet per token. Authenticated admin logins, CLI messages and
required message ACKs are exempt; ordinary admin telemetry/status RPCs are limited. Existing discovery, anonymous-request and failed-login
limiters are unchanged; unidentifiable discovery is not reassigned a fictitious source.

M10 runs after core duplicate handling, retaining contention evidence before
finalizing a cancelled pending entry. The dispatcher owns cancellation: only queued
received/forwarded floods qualify, with exact header/payload and transport-code
matches, equal path hash width, and received hop count at least the queued count.
That requires evidence of equal or further propagation. Local sends, direct replies
and an already active TX are excluded. Each cancelled queue slot is released once;
no TX airtime is charged. A dry-run observation counts each pending copy once and
keeps it queued. Locally held/re-originated packets are conservatively ineligible.

A resource check found that enabling the complete engine on a LoRa-E5 companion
exceeded flash by 22,512 bytes and RAM by 2,156 bytes. A clean pre-change build at
`9dda6078303eaf9c7f44085c3d94b8b3ececcf14` also overflows companion flash
(by 10,340 bytes), so that part is an existing limitation, not attributed to this feature.
The repeater at the original 32/64 table capacities exceeded RAM by 2,276 bytes;
16/16 capacity defaults for at most 64 KiB SRAM remove 3,008 bytes of table storage
in the final implementation, including per-entry expiry.
The flow budget is configurable within 8–32 entries and advert cache within 8–256;
`filter capacity` reports the compiled values. The requested repeater role
remains enabled on all boards. Companion opt-in is a feature composition choice,
not a board-name gate: capable builds can enable the same implementation, while
default companion builds omit forwarding filter code while retaining its saved
three-switch settings. CI compiles the
opt-in RAK4631 companion fragment. No radio/scheduler watchdog or unrelated memory
tuning is used to conceal the resource cost.

For eligible floods, evaluation stops at its first rejection: framing, hop/hash/path,
channel/content validation, advert-origin window, per-source rate, sender/text
rules, then flow score. ACL priority (admin entries only; amended 2026-11-28)
skips the hop, hash and path conditions and never the rate, content or flow
rules, for every packet type. Direct forwarding
still bypasses that budget; local M8 reply controls apply independently.

## Compatibility and verification

`filter` keeps the old three-switch reply; `filter status` is the advanced summary.
Commands are case-sensitive, bounded and work over existing authorized CLI paths.
Changes save immediately and roll back on save failure. Reset affects advanced
preferences and caches only, preserving legacy switches and aggregate counters.
Rule replacements reset that rule's throttle state after successful persistence.
Query formatting is compact and clipped replies end in `..`; single-type hop/rate
queries avoid clipping a configured type. Setters generally use `> Filter: OK`.

All state is fixed-size, main-thread-owned and heap-free in the packet path. No
polling, periodic reboot, watchdog or peripheral-driver change is introduced.
Host tests cover independent request pairs and a 19-second poller, content/crypto
fixtures, collisions, malformed input, cache capacity/expiry, scoring/decay, replies,
JSON compatibility, save failure and queue ownership. No hardware verification is
claimed. Build results and measured flash/RAM changes are recorded in architecture.

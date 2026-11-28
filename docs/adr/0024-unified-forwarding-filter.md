# 0024: One forwarding filter with a master switch

Status: Accepted, 2026-11-28. Amends ADR 0020 and ADR 0023.

## Context

ADR 0020 added the SaveMeshcore switches (`1byte`, `data`, `public`) and ADR 0023
added the Dutch-MeshCore rules as a separate engine. The two did not share
controls: `filter off`, `filter dryrun` and `filter reset` reached only the newer
rules, the switches had no drop counters, and two command handlers split the
`filter` namespace. Operators could not see or stage the whole forwarding policy.

## Decision

`helpers/PacketFilter` is the only forwarding filter. It evaluates the switches
first (on every route, with no ACL exemption) and the flood rules after them,
through one drop path, one set of counters and one command handler.

- `filter on|off` is a master switch for every rule, switches included. It
  defaults **on**, because the `data` switch was enforced unconditionally before.
- `filter dryrun` counts every rule's drops without enforcing any of them.
- `filter reset` restores every filter setting: master on, dry-run off, switches
  `1byte off, data on, public off`, and the flood rules' defaults.
- With the master on by default, the flood rules' defaults have no effect: hop
  ceilings `0` (now meaning off; it used to block the type), rate limits `0`,
  reply limit `0`, and no content rules. Ciphertext framing is checked only when
  a rule reads group text. The reference's suggested hop and rate values are no
  longer applied as defaults.
- The switches stay in `NodePrefs.forward_filters` under `zc.filter_1byte`,
  `zc.filter_data` and `zc.filter_public`, so builds without the engine keep the
  saved choices. The master switch saves as `zc.packet_filter.on`.

## Migration

A file without `zc.packet_filter.on` predates this decision. Its
`zc.packet_filter.enabled` (the old advanced-only switch) is read once:

- `enabled` 0 or absent: the advanced rules were never enforced, so they are
  replaced by the new no-effect defaults; master on, dry-run off. Forwarding is
  unchanged. Advanced settings saved while disabled are discarded.
- `enabled` 1: every advanced setting is kept; master on. If dry-run was on, it
  now also covers the switches, so the `data` switch only counts until dry-run
  is turned off.

The `enabled` key is no longer written. Binary codecs are unchanged.

Amended 2026-11-28: the `#wardriving` policy is a rule of this filter too
(`filter wardriving`, alias `set wardriving`), stored beside the switches in
`ForwardFilters` under its existing key `zc.wardriving`, now saved by companions
as well. It is checked with the switches, before any priority exemption.

## Consequences

Bare `filter` and `filter status` print one summary that starts
`> Filter: on, 1byte off, data on, public off, rules: …`. The SaveMeshcore reply
`> 1byte off, data on, public off` is no longer returned verbatim; the three
`name state` pairs keep their wording and order inside the summary. The
switch commands keep their syntax, replies and save behaviour. `filter status`,
`filter stats 1byte|data|public` and `filter stats air` include the switches.
Switch drops are evaluated after region, hop-limit and loop checks, which changes
only which reason counts a packet, not whether it is forwarded.

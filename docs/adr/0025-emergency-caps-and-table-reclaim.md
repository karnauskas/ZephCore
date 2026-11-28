# 0025: Emergency type caps and one-off source reclaim

Status: Accepted, 2026-11-28. Amends ADR 0023.

## Context

ADR 0023 rate-limits each observable source or request pair independently, so one
busy source cannot spend another's budget. Two gaps remained, both reachable by
anyone who can transmit:

- Sources are unauthenticated one-byte hashes, names or keys. A flood that varies
  them gets a fresh budget per value, so per-source limits do not bound the total.
- The 16-32-entry source table fails open when full. Churned one-off sources fill
  it, after which every new source is untracked and unlimited.

## Decision

**Emergency caps.** `filter cap <type> <limit> <seconds>` (`zc.packet_filter.capN`,
limit 0 = off by default) bounds the total of one payload type forwarded per fixed
window. It is checked last, after hop/path, channel, advert window, per-source
rate, sender/text and flow rules, so it counts only packets that every fairness
rule admitted, and it is reported as its own drop reason (`cap`). Dry-run counts it
like any other rule.

Starvation assessment, as the reference integration requires: a cap is one shared
bucket, so it has exactly the flaw per-source budgets avoid. Once spent, every
source of that type waits for the next window, including unrelated ones. It is
therefore an abuse ceiling, not a fairness control: documented as such, off by
default, and to be set well above normal traffic. It is never the sole limiter
(per-source budgets still apply first), and it never falls back silently: drops
are counted.

**One-off reclaim.** When the table is full, a new source may take the slot of the
oldest entry that saw one packet, was never dropped, and is not under a limit of 1.
Such an entry holds no budget state, so reusing it loses nothing; with a limit of
1, one packet is the whole budget and the entry is kept. Scored flows, reply
budgets and entries touched in the current call are never reused. A full table of
entries that do hold state still fails open, counted as `full`.

## Consequences

Abuse floods of spoofed sources can be bounded in total without changing default
behaviour. Source churn no longer pushes legitimate repeat sources out of tracking
as quickly. Each cap costs 4 bytes of settings and 6 bytes of RAM state per type;
each table entry gains 2 bytes for its last limit.

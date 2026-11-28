/* SPDX-License-Identifier: MIT */
#pragma once
#include <mesh/Packet.h>
#include "ForwardFilter.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

struct PacketFilterRate { uint16_t limit, seconds, soft; uint8_t hops; };
struct PacketFilterRule { char pattern[24]; uint16_t seconds; uint8_t probability; };
struct PacketFilterPrefix { uint8_t bytes[4], length; };
// Emergency total for one packet type, checked after every per-source rule; limit 0 = off.
struct PacketFilterCap { uint16_t limit, seconds; };
// enabled and dryrun cover every rule, including the ForwardFilters switches.
// migrate_enabled is the pre-unification advanced switch, read only from old files.
struct PacketFilterPrefs {
	uint8_t enabled, dryrun, hash_bytes, malformed, flow, cancel_duplicates, migrate_enabled;
	uint16_t advert_hours, age_minutes, reply_limit, reply_seconds;
	uint16_t flow_threshold, flow_interval, flow_decay;
	PacketFilterRate rates[12];
	char channels[16][32], watch[4][32];
	PacketFilterPrefix paths[8];
	PacketFilterRule senders[8], texts[8];
	PacketFilterCap caps[12];
};
void packetFilterDefaults(PacketFilterPrefs &prefs);
void forwardFilterDefaults(ForwardFilters &filters);
bool packetFilterValid(const PacketFilterPrefs &prefs);
/* For a file written before the master switch existed (enabled == 0xFF after loading). */
void packetFilterMigrate(PacketFilterPrefs &prefs);

class PacketFilter {
public:
#if defined(CONFIG_ZEPHCORE_FILTER_FLOW_SLOTS)
	static constexpr unsigned FlowSlots=CONFIG_ZEPHCORE_FILTER_FLOW_SLOTS;
#else
	static constexpr unsigned FlowSlots=32;
#endif
#if defined(CONFIG_ZEPHCORE_FILTER_ADVERT_SLOTS)
	static constexpr unsigned AdvertSlots=CONFIG_ZEPHCORE_FILTER_ADVERT_SLOTS;
#else
	static constexpr unsigned AdvertSlots=64;
#endif
	enum Reason { Hops, Rate, Channel, Hash, Malformed, Advert, Path, Sender, Text, Age, Flow, Reply, Duplicate, OneByte, Data, Public, Cap, Wardriving, Reasons };
	struct Counters {
		uint32_t drops[Reasons]{}, types[12][2]{}, saved_ms = 0, projected_ms = 0;
		uint32_t channels[16]{}, paths[8]{}, senders[8]{}, texts[8]{}, sender_pass[8]{}, text_pass[8]{};
		uint32_t unknown = 0, full = 0;
	};
	Counters stats;
	bool allow(const mesh::Packet &packet, const ForwardFilters &switches, const PacketFilterPrefs &prefs,
		uint32_t now, uint32_t epoch, uint32_t airtime, bool priority, uint32_t random);
	bool allowReply(const PacketFilterPrefs &prefs, const uint8_t *source, uint8_t kind,
		uint32_t now, bool protected_request);
	void recordDuplicate(const PacketFilterPrefs &prefs, uint32_t airtime, unsigned count = 1);
	void resetStats();
	void resetState();
	void clearAdverts();
	// 0 = not this command, 1 = query/runtime action, 2 = changed preferences.
	int command(ForwardFilters &switches, PacketFilterPrefs &prefs, const char *command, char *out, size_t cap, uint32_t epoch = 0);
	template<class Save>
	int handle(ForwardFilters &switches, PacketFilterPrefs &prefs, const char *text, char *out, size_t cap, Save save, uint32_t epoch = 0)
	{
		PacketFilterPrefs previous=prefs; ForwardFilters previous_switches=switches;
		int result=command(switches,prefs,text,out,cap,epoch);
		if (result!=2) return result;
		if (!save()) { prefs=previous; switches=previous_switches; snprintf(out,cap,"Error - could not save filter settings"); return result; }
		const char *sub=text+6; while (*sub==' ') ++sub;
		if (!strncmp(sub,"reset",5) && (!sub[5] || sub[5]==' ')) resetState();
		for (unsigned i=0;i<8;++i) {
			if (strcmp(previous.senders[i].pattern,prefs.senders[i].pattern) || previous.senders[i].seconds!=prefs.senders[i].seconds || previous.senders[i].probability!=prefs.senders[i].probability) _sender_used[i]=false;
			if (strcmp(previous.texts[i].pattern,prefs.texts[i].pattern) || previous.texts[i].seconds!=prefs.texts[i].seconds || previous.texts[i].probability!=prefs.texts[i].probability) _text_used[i]=false;
			if (strcmp(previous.senders[i].pattern,prefs.senders[i].pattern)) stats.senders[i]=stats.sender_pass[i]=0;
			if (strcmp(previous.texts[i].pattern,prefs.texts[i].pattern)) stats.texts[i]=stats.text_pass[i]=0;
		}
		return result;
	}
private:
	struct FlowEntry {
		uint8_t key[34]{}; uint8_t key_len = 0, kind = 0;
		uint32_t start = 0, last = 0, decay_at = 0, body_hash = 0, drops = 0, expiry = 0;
		uint16_t count = 0, score = 0, last_len = 0, limit = 0;
	};
	struct AdvertEntry { uint8_t key[32]{}; uint32_t at = 0; bool used = false; };
	FlowEntry _flows[FlowSlots]{};
	FlowEntry *_attributed_flow = nullptr;
	AdvertEntry _adverts[AdvertSlots]{};
	uint32_t _sender_last[8]{}, _text_last[8]{};
	uint32_t _cap_start[12]{}; uint16_t _cap_count[12]{};
	bool _sender_used[8]{}, _text_used[8]{};
	FlowEntry *flow(const uint8_t *key, uint8_t len, uint8_t kind, uint32_t now, uint32_t expiry);
	bool limited(FlowEntry &entry, const PacketFilterRate &rate, uint32_t now, uint32_t random);
	bool drop(Reason reason, const PacketFilterPrefs &prefs, uint32_t airtime);
	int switchCommand(ForwardFilters &switches, const char *name, char *out, size_t cap);
	void summary(const ForwardFilters &switches, const PacketFilterPrefs &prefs, char *out, size_t cap);
};

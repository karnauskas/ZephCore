/* SPDX-License-Identifier: MIT */
#include "PacketFilter.h"
#include "WardrivingPolicy.h"
#include "RoutingPolicy.h"
#include <mesh/Utils.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>

namespace {
const char *reason_names[]={"hops","rate","channel","hash","malformed","advert","path","sender","text","age","flow","reply","cancel","1byte","data","public","cap","wardriving"};
const char *wardriving_modes[]={"allow","scoped","block"};
const char *switch_names[]={"1byte","data","public"};
void increment(uint32_t &value, uint32_t n = 1) { value = n > UINT32_MAX - value ? UINT32_MAX : value + n; }
uint32_t hash(const uint8_t *p, size_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *p++) * 16777619u; return h; }
bool number(const char *s, unsigned maximum, unsigned &value)
{
	if (!*s) return false;
	value = 0;
	for (; *s; ++s) { if (*s < '0' || *s > '9' || value > maximum / 10) return false;
		value = value * 10 + *s - '0'; if (value > maximum) return false; }
	return true;
}
void append(char *out, size_t cap, const char *fmt, ...)
{
	size_t used = strlen(out); if (used >= cap) return;
	va_list args; va_start(args, fmt); int n = vsnprintf(out + used, cap - used, fmt, args); va_end(args);
	if (n >= 0 && (size_t)n >= cap - used && cap >= 3) { out[cap - 3] = '.'; out[cap - 2] = '.'; }
}
bool channelKey(const char *name, uint8_t key[32], uint8_t &channel_hash)
{
	memset(key, 0, 32);
	if (!strcmp(name, "Public")) {
		const uint8_t k[] = {0x8b,0x33,0x87,0xe9,0xc5,0xcd,0xea,0x6a,0xc9,0xe5,0xed,0xba,0xa1,0x15,0xcd,0x72};
		memcpy(key, k, 16);
	} else if (*name == '#' && strlen(name) > 1) {
		mesh::Utils::sha256(key, 16, (const uint8_t *)name, strlen(name));
	} else return false;
	mesh::Utils::sha256(&channel_hash, 1, key, 16); return true;
}
bool channelMatch(const mesh::Packet &p, const char *name, uint8_t *secret = nullptr)
{
	uint8_t key[32], h;
	if (!channelKey(name, key, h) || p.payload_len < 1 + CIPHER_MAC_SIZE + CIPHER_BLOCK_SIZE || p.payload[0] != h) return false;
	if (!mesh::Utils::verifyMAC(key, p.payload + 1, p.payload_len - 1)) return false;
	if (secret) memcpy(secret, key, 32);
	return true;
}
bool utf8(const uint8_t *s, size_t n)
{
	for (size_t i = 0; i < n;) {
		uint32_t c = s[i++]; if (c < 128) continue;
		unsigned extra; uint32_t minimum;
		if (c >= 0xc2 && c <= 0xdf) { extra = 1; minimum = 0x80; c &= 31; }
		else if (c >= 0xe0 && c <= 0xef) { extra = 2; minimum = 0x800; c &= 15; }
		else if (c >= 0xf0 && c <= 0xf4) { extra = 3; minimum = 0x10000; c &= 7; } else return false;
		if (i + extra > n) return false;
		while (extra--) { uint8_t b = s[i++]; if ((b & 0xc0) != 0x80) return false; c = (c << 6) | (b & 63); }
		if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ||
		    (c >= 0xfdd0 && c <= 0xfdef) || (c & 0xfffe) == 0xfffe) return false;
	}
	return true;
}
uint8_t sourceKey(const mesh::Packet &p, uint8_t key[34])
{
	switch (p.getPayloadType()) {
	case PAYLOAD_TYPE_ADVERT:
		if (p.payload_len >= 32) { memcpy(key, p.payload, 32); return 32; } break;
	case PAYLOAD_TYPE_ANON_REQ:
		if (p.payload_len >= 33) { memcpy(key, p.payload, 33); return 33; } break;
	case PAYLOAD_TYPE_REQ: case PAYLOAD_TYPE_RESPONSE: case PAYLOAD_TYPE_TXT_MSG: case PAYLOAD_TYPE_PATH:
		if (p.payload_len >= 2 + CIPHER_MAC_SIZE + CIPHER_BLOCK_SIZE) { memcpy(key, p.payload, 2); return 2; } break;
	}
	return 0;
}
bool sameTimeDistance(uint32_t ts, uint32_t epoch, uint32_t seconds)
{
	return (ts > epoch ? ts - epoch : epoch - ts) <= seconds;
}
}

// The master switch defaults on; every advanced rule defaults to no effect.
void packetFilterDefaults(PacketFilterPrefs &p)
{
	p = {}; p.enabled = 1; p.hash_bytes = 1; p.reply_seconds = 60;
	p.flow_threshold = 12; p.flow_interval = 20; p.flow_decay = 30;
	for (auto &r : p.rates) r = {0,60,0,0};
	for (auto &c : p.caps) c = {0,60};
}
void forwardFilterDefaults(ForwardFilters &f) { f = {0,1,0,0}; }
void packetFilterMigrate(PacketFilterPrefs &p)
{
	// Advanced rules saved while disabled were never enforced; enabled ones keep their values.
	if (p.migrate_enabled == 1) p.enabled = 1;
	else packetFilterDefaults(p);
	p.migrate_enabled = 0;
}
bool packetFilterValid(const PacketFilterPrefs &p)
{
	if (p.enabled > 1 || p.dryrun > 1 || p.malformed > 1 || p.flow > 1 || p.cancel_duplicates > 1 ||
	    p.hash_bytes < 1 || p.hash_bytes > 3 || p.advert_hours > 720 || p.age_minutes > 10080 ||
	    !p.reply_seconds || !p.flow_threshold || !p.flow_interval || !p.flow_decay) return false;
	for (const auto &r : p.rates) if (r.hops > 64 || !r.seconds || (r.soft && r.soft >= r.limit)) return false;
	for (const auto &r : p.senders) if (!memchr(r.pattern, 0, sizeof(r.pattern)) || (r.pattern[0] && (!r.probability || r.probability > 100 || strlen(r.pattern) > 15))) return false;
	for (const auto &r : p.texts) if (!memchr(r.pattern, 0, sizeof(r.pattern)) || (r.pattern[0] && (!r.probability || r.probability > 100))) return false;
	for (const auto &c : p.channels) if (!memchr(c, 0, sizeof(c)) || (*c && strcmp(c,"Public") && (*c != '#' || !c[1]))) return false;
	for (const auto &c : p.watch) if (!memchr(c, 0, sizeof(c)) || (*c && (*c != '#' || !c[1]))) return false;
	for (const auto &prefix : p.paths) if (prefix.length > 4) return false;
	for (const auto &c : p.caps) if (!c.seconds) return false;
	return true;
}
void PacketFilter::resetStats()
{
	stats={}; for (auto &f:_flows) f.drops=0;
}
void PacketFilter::resetState()
{
	_attributed_flow=nullptr;
	for (auto &f : _flows) f = {};
	clearAdverts(); memset(_sender_last,0,sizeof(_sender_last)); memset(_text_last,0,sizeof(_text_last));
	memset(_sender_used,0,sizeof(_sender_used)); memset(_text_used,0,sizeof(_text_used));
	memset(_cap_start,0,sizeof(_cap_start)); memset(_cap_count,0,sizeof(_cap_count));
}
void PacketFilter::clearAdverts() { for (auto &a : _adverts) a = {}; }
PacketFilter::FlowEntry *PacketFilter::flow(const uint8_t *key, uint8_t len, uint8_t kind, uint32_t now, uint32_t expiry)
{
	// A full table may reuse the oldest one-off source: one packet, never dropped,
	// and under no limit of 1, so it holds no budget state. Scored flows, reply
	// budgets and entries touched in this call are never reused.
	FlowEntry *free = nullptr, *idle = nullptr;
	for (auto &e : _flows) {
		if (e.key_len && e.kind == kind && e.key_len == len && !memcmp(e.key,key,len)) { e.expiry=expiry; return &e; }
		if (!free && (!e.key_len || uint32_t(now - e.last) >= e.expiry)) free = &e;
		else if (e.key_len && e.kind < 64 && e.count <= 1 && e.limit != 1 && !e.drops && e.last != now &&
		         (!idle || uint32_t(now - e.last) > uint32_t(now - idle->last))) idle = &e;
	}
	if (!free) free = idle;
	if (!free) { increment(stats.full); return nullptr; }
	*free = {}; memcpy(free->key,key,len); free->key_len = len; free->kind = kind;
	free->start = free->last = free->decay_at = now; free->expiry=expiry; return free;
}
bool PacketFilter::limited(FlowEntry &e, const PacketFilterRate &r, uint32_t now, uint32_t random)
{
	if (uint32_t(now - e.start) >= uint32_t(r.seconds) * 1000) { e.start = now; e.count = 0; }
	e.last = now; e.limit = r.limit;
	if (e.count >= r.limit) return true;
	++e.count;
	// Above the soft cutoff the drop chance climbs toward, but stays below, 1 at the limit.
	return r.soft && e.count > r.soft && random % (r.limit - r.soft + 1) < unsigned(e.count - r.soft);
}
bool PacketFilter::drop(Reason reason, const PacketFilterPrefs &p, uint32_t airtime)
{
	if (_attributed_flow) increment(_attributed_flow->drops);
	else if (reason<Duplicate) increment(stats.unknown);
	increment(stats.drops[reason]); increment(p.dryrun ? stats.projected_ms : stats.saved_ms, airtime);
	return p.dryrun;
}
void PacketFilter::recordDuplicate(const PacketFilterPrefs &p, uint32_t airtime, unsigned count)
{
	_attributed_flow=nullptr; drop(Duplicate,p,airtime); if (count>1) increment(stats.drops[Duplicate],count-1);
}
bool PacketFilter::allowReply(const PacketFilterPrefs &p, const uint8_t *key, uint8_t kind, uint32_t now, bool protected_request)
{
	_attributed_flow=nullptr;
	if (!p.enabled || !p.reply_limit || protected_request) return true;
	auto *f = flow(key,32,uint8_t(128 | kind),now,uint32_t(p.reply_seconds)*1000);
	if (!f) return true;
	_attributed_flow=f;
	if (limited(*f, PacketFilterRate{p.reply_limit,p.reply_seconds,0,0},now,0)) return drop(Reply,p,0);
	return true;
}

bool PacketFilter::allow(const mesh::Packet &packet, const ForwardFilters &switches, const PacketFilterPrefs &p,
	uint32_t now, uint32_t epoch, uint32_t airtime, bool priority, uint32_t random)
{
	_attributed_flow=nullptr;
	if (!p.enabled) return true;
	const unsigned type = packet.getPayloadType();
	// SaveMeshcore switches: every route, no forwarding exemption.
	if (switches.one_byte && packet.isRouteFlood() && packet.getPathHashSize() == 1 && packet.getPathHashCount() > 0)
		return drop(OneByte,p,airtime);
	if (switches.data && (type == PAYLOAD_TYPE_GRP_DATA || type >= 0x0C)) return drop(Data,p,airtime);
	if (switches.public_channel && (type == PAYLOAD_TYPE_GRP_TXT || type == PAYLOAD_TYPE_GRP_DATA) &&
	    packet.payload_len >= 1 + CIPHER_MAC_SIZE + CIPHER_BLOCK_SIZE && packet.payload_len <= sizeof(packet.payload) &&
	    packet.payload[0] == 0x11) {
		// Public's published 16-byte key, zero-padded for MeshCore's 32-byte HMAC key.
		static const uint8_t public_key[PUB_KEY_SIZE] = {
			0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a,
			0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72,
		};
		if (mesh::Utils::verifyMAC(public_key, packet.payload + 1, packet.payload_len - 1)) return drop(Public,p,airtime);
	}
	// #wardriving floods: all of them (block) or only unscoped ones (scoped), by hash and MAC.
	if (switches.wardriving && packet.isRouteFlood() && (type == PAYLOAD_TYPE_GRP_TXT || type == PAYLOAD_TYPE_GRP_DATA) &&
	    packet.payload_len >= 1 + CIPHER_MAC_SIZE + CIPHER_BLOCK_SIZE && packet.payload_len <= sizeof(packet.payload) &&
	    packet.payload[0] == wardrivingChannel().hash[0] && (switches.wardriving == 2 || mesh::isUnscopedFlood(&packet)) &&
	    mesh::Utils::verifyMAC(wardrivingChannel().secret, packet.payload + 1, packet.payload_len - 1))
		return drop(Wardriving,p,airtime);
	if (!packet.isRouteFlood()) return true;
	if (!mesh::Packet::isValidPathLen(packet.path_len) || packet.payload_len > sizeof(packet.payload)) return drop(Malformed,p,airtime);
	if (type >= 12) return true;
	bool rules = p.age_minutes || p.flow;
	for (unsigned i=0;i<8;++i) rules |= *p.senders[i].pattern || *p.texts[i].pattern;
	bool content = rules || p.malformed;
	for (unsigned i=0;i<16;++i) content |= *p.channels[i] != 0;
	if (type==PAYLOAD_TYPE_GRP_TXT && content && (packet.payload_len<1+CIPHER_MAC_SIZE+CIPHER_BLOCK_SIZE ||
	    (packet.payload_len-1-CIPHER_MAC_SIZE)%CIPHER_BLOCK_SIZE)) return drop(Malformed,p,airtime);
	uint8_t key[34]; uint8_t key_len = sourceKey(packet,key);
	if (key_len) _attributed_flow=flow(key,key_len,type,now,uint32_t(p.rates[type].seconds)*1000);
	if (!priority) {
		if (p.rates[type].hops && packet.getPathHashCount() >= p.rates[type].hops) { increment(stats.types[type][0]); return drop(Hops,p,airtime); }
		if (packet.getPathHashSize() < p.hash_bytes) return drop(Hash,p,airtime);
		for (unsigned i=0;i<8;++i) if (p.paths[i].length && p.paths[i].length <= packet.getPathHashSize()) {
			for (unsigned n=0;n<packet.getPathHashCount();++n)
				if (!memcmp(packet.path+n*packet.getPathHashSize(),p.paths[i].bytes,p.paths[i].length)) {
					increment(stats.paths[i]); return drop(Path,p,airtime);
				}
		}
	}
	uint8_t plain[MAX_PACKET_PAYLOAD+1]{}; size_t length = 0;
	char *sender = nullptr, *body = nullptr;
	if (type == PAYLOAD_TYPE_GRP_TXT) {
		for (unsigned i=0;i<16;++i) if (*p.channels[i] && channelMatch(packet,p.channels[i])) {
			increment(stats.channels[i]); return drop(Channel,p,airtime);
		}
		uint8_t secret[32]; bool readable = false, public_channel = false;
		if ((rules || p.malformed) && channelMatch(packet,"Public",secret)) public_channel = readable = true;
		if (!readable && rules) for (const auto &name : p.watch) if (*name && channelMatch(packet,name,secret)) { readable = true; break; }
		if (readable) {
			int decoded = mesh::Utils::MACThenDecrypt(secret,plain,packet.payload+1,packet.payload_len-1);
			length = decoded > 0 ? (size_t)decoded : 0;
			uint32_t ts = 0; if (length >= 4) memcpy(&ts,plain,4);
			if (p.malformed && public_channel && (length <= 5 || !ts ||
			    (epoch >= 1767225600u && !sameTimeDistance(ts,epoch,604800)))) return drop(Malformed,p,airtime);
			if (p.age_minutes && epoch >= 1767225600u && length >= 4 && !sameTimeDistance(ts,epoch,uint32_t(p.age_minutes)*60)) return drop(Age,p,airtime);
			if (length > 5 && (plain[4] >> 2) == 0) {
				plain[length] = 0; size_t text_len = strnlen((char *)plain+5,length-5);
				if (p.malformed && public_channel && (!text_len || !utf8(plain+5,text_len))) return drop(Malformed,p,airtime);
				sender = (char *)plain+5; body = strstr(sender,": ");
				if (body) { *body = 0; body += 2;
					memcpy(key,secret,16); mesh::Utils::sha256(key+16,16,(uint8_t *)sender,strlen(sender)); key_len = 32;
					_attributed_flow=flow(key,key_len,type,now,uint32_t(p.rates[type].seconds)*1000);
				} else sender = nullptr;
			}
		}
	}
	// An advert starts its origin's window only once it passes every rule, and with
	// a valid clock only when its own timestamp lies inside the window: a replayed
	// old advert cannot open a window that blocks the origin's new one.
	AdvertEntry *advert_slot = nullptr;
	if (type == PAYLOAD_TYPE_ADVERT && p.advert_hours && key_len == 32) {
		uint32_t oldest_age = 0, window = uint32_t(p.advert_hours)*3600000u;
		for (auto &a : _adverts) {
			if (a.used && !memcmp(a.key,key,32)) {
				if (uint32_t(now-a.at)<window) return drop(Advert,p,airtime);
				advert_slot = &a; break;
			}
			if (!advert_slot || (!a.used || uint32_t(now-a.at)>oldest_age)) { advert_slot=&a; oldest_age=a.used?now-a.at:UINT32_MAX; }
		}
		uint32_t ts = 0;
		if (packet.payload_len >= 36) memcpy(&ts,packet.payload+32,4);
		if (epoch >= 1767225600u && (packet.payload_len < 36 || !sameTimeDistance(ts,epoch,uint32_t(p.advert_hours)*3600u)))
			advert_slot = nullptr;
	}
	if (key_len && p.rates[type].limit) {
		auto *f = _attributed_flow;
		if (f && limited(*f,p.rates[type],now,random)) { increment(stats.types[type][1]); return drop(Rate,p,airtime); }
	} else if (!key_len && p.rates[type].limit) increment(stats.unknown);
	if (advert_slot) { memcpy(advert_slot->key,key,32); advert_slot->at=now; advert_slot->used=true; }
	if (sender && body) {
		for (unsigned group=0;group<2;++group) for (unsigned i=0;i<8;++i) {
			const auto &r = group ? p.texts[i] : p.senders[i]; if (!*r.pattern) continue;
			bool match;
			if (group) match = r.pattern[0]=='^' ? !strncmp(body,r.pattern+1,strlen(r.pattern+1)) : strstr(body,r.pattern)!=nullptr;
			else { size_t n=strlen(r.pattern); match = r.pattern[n-1]=='*' ? !strncmp(sender,r.pattern,n-1) : !strcmp(sender,r.pattern); }
			random = random * 1664525u + 1013904223u;
			if (!match || random%100 >= r.probability) continue;
			uint32_t &last = group ? _text_last[i] : _sender_last[i]; bool &used = group ? _text_used[i] : _sender_used[i];
			if (r.seconds && (!used || uint32_t(now-last)>=uint32_t(r.seconds)*1000)) {
				used=true; last=now; increment(group ? stats.text_pass[i] : stats.sender_pass[i]); continue;
			}
			increment(group ? stats.texts[i] : stats.senders[i]); return drop(group ? Text : Sender,p,airtime);
		}
		if (p.flow) {
			uint64_t expiry=uint64_t(p.flow_decay)*1000*p.flow_threshold;
			auto *f = flow(key,key_len,64,now,expiry>UINT32_MAX?UINT32_MAX:(uint32_t)expiry);
			if (f) {
				uint32_t decay=(now-f->decay_at)/(uint32_t(p.flow_decay)*1000);
				if (decay) { f->score=decay>=f->score?0:f->score-decay; f->decay_at+=decay*uint32_t(p.flow_decay)*1000; }
				uint32_t body_hash=hash((const uint8_t *)body,strlen(body));
				if (f->last_len && uint32_t(now-f->last)<=uint32_t(p.flow_interval)*1000) {
					unsigned weight = packet.payload_len>=64 || f->body_hash==body_hash ? 3 : packet.payload_len==f->last_len ? 2 : 1;
					f->score = f->score > UINT16_MAX-weight ? UINT16_MAX : f->score+weight;
				}
				f->last=now; f->last_len=packet.payload_len; f->body_hash=body_hash;
				if (f->score>=p.flow_threshold) return drop(Flow,p,airtime);
			}
		}
	}
	const auto &cap = p.caps[type];
	if (cap.limit) {
		if (uint32_t(now - _cap_start[type]) >= uint32_t(cap.seconds) * 1000 || !_cap_count[type]) { _cap_start[type] = now; _cap_count[type] = 0; }
		if (_cap_count[type] >= cap.limit) return drop(Cap,p,airtime);
		++_cap_count[type];
	}
	return true;
}

int PacketFilter::switchCommand(ForwardFilters &f, const char *name, char *out, size_t cap)
{
	uint8_t *settings[] = { &f.one_byte, &f.data, &f.public_channel };
	for (unsigned i = 0; i < 3; ++i) {
		size_t len = strlen(switch_names[i]);
		if (strncmp(name, switch_names[i], len) || (name[len] && name[len] != ' ')) continue;
		const char *arg = name + len;
		while (*arg == ' ') ++arg;
		if (!*arg) { snprintf(out, cap, "> filter %s %s", switch_names[i], *settings[i] ? "on" : "off"); return 1; }
		size_t n = strlen(arg);
		while (n && (arg[n - 1] == ' ' || arg[n - 1] == '\t' || arg[n - 1] == '\r' || arg[n - 1] == '\n')) --n;
		char word[4] = {};
		if (n < sizeof(word)) for (size_t j = 0; j < n; ++j)
			word[j] = arg[j] >= 'A' && arg[j] <= 'Z' ? arg[j] + ('a' - 'A') : arg[j];
		bool on = !strcmp(word, "on");
		if (!on && strcmp(word, "off")) { snprintf(out, cap, "Error, must be: on or off"); return 1; }
		bool changed = *settings[i] != on;
		*settings[i] = on;
		snprintf(out, cap, "OK - filter %s %s", switch_names[i], on ? "on" : "off");
		return changed ? 2 : 1;
	}
	return 0;
}

// Master, switches, every rule that differs from its no-effect default, then drop totals.
void PacketFilter::summary(const ForwardFilters &f, const PacketFilterPrefs &p, char *out, size_t cap)
{
	snprintf(out,cap,"> Filter: %s%s, 1byte %s, data %s, public %s, rules:",p.enabled?"on":"off",p.dryrun?" (dry-run)":"",
		f.one_byte?"on":"off",f.data?"on":"off",f.public_channel?"on":"off");
	const size_t empty=strlen(out);
	unsigned hops=0, rates=0, caps=0, channels=0, watch=0, paths=0, senders=0, texts=0;
	for (const auto &r : p.rates) { hops+=r.hops!=0; rates+=r.limit!=0; }
	for (const auto &c : p.caps) caps+=c.limit!=0;
	for (const auto &c : p.channels) channels+=*c!=0;
	for (const auto &w : p.watch) watch+=*w!=0;
	for (const auto &x : p.paths) paths+=x.length!=0;
	for (unsigned i=0;i<8;++i) { senders+=*p.senders[i].pattern!=0; texts+=*p.texts[i].pattern!=0; }
	if (hops) append(out,cap," hops:%u",hops);
	if (rates) append(out,cap," rate:%u",rates);
	if (caps) append(out,cap," cap:%u",caps);
	if (p.hash_bytes>1) append(out,cap," hash:%u",p.hash_bytes);
	if (channels) append(out,cap," channel:%u",channels);
	if (watch) append(out,cap," watch:%u",watch);
	if (paths) append(out,cap," path:%u",paths);
	if (senders) append(out,cap," sender:%u",senders);
	if (texts) append(out,cap," text:%u",texts);
	if (p.advert_hours) append(out,cap," advert:%uh",p.advert_hours);
	if (p.age_minutes) append(out,cap," age:%um",p.age_minutes);
	if (p.malformed) append(out,cap," malformed");
	if (p.flow) append(out,cap," flow");
	if (p.reply_limit) append(out,cap," reply:%u/%us",p.reply_limit,p.reply_seconds);
	if (p.cancel_duplicates) append(out,cap," cancel");
	if (f.wardriving) append(out,cap," wardriving:%s",wardriving_modes[f.wardriving]);
	if (strlen(out)==empty) append(out,cap," none");
	bool first=true;
	for (unsigned i=0;i<Reasons;++i) if (stats.drops[i]) { append(out,cap,"%s%s:%u",first?", drops: ":" ",reason_names[i],stats.drops[i]); first=false; }
}

int PacketFilter::command(ForwardFilters &f, PacketFilterPrefs &p, const char *command, char *out, size_t cap, uint32_t epoch)
{
	if (strncmp(command,"filter",6) || (command[6] && command[6]!=' ')) return 0;
	if (cap) out[0]=0;
	const char *sub=command+6; while (*sub==' ') ++sub;
	if (!*sub || (!strncmp(sub,"status",6) && !sub[6+strspn(sub+6," ")])) { summary(f,p,out,cap); return 1; }
	if (int result=switchCommand(f,sub,out,cap)) return result;
	char buffer[160];
	if (strlen(command)>=sizeof(buffer)) { snprintf(out,cap,"> Filter: command too long"); return 1; }
	strcpy(buffer,command);
	char *words[8]; unsigned n=0;
	for (char *s=buffer; *s;) {
		while (*s==' ') ++s;
		if (!*s) break;
		if (n==8) { snprintf(out,cap,"> Filter: command error"); return 1; }
		words[n++]=s; while (*s && *s!=' ') ++s; if (*s) *s++=0;
	}
	const char *op=words[1]; unsigned a=0,b=0,c=0,d=0;
	auto error=[&]() { snprintf(out,cap,"> Filter: command error (filter help)"); return 1; };
	auto ok=[&]() { snprintf(out,cap,"> Filter: OK"); return 2; };
	if (!strcmp(op,"capacity") && n==2) { snprintf(out,cap,"> flow_reply=%u advert=%u",FlowSlots,AdvertSlots); return 1; }
	if (!strcmp(op,"help")) {
		snprintf(out,cap,"filter on|off|reset|status|dryrun|1byte|data|public|wardriving|types|count|stats|hops|rate|cap|channel|hash|malformed|advert|path|sender|text|watch|age|flow|reply|cancel"); return 1;
	}
	if (n==2 && (!strcmp(op,"on") || !strcmp(op,"off"))) { p.enabled=!strcmp(op,"on"); snprintf(out,cap,"> Filter: %s",p.enabled?"on":"off"); return 2; }
	if (n==2 && !strcmp(op,"reset")) { packetFilterDefaults(p); forwardFilterDefaults(f); snprintf(out,cap,"> Filter: preferences reset"); return 2; }
	if (!strcmp(op,"dryrun") || !strcmp(op,"malformed") || !strcmp(op,"cancel")) {
		uint8_t &v=!strcmp(op,"dryrun")?p.dryrun:!strcmp(op,"malformed")?p.malformed:p.cancel_duplicates;
		if (n==2) { snprintf(out,cap,"> Filter: %s %s",!strcmp(op,"dryrun")?"dry-run":op,v?"on":"off"); return 1; }
		if (n!=3 || (strcmp(words[2],"on") && strcmp(words[2],"off"))) return error();
		v=!strcmp(words[2],"on"); snprintf(out,cap,"> Filter: %s %s",!strcmp(op,"dryrun")?"dry-run":!strcmp(op,"malformed")?"malformed scan":op,v?"on":"off"); return 2;
	}
	if (!strcmp(op,"wardriving")) {
		if (n==2) { snprintf(out,cap,"> filter wardriving %s",wardriving_modes[f.wardriving]); return 1; }
		for (uint8_t m=0;m<3;++m) if (n==3 && (!strcmp(words[2],wardriving_modes[m]) || (!m && !strcmp(words[2],"default")))) {
			bool changed = f.wardriving != m; f.wardriving = m;
			snprintf(out,cap,"> filter wardriving %s",wardriving_modes[m]); return changed ? 2 : 1;
		}
		snprintf(out,cap,"Error: must be allow, scoped, block or default"); return 1;
	}
	if (!strcmp(op,"types")) { snprintf(out,cap,"0 REQ,1 RESPONSE,2 TXT_MSG,3 ACK,4 ADVERT,5 GRP_TXT,6 GRP_DATA,7 ANON_REQ,8 PATH,9 TRACE,10 MULTIPART,11 CONTROL"); return 1; }
	if (!strcmp(op,"hops") || !strcmp(op,"rate")) {
		bool rate=!strcmp(op,"rate");
		if (n==2) {
			for (unsigned i=0;i<12;++i) { const auto &r=p.rates[i];
				if (rate) append(out,cap,"%s%02u:%u,%u,%u",i?" ":"",i,r.limit,r.seconds,r.soft);
				else append(out,cap,"%s%02u:%u",i?" ":"",i,r.hops);
			} return 1;
		}
		if (n==3 && number(words[2],11,a)) {
			const auto &r=p.rates[a];
			if (rate) snprintf(out,cap,"%02u:%u,%u,%u",a,r.limit,r.seconds,r.soft);
			else snprintf(out,cap,"%02u:%u",a,r.hops);
			return 1;
		}
		if (!rate && n==4 && number(words[2],11,a) && number(words[3],64,b)) { p.rates[a].hops=b; return ok(); }
		if (rate && (n==5 || n==6) && number(words[2],11,a) && number(words[3],65535,b) &&
		    number(words[4],65535,c) && c && (n==5 || number(words[5],65535,d)) && (!d || d<b)) {
			p.rates[a].limit=b; p.rates[a].seconds=c; p.rates[a].soft=d; return ok();
		} return error();
	}
	if (!strcmp(op,"cap")) {
		if (n==2) { for (unsigned i=0;i<12;++i) append(out,cap,"%s%02u:%u,%u",i?" ":"",i,p.caps[i].limit,p.caps[i].seconds); return 1; }
		if (n==3 && number(words[2],11,a)) { snprintf(out,cap,"%02u:%u,%u",a,p.caps[a].limit,p.caps[a].seconds); return 1; }
		if (n==5 && number(words[2],11,a) && number(words[3],65535,b) && number(words[4],65535,c) && c) {
			p.caps[a]={uint16_t(b),uint16_t(c)}; return ok();
		} return error();
	}
	if (!strcmp(op,"hash") || !strcmp(op,"age") || !strcmp(op,"advert")) {
		uint16_t value=!strcmp(op,"hash")?p.hash_bytes:!strcmp(op,"age")?p.age_minutes:p.advert_hours;
		if (n==2) {
			if (!strcmp(op,"advert")) { unsigned count=0; for (const auto &a:_adverts) count+=a.used; snprintf(out,cap,"> Advert: window=%uh cache=%u/%u",value,count,AdvertSlots); }
			else if (!strcmp(op,"age")) snprintf(out,cap,"> Message age: max %um, dropped %u%s",value,stats.drops[Age],value && epoch<1767225600u?" (clock not set, inactive)":"");
			else snprintf(out,cap,"> Filter: minimal %u bytes path hash size",value);
			return 1;
		}
		if (n==3 && !strcmp(op,"advert") && !strcmp(words[2],"clear")) { clearAdverts(); snprintf(out,cap,"> Filter: advert cache cleared"); return 1; }
		if (n!=3) return error();
		unsigned maximum=!strcmp(op,"hash")?3:!strcmp(op,"age")?10080:720;
		if (!strcmp(op,"age") && !strcmp(words[2],"off")) a=0;
		else if (!number(words[2],maximum,a) || (!strcmp(op,"hash") && !a)) return error();
		if (!strcmp(op,"hash")) p.hash_bytes=a; else if (!strcmp(op,"age")) p.age_minutes=a; else p.advert_hours=a;
		return ok();
	}
	if (!strcmp(op,"flow")) {
		if (n==2) { snprintf(out,cap,"> Flow: %s threshold=%u interval=%us decay=%us",p.flow?"on":"off",p.flow_threshold,p.flow_interval,p.flow_decay); return 1; }
		if (n==3 && (!strcmp(words[2],"on") || !strcmp(words[2],"off"))) { p.flow=!strcmp(words[2],"on"); return ok(); }
		if (n==5 && number(words[2],65535,a) && a && number(words[3],3600,b) && b && number(words[4],3600,c) && c) {
			p.flow_threshold=a; p.flow_interval=b; p.flow_decay=c; return ok();
		} return error();
	}
	if (!strcmp(op,"reply")) {
		if (n==2) { snprintf(out,cap,"> Reply: %u/%us per requester/class",p.reply_limit,p.reply_seconds); return 1; }
		if (n==4 && number(words[2],65535,a) && number(words[3],65535,b) && b) { p.reply_limit=a; p.reply_seconds=b; return ok(); }
		return error();
	}
	if (!strcmp(op,"channel") || !strcmp(op,"watch")) {
		bool watch=!strcmp(op,"watch"); auto *table=watch?p.watch:p.channels; unsigned total=watch?4:16;
		if (n==3 && !strcmp(words[2],"list")) {
			if (watch) append(out,cap,"Public");
			for (unsigned i=0;i<total;++i) if (*table[i]) append(out,cap,"%s%s",*out?",":"",table[i]);
			if (!*out) snprintf(out,cap,"None");
			return 1;
		}
		if (n!=4 || (strcmp(words[2],"add") && strcmp(words[2],"remove")) || strlen(words[3])>=32 || (watch && !strcmp(words[3],"Public"))) return error();
		if (strcmp(words[3],"Public") && (*words[3]!='#' || !words[3][1])) return error();
		int found=-1, free=-1;
		for (unsigned i=0;i<total;++i) { if (!strcmp(table[i],words[3])) found=i; if (!*table[i] && free<0) free=i; }
		if (!strcmp(words[2],"remove")) { if (found<0) return error(); table[found][0]=0; }
		else { if (found>=0 || free<0) return error(); strcpy(table[free],words[3]); }
		return ok();
	}
	if (!strcmp(op,"sender") || !strcmp(op,"text")) {
		bool text=!strcmp(op,"text"); auto *rules=text?p.texts:p.senders;
		if (n==3 && !strcmp(words[2],"list")) {
			for (unsigned i=0;i<8;++i) if (*rules[i].pattern) append(out,cap,"%s%s %us %u%%",*out?",":"",rules[i].pattern,rules[i].seconds,rules[i].probability);
			if (!*out) snprintf(out,cap,"None");
			return 1;
		}
		if (n<4 || !*words[3] || strlen(words[3])>(text?23u:15u)) return error();
		int found=-1, free=-1;
		for (unsigned i=0;i<8;++i) { if (!strcmp(rules[i].pattern,words[3])) found=i; if (!*rules[i].pattern && free<0) free=i; }
		if (n==4 && !strcmp(words[2],"remove")) { if (found<0) return error(); rules[found]={}; }
		else if (!strcmp(words[2],"add") && n<=6 && found<0 && free>=0 &&
		         (n<5 || number(words[4],65535,a)) && (n<6 || (number(words[5],100,b) && b))) {
			strcpy(rules[free].pattern,words[3]); rules[free].seconds=a; rules[free].probability=n<6?100:b;
		} else return error();
		return ok();
	}
	if (!strcmp(op,"path")) {
		if (n==3 && !strcmp(words[2],"list")) {
			for (const auto &prefix:p.paths) if (prefix.length) {
				if (*out) append(out,cap,",");
				for (unsigned i=0;i<prefix.length;++i) append(out,cap,"%02X",prefix.bytes[i]);
			}
			if (!*out) snprintf(out,cap,"None");
			return 1;
		}
		if (n!=4 || strlen(words[3])<2 || strlen(words[3])>8 || strlen(words[3])%2) return error();
		PacketFilterPrefix prefix{}; prefix.length=strlen(words[3])/2;
		for (unsigned i=0;i<prefix.length*2;++i) {
			char h=words[3][i]; int v=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:-1;
			if (v<0) return error();
			prefix.bytes[i/2]|=v<<(i%2?0:4);
		}
		int found=-1, free=-1;
		for (unsigned i=0;i<8;++i) { if (p.paths[i].length==prefix.length && !memcmp(p.paths[i].bytes,prefix.bytes,prefix.length)) found=i;
			if (!p.paths[i].length && free<0) free=i; }
		if (!strcmp(words[2],"remove") && found>=0) p.paths[found]={};
		else if (!strcmp(words[2],"add") && found<0 && free>=0) p.paths[free]=prefix;
		else return error();
		return ok();
	}
	if (!strcmp(op,"count") || !strcmp(op,"stats")) {
		if (!strcmp(op,"count")) { for (unsigned i=0;i<12;++i) if (stats.types[i][0] || stats.types[i][1]) append(out,cap,"%02u:%u,%u ",i,stats.types[i][0],stats.types[i][1]); }
		else if (n!=3) { snprintf(out,cap,"filter stats hops|rate|channel|hash|malformed|advert|path|air|sender|text|age|flow|reply|cancel|1byte|data|public|cap|wardriving|top"); return 1; }
		else if (!strcmp(words[2],"air")) snprintf(out,cap,"> Airtime: saved=%ums projected=%ums",stats.saved_ms,stats.projected_ms);
		else if (!strcmp(words[2],"top")) {
			snprintf(out,cap,"> Unknown=%u full=%u",stats.unknown,stats.full);
			uint32_t shown=0;
			for (unsigned n=0;n<4;++n) {
				int best=-1;
				for (unsigned i=0;i<FlowSlots;++i) if (!(shown&(1u<<i)) && _flows[i].drops && (best<0 || _flows[i].drops>_flows[best].drops)) best=i;
				if (best<0) break;
				shown|=1u<<best; const auto &f=_flows[best];
				unsigned offset=(f.kind==5 || f.kind==64) && f.key_len==32?16:0;
				append(out,cap," t%u %02X%02X:%u",f.kind,f.key[offset],f.key[offset+1],f.drops);
			}
		}
		else {
			int reason=-1; for (unsigned i=0;i<Reasons;++i) if (!strcmp(words[2],reason_names[i])) reason=i;
			if (reason<0) { snprintf(out,cap,"filter stats hops|rate|channel|hash|malformed|advert|path|air|sender|text|age|flow|reply|cancel|1byte|data|public|cap|wardriving|top"); return 1; }
			snprintf(out,cap,"> %s: drops=%u%s",words[2],stats.drops[reason],p.dryrun?" (dry-run)":"");
			if (reason==Flow) for (unsigned i=0;i<FlowSlots;++i) if (_flows[i].key_len && _flows[i].kind==64 && _flows[i].score) append(out,cap," #%u:score=%u",i,_flows[i].score);
			if (reason==Hops || reason==Rate) for (unsigned i=0;i<12;++i) if (stats.types[i][reason==Rate]) append(out,cap," %02u:%u",i,stats.types[i][reason==Rate]);
			if (reason==Channel) for (unsigned i=0;i<16;++i) if (*p.channels[i]) append(out,cap," %s:%u",p.channels[i],stats.channels[i]);
			if (reason==Path) for (unsigned i=0;i<8;++i) if (p.paths[i].length) {
				append(out,cap," "); for (unsigned n=0;n<p.paths[i].length;++n) append(out,cap,"%02X",p.paths[i].bytes[n]); append(out,cap,":%u",stats.paths[i]);
			}
			if (reason==Sender || reason==Text) for (unsigned i=0;i<8;++i) {
				const auto &r=reason==Text?p.texts[i]:p.senders[i];
				if (*r.pattern) append(out,cap," %s:%u(pass %u)",r.pattern,reason==Text?stats.texts[i]:stats.senders[i],reason==Text?stats.text_pass[i]:stats.sender_pass[i]);
			}
		}
		if (!*out) snprintf(out,cap,"> Filter: no drops recorded");
		return 1;
	}
	snprintf(out,cap,"Error - unknown filter");
	return 1;
}

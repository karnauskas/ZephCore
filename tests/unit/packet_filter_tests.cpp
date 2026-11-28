#include "test.h"
#include <helpers/PacketFilter.h>
#include <helpers/NodePrefs.h>
#include <cstring>

namespace {
const ForwardFilters sw{};
ForwardFilters switches{0,1,0};
mesh::Packet request(uint8_t destination, uint8_t source) {
	mesh::Packet p; p.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_REQ<<2); p.payload_len=20;
	memset(p.payload,0,p.payload_len); p.payload[0]=destination; p.payload[1]=source; return p;
}
}
TEST(packet_filter_fairness,"UNIT-PFILTER-001","Independent request pair budgets preserve unrelated traffic under a 19 second poller") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=1;
	for (uint32_t t=0;t<240000;t+=19000) {
		auto noisy=request(1,2), other=request(1,3), other_pair=request(4,2);
		bool expected=t%76000==0;
		CHECK(f.allow(noisy,sw,p,t,0,100,false,0)==expected);
		CHECK(f.allow(other,sw,p,t+1,0,100,false,0)==expected);
		CHECK(f.allow(other_pair,sw,p,t+2,0,100,false,0)==expected);
		CHECK(f.allow(request(1,20+t/19000),sw,p,t+3,0,100,false,0));
		CHECK(f.allow(request(20+t/19000,2),sw,p,t+4,0,100,false,0));
	}
	CHECK(f.stats.drops[PacketFilter::Rate]>0);
	if (PacketFilter::FlowSlots>=16) CHECK(f.stats.full==0);
}
TEST(packet_filter_cli,"UNIT-PFILTER-002","Advanced filter defaults strict configuration and bounded queries preserve the legacy switches") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); char out[161];
	CHECK(packetFilterValid(p) && p.enabled && !p.dryrun && !p.rates[5].hops && !p.rates[5].limit && !p.reply_limit);
	CHECK(f.command(switches,p,"filter on",out,sizeof(out))==2 && p.enabled);
	CHECK(f.command(switches,p,"filter rate 0 2 60 1",out,sizeof(out))==2);
	CHECK(p.rates[0].limit==2 && p.rates[0].soft==1);
	CHECK(f.command(switches,p,"filter path add A1B2",out,sizeof(out))==2);
	CHECK(f.command(switches,p,"filter sender add Bob 60 50",out,sizeof(out))==2);
	CHECK(f.command(switches,p,"filter watch add #bots",out,sizeof(out))==2);
	CHECK(packetFilterValid(p));
	for (const char *cmd : {"filter rate -1 2 60","filter rate 0 1 0","filter rate 0 1 60 2","filter hops 12 1","filter hash 4","filter path add 123","filter sender add Bob2 -1","filter age 10081"}) {
		PacketFilterPrefs before=p;
		CHECK(f.command(switches,p,cmd,out,sizeof(out))==1 && !memcmp(&p,&before,sizeof(p)));
	}
	CHECK(f.command(switches,p,"filter data on",out,sizeof(out))!=0);
}
TEST(packet_filter_reply,"UNIT-PFILTER-003","Local reply budgets isolate requesters and classes while preserving protected administration") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.reply_limit=1;
	uint8_t a[32]={1}, b[32]={1}; b[31]=2;
	CHECK(f.allowReply(p,a,1,0,false)); CHECK(!f.allowReply(p,a,1,1,false));
	CHECK(f.allowReply(p,b,1,1,false)); CHECK(f.allowReply(p,a,2,1,false));
	CHECK(f.allowReply(p,a,1,1,true)); CHECK(f.allowReply(p,a,1,60000,false));
}
TEST(packet_filter_hops,"UNIT-PFILTER-004","Hop hash and aligned path filters honor dry run and forwarding exemptions") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].hops=8;
	auto packet=request(1,2); packet.path_len=9;
	CHECK(!f.allow(packet,sw,p,0,0,123,false,0));
	p.dryrun=1; CHECK(f.allow(packet,sw,p,0,0,123,false,0));
	CHECK(f.stats.saved_ms==123 && f.stats.projected_ms==123);
	p.dryrun=0; CHECK(f.allow(packet,sw,p,0,0,123,true,0));
	p.rates[0].limit=0; packet.path_len=7; CHECK(f.allow(packet,sw,p,0,0,123,false,0));
	packet.path_len=8; CHECK(!f.allow(packet,sw,p,0,0,123,false,0));
	packet.header=(packet.header&~3)|ROUTE_TYPE_DIRECT; CHECK(f.allow(packet,sw,p,0,0,123,false,0));
}

#include "packet_filter_crypto.h"
#include <helpers/PrefsJson.h>
namespace {
mesh::Packet group(unsigned index) {
	const auto &v=filter_vectors[index]; mesh::Packet p;
	p.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_GRP_TXT<<2); p.payload[0]=v.channel_hash;
	mesh::Utils::fromHex(p.payload+1,2,v.mac);
	unsigned bytes=strlen(v.cipher)/2; mesh::Utils::fromHex(p.payload+3,bytes,v.cipher); p.payload_len=bytes+3;
	return p;
}
class FilterStream : public Stream {
public:
	std::string data; size_t index=0;
	int available() override { return data.size()-index; }
	int peek() override { return index<data.size()?(unsigned char)data[index]:-1; }
	int read() override { return index<data.size()?(unsigned char)data[index++]:-1; }
	size_t write(uint8_t b) override { data+=char(b); return 1; }
};
}
TEST(packet_filter_content,"UNIT-PFILTER-005","Authenticated channel rules preserve hash collisions and enforce sender text age and malformed policies") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[5].limit=0;
	strcpy(p.channels[0],"Public");
	CHECK(!f.allow(group(0),sw,p,0,1767225600,100,false,0));
	CHECK(f.allow(group(4),sw,p,0,1767225600,100,false,0));
	p.channels[0][0]=0; strcpy(p.watch[0],"#bots");
	strcpy(p.senders[0].pattern,"Alice"); p.senders[0].probability=100;
	CHECK(!f.allow(group(0),sw,p,1,1767225600,100,false,0));
	CHECK(f.allow(group(2),sw,p,1,1767225600,100,false,0));
	CHECK(!f.allow(group(3),sw,p,1,1767225600,100,false,0));
	p.senders[0].seconds=60;
	CHECK(f.allow(group(0),sw,p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(0),sw,p,19000,1767225600,100,false,0));
	CHECK(!f.allow(group(0),sw,p,38000,1767225600,100,false,0));
	CHECK(f.allow(group(0),sw,p,60000,1767225600,100,false,0));
	p.senders[0]={}; strcpy(p.texts[0].pattern,"^hell"); p.texts[0].probability=100;
	CHECK(!f.allow(group(0),sw,p,60001,1767225600,100,false,0));
	p.texts[0]={}; p.age_minutes=60;
	CHECK(!f.allow(group(5),sw,p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(9),sw,p,0,1767225600,100,false,0));
	CHECK(f.allow(group(5),sw,p,0,1000,100,false,0));
	p.age_minutes=0; p.malformed=1;
	CHECK(!f.allow(group(6),sw,p,0,1000,100,false,0));
	CHECK(!f.allow(group(7),sw,p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(8),sw,p,0,1767225600,100,false,0));
	auto bad=group(0); bad.payload[1]^=1;
	CHECK(f.allow(bad,sw,p,0,1767225600,100,false,0));
}
TEST(packet_filter_scoring,"UNIT-PFILTER-006","Group text flow scoring isolates senders decays after idle and permits conversational bursts") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[5].limit=0; p.flow=1;
	CHECK(f.allow(group(1),sw,p,0,1767225600,100,false,0));
	CHECK(f.allow(group(1),sw,p,1000,1767225600,100,false,0));
	CHECK(f.allow(group(1),sw,p,2000,1767225600,100,false,0));
	CHECK(f.allow(group(1),sw,p,3000,1767225600,100,false,0));
	CHECK(!f.allow(group(1),sw,p,4000,1767225600,100,false,0));
	CHECK(f.allow(group(2),sw,p,4000,1767225600,100,false,0));
	CHECK(f.allow(group(1),sw,p,500000,1767225600,100,false,0));
	CHECK(f.stats.drops[PacketFilter::Flow]==1);
}
TEST(packet_filter_storage,"UNIT-PFILTER-007","Advanced filter JSON round trips all roles while old preferences retain disabled defaults") {
	NodePrefs original; initNodePrefs(&original); PacketFilter f; char out[160];
	for (const char *cmd : {"filter on","filter dryrun on","filter hash 2","filter malformed on","filter reply 2 45","filter flow 10 15 20","filter advert 24","filter age 60","filter flow on","filter cancel on","filter rate 0 2 60 1","filter sender add Alice 60","filter text add ^hello 30 50","filter watch add #bots","filter channel add Public","filter path add 12AB"})
		CHECK(f.command(original.forward_filters,original.packet_filter,cmd,out,sizeof(out))==2);
	for (bool server : {false,true}) {
		FilterStream stream;
		CHECK(server?serverPrefsToJson(original,stream):companionPrefsToJson(original,stream));
		NodePrefs loaded; initNodePrefs(&loaded);
		CHECK(server?serverPrefsFromJson(loaded,stream):companionPrefsFromJson(loaded,stream));
		const auto &a=original.packet_filter; const auto &b=loaded.packet_filter;
#define SAME(member) CHECK(a.member==b.member)
		SAME(enabled); SAME(dryrun); SAME(hash_bytes); SAME(malformed); SAME(flow); SAME(cancel_duplicates);
		SAME(advert_hours); SAME(age_minutes); SAME(reply_limit); SAME(reply_seconds);
		SAME(flow_threshold); SAME(flow_interval); SAME(flow_decay);
		for (unsigned i=0;i<12;++i) { SAME(rates[i].limit); SAME(rates[i].seconds); SAME(rates[i].soft); SAME(rates[i].hops); }
		for (unsigned i=0;i<16;++i) CHECK(!strcmp(a.channels[i],b.channels[i]));
		for (unsigned i=0;i<4;++i) CHECK(!strcmp(a.watch[i],b.watch[i]));
		for (unsigned i=0;i<8;++i) {
			CHECK(!strcmp(a.senders[i].pattern,b.senders[i].pattern)); SAME(senders[i].seconds); SAME(senders[i].probability);
			CHECK(!strcmp(a.texts[i].pattern,b.texts[i].pattern)); SAME(texts[i].seconds); SAME(texts[i].probability);
			SAME(paths[i].length); CHECK(!memcmp(a.paths[i].bytes,b.paths[i].bytes,4));
		}
#undef SAME
		CHECK(loaded.forward_filters.data && !loaded.forward_filters.one_byte);
		FilterStream old; old.data="{zc:{filter_data:0}}"; initNodePrefs(&loaded);
		CHECK(server?serverPrefsFromJson(loaded,old):companionPrefsFromJson(loaded,old));
		CHECK(loaded.packet_filter.enabled && loaded.packet_filter.hash_bytes==1 && !loaded.forward_filters.data);
		FilterStream corrupt; corrupt.data="{zc:{packet_filter:{enabled:1,hash:4}}}";
		CHECK(server?serverPrefsFromJson(loaded,corrupt):companionPrefsFromJson(loaded,corrupt));
		CHECK(loaded.packet_filter.enabled && packetFilterValid(loaded.packet_filter));
	}
}
TEST(packet_filter_state_bounds,"UNIT-PFILTER-008","Rate tables fail open on exhaustion without evicting active pairs and recover across timer wrap") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=1;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(f.allow(request(1,i),sw,p,UINT32_MAX-1000,0,100,false,0));
	CHECK(f.allow(request(2,100),sw,p,UINT32_MAX-999,0,100,false,0));
	CHECK(!f.allow(request(1,0),sw,p,UINT32_MAX-998,0,100,false,0));
	CHECK(f.stats.full>0);
	CHECK(f.allow(request(1,0),sw,p,60000,0,100,false,0));
	CHECK(f.allow(request(2,100),sw,p,60000,0,100,false,0));
	p.dryrun=1; CHECK(f.allow(request(1,0),sw,p,60001,0,100,false,0));
	CHECK(f.stats.projected_ms==100);
	f.resetStats(); CHECK(f.stats.saved_ms==0 && f.stats.projected_ms==0);
	p.dryrun=0; CHECK(!f.allow(request(1,0),sw,p,60002,0,100,false,0));
	f.resetState(); p.rates[1].seconds=1;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(f.allow(request(1,i),sw,p,0,0,100,false,0));
	auto response=request(2,100); response.header=(response.header&3)|(PAYLOAD_TYPE_RESPONSE<<2);
	CHECK(f.allow(response,sw,p,2000,0,100,false,0));
	CHECK(!f.allow(request(1,0),sw,p,2001,0,100,false,0));
}

TEST(packet_filter_transaction,"UNIT-PFILTER-011","Filter settings rollback on storage failure and runtime commands do not persist or reset rate state") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); char out[161]; unsigned saves=0; bool persist=true;
	auto run=[&](const char *cmd) { return f.handle(switches,p,cmd,out,sizeof(out),[&](){ ++saves; return persist; }); };
	CHECK(run("filter on")==2 && p.enabled && saves==1);
	CHECK(run("filter rate 0 1 60")==2);
	CHECK(f.allow(request(1,2),sw,p,0,0,100,false,0));
	persist=false; CHECK(run("filter reset")==2 && p.enabled && p.rates[0].limit==1);
	CHECK(strstr(out,"could not save")); CHECK(!f.allow(request(1,2),sw,p,1,0,100,false,0));
	unsigned before=saves;
	CHECK(run("filter stats rate")==1 && saves==before);
	CHECK(run("filter advert clear")==1 && saves==before);
	persist=true; CHECK(run("filter reset")==2 && p.enabled && !p.rates[0].limit && f.stats.drops[PacketFilter::Rate]==1);
	CHECK(run("filter on")==2);
	CHECK(f.allow(request(1,2),sw,p,2,0,100,false,0));
}
TEST(packet_filter_adverts,"UNIT-PFILTER-012","Advert windows use complete origin keys honor monotonic expiry and retain bounded cache capacity") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.advert_hours=1; p.rates[4].limit=0;
	mesh::Packet advert; advert.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ADVERT<<2); advert.payload_len=96; memset(advert.payload,0,96);
	CHECK(f.allow(advert,sw,p,0,0,100,false,0));
	CHECK(!f.allow(advert,sw,p,1,0,100,false,0));
	advert.payload[31]=1; CHECK(f.allow(advert,sw,p,1,0,100,false,0));
	advert.payload[31]=0; CHECK(f.allow(advert,sw,p,3600000,0,100,false,0));
	for (unsigned i=2;i<PacketFilter::AdvertSlots+16;++i) { advert.payload[30]=i>>8; advert.payload[31]=i; CHECK(f.allow(advert,sw,p,3600001+i,0,100,false,0)); }
	char out[161]; char capacity[32]; snprintf(capacity,sizeof(capacity),"cache=%u/%u",PacketFilter::AdvertSlots,PacketFilter::AdvertSlots);
	CHECK(f.command(switches,p,"filter advert",out,sizeof(out))==1 && strstr(out,capacity));
	CHECK(f.command(switches,p,"filter advert clear",out,sizeof(out))==1);
	CHECK(f.allow(advert,sw,p,3600500,0,100,false,0));
}
TEST(packet_filter_alignment,"UNIT-PFILTER-013","Path prefixes match whole aligned hops and invalid packed lengths are rejected without reading payload") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=0;
	p.paths[0]={{0xa1,0xb2,0,0},2}; auto packet=request(1,2); packet.path_len=2; packet.path[0]=0xa1; packet.path[1]=0xb2;
	CHECK(f.allow(packet,sw,p,0,0,100,false,0));
	packet.path_len=0x41; CHECK(!f.allow(packet,sw,p,0,0,100,false,0));
	packet.path[0]=0; packet.path[1]=0xa1; packet.path[2]=0xb2; packet.path[3]=0; packet.path_len=0x42;
	CHECK(f.allow(packet,sw,p,0,0,100,false,0));
	packet.path_len=0xc1; CHECK(!f.allow(packet,sw,p,0,0,100,false,0));
	packet.path_len=0; packet.payload_len=MAX_PACKET_PAYLOAD+1; CHECK(!f.allow(packet,sw,p,0,0,100,false,0));
}
TEST(packet_filter_soft_dryrun,"UNIT-PFILTER-014","Soft cutoff boundaries and dry run produce identical counted decisions with saturating airtime statistics") {
	PacketFilter live, dry; PacketFilterPrefs p,q; packetFilterDefaults(p); p.enabled=1; p.rates[0]={4,60,2,8}; q=p; q.dryrun=1;
	const bool expected[]={true,true,false,false,false};
	for (unsigned i=0;i<5;++i) {
		CHECK(live.allow(request(1,2),sw,p,i,0,100,false,0)==expected[i]);
		CHECK(dry.allow(request(1,2),sw,q,i,0,100,false,0));
		CHECK(live.stats.drops[PacketFilter::Rate]==dry.stats.drops[PacketFilter::Rate]);
	}
	CHECK(live.stats.saved_ms==300 && dry.stats.projected_ms==300 && !dry.stats.saved_ms);
	live.stats.saved_ms=UINT32_MAX-1; live.stats.drops[PacketFilter::Rate]=UINT32_MAX;
	CHECK(!live.allow(request(1,2),sw,p,10,0,100,false,0));
	CHECK(live.stats.saved_ms==UINT32_MAX && live.stats.drops[PacketFilter::Rate]==UINT32_MAX);
	live.resetStats(); char out[161]; live.command(switches,p,"filter stats top",out,sizeof(out)); CHECK(!strstr(out,"t0"));
}

TEST(packet_filter_truncated_groups,"UNIT-PFILTER-015","Malformed group ciphertext framing is rejected before crypto while opaque valid blocks remain forwardable") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.malformed=1;
	mesh::Packet packet; packet.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_GRP_TXT<<2); memset(packet.payload,0xff,sizeof(packet.payload));
	for (unsigned len=0;len<=MAX_PACKET_PAYLOAD;++len) {
		packet.payload_len=len;
		bool valid=len>=19 && (len-3)%16==0;
		CHECK(f.allow(packet,sw,p,0,0,100,false,0)==valid);
	}
}

TEST(packet_filter_observable_keys,"UNIT-PFILTER-016","Anonymous budgets use full source keys and destination pairs while identity-free traffic never shares a global bucket") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[7].limit=1; p.rates[3].limit=1;
	mesh::Packet a; a.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ANON_REQ<<2); a.payload_len=51;
	memset(a.payload,0,51); a.payload[0]=1; a.payload[1]=0xab; a.payload[32]=1;
	auto b=a; b.payload[32]=2;
	CHECK(f.allow(a,sw,p,0,0,100,false,0)); CHECK(!f.allow(a,sw,p,1,0,100,false,0));
	CHECK(f.allow(b,sw,p,1,0,100,false,0)); a.payload[0]=2; CHECK(f.allow(a,sw,p,1,0,100,false,0));
	mesh::Packet ack; ack.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ACK<<2); ack.payload_len=4; memset(ack.payload,0,4);
	CHECK(f.allow(ack,sw,p,1,0,100,false,0)); CHECK(f.allow(ack,sw,p,2,0,100,false,0)); CHECK(f.stats.unknown==2);
}
TEST(packet_filter_rule_order,"UNIT-PFILTER-017","Throttled rule passes continue to later rules and dosing at 100 percent remains deterministic") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[5].limit=0;
	strcpy(p.senders[0].pattern,"Alice"); p.senders[0].seconds=60; p.senders[0].probability=100;
	strcpy(p.texts[0].pattern,"^hello"); p.texts[0].probability=100;
	CHECK(!f.allow(group(0),sw,p,0,1767225600,100,false,0));
	CHECK(f.stats.sender_pass[0]==1 && f.stats.texts[0]==1 && !f.stats.senders[0]);
	CHECK(!f.allow(group(0),sw,p,1,1767225600,100,false,0));
	CHECK(f.stats.senders[0]==1 && f.stats.texts[0]==1);
}

TEST(packet_filter_priority_request,"UNIT-PFILTER-019","ACL forwarding priority bypasses hop policy without bypassing independent request pair budgets") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=1; p.rates[0].hops=0;
	CHECK(f.allow(request(1,2),sw,p,0,0,100,true,0));
	CHECK(!f.allow(request(1,2),sw,p,1,0,100,true,0));
	CHECK(f.allow(request(1,3),sw,p,1,0,100,true,0));
	CHECK(!f.stats.drops[PacketFilter::Hops] && f.stats.drops[PacketFilter::Rate]==1);
}

TEST(packet_filter_max_limit,"UNIT-PFILTER-020","Maximum configured request and reply limits stop at 65535 without counter rollover or unlimited admission") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1;
	p.rates[0]={65535,65535,0,8}; p.reply_limit=65535; p.reply_seconds=65535;
	uint8_t source[32]={1};
	for (unsigned i=0;i<65535;++i) {
		CHECK(f.allow(request(1,2),sw,p,0,0,100,false,0));
		CHECK(f.allowReply(p,source,1,0,false));
	}
	for (unsigned i=0;i<4;++i) {
		CHECK(!f.allow(request(1,2),sw,p,0,0,100,false,0));
		CHECK(!f.allowReply(p,source,1,0,false));
	}
	CHECK(f.allow(request(1,2),sw,p,65535000,0,100,false,0));
	CHECK(f.allowReply(p,source,1,65535000,false));
}

TEST(packet_filter_unified,"UNIT-PFILTER-021","Master switch dry run reset and statistics cover the SaveMeshcore switches") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); ForwardFilters s; forwardFilterDefaults(s); char out[161];
	mesh::Packet data; data.header=ROUTE_TYPE_DIRECT|(PAYLOAD_TYPE_GRP_DATA<<2); data.path_len=0; data.payload_len=19; memset(data.payload,0,19);
	CHECK(p.enabled && !p.dryrun && s.data && !s.one_byte && !s.public_channel);
	CHECK(!f.allow(data,s,p,0,0,100,false,0) && f.stats.drops[PacketFilter::Data]==1 && f.stats.saved_ms==100 && !f.stats.unknown);
	p.dryrun=1; CHECK(f.allow(data,s,p,0,0,100,false,0) && f.stats.drops[PacketFilter::Data]==2 && f.stats.projected_ms==100);
	p.dryrun=0; p.enabled=0; CHECK(f.allow(data,s,p,0,0,100,false,0) && f.stats.drops[PacketFilter::Data]==2);
	CHECK(f.command(s,p,"filter",out,sizeof(out))==1 && !strcmp(out,"> Filter: off, 1byte off, data on, public off, rules: none, drops: data:2"));
	char status[161]; CHECK(f.command(s,p,"filter status ",status,sizeof(status))==1 && !strcmp(out,status));
	CHECK(f.command(s,p,"filter stats data",out,sizeof(out))==1 && strstr(out,"drops=2"));
	CHECK(f.command(s,p,"filter status",out,sizeof(out))==1 && strstr(out,"Filter: off") && strstr(out,"data on") && strstr(out,"data:2"));
	CHECK(f.command(s,p,"filter data off",out,sizeof(out))==2 && f.command(s,p,"filter 1byte on",out,sizeof(out))==2);
	p.enabled=1; p.dryrun=1; p.rates[0].limit=3;
	CHECK(f.command(s,p,"filter reset",out,sizeof(out))==2);
	CHECK(p.enabled && !p.dryrun && !p.rates[0].limit && !s.one_byte && s.data && !s.public_channel);
	CHECK(f.command(s,p,"filter bogus",out,sizeof(out))==1 && !strcmp(out,"Error - unknown filter"));
	CHECK(f.command(s,p,"filter help",out,sizeof(out))==1 && strstr(out,"1byte|data|public"));
	p.dryrun=1; p.rates[0].hops=8; p.rates[5].hops=32; p.rates[0].limit=5; p.hash_bytes=2; strcpy(p.channels[0],"Public");
	p.advert_hours=24; p.age_minutes=60; p.reply_limit=5; p.cancel_duplicates=1; f.resetStats();
	CHECK(f.command(s,p,"filter",out,sizeof(out))==1);
	CHECK(!strcmp(out,"> Filter: on (dry-run), 1byte off, data on, public off, rules: hops:2 rate:1 hash:2 channel:1 advert:24h age:60m reply:5/60s cancel"));
}

TEST(packet_filter_migration,"UNIT-PFILTER-022","Files from before the master switch keep forwarding behaviour and the new switch persists without re-migration") {
	for (bool server : {false,true}) {
		auto load=[&](NodePrefs &prefs, FilterStream &in) { return server?serverPrefsFromJson(prefs,in):companionPrefsFromJson(prefs,in); };
		NodePrefs loaded; initNodePrefs(&loaded);
		FilterStream disabled; disabled.data="{zc:{filter_data:1,packet_filter:{enabled:0,dryrun:1,rate0:{limit:5,seconds:60,soft:0,hops:8}}}}";
		CHECK(load(loaded,disabled));
		const auto &a=loaded.packet_filter;
		CHECK(a.enabled && !a.dryrun && !a.rates[0].limit && !a.rates[0].hops && loaded.forward_filters.data && !a.migrate_enabled);
		initNodePrefs(&loaded);
		FilterStream enabled; enabled.data="{zc:{packet_filter:{enabled:1,dryrun:1,rate0:{limit:5,seconds:60,soft:0,hops:8}}}}";
		CHECK(load(loaded,enabled));
		CHECK(a.enabled && a.dryrun && a.rates[0].limit==5 && a.rates[0].hops==8 && !a.migrate_enabled);
		loaded.packet_filter.enabled=0;
		FilterStream saved; CHECK(server?serverPrefsToJson(loaded,saved):companionPrefsToJson(loaded,saved));
		NodePrefs again; initNodePrefs(&again);
		CHECK(load(again,saved));
		CHECK(!again.packet_filter.enabled && again.packet_filter.dryrun && again.packet_filter.rates[0].limit==5);
	}
}

TEST(packet_filter_abuse_fixes,"UNIT-PFILTER-023","Priority never bypasses rate limits replayed adverts cannot open a window and the soft cutoff can pass the last packet") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.rates[2].limit=1;
	auto text=request(1,2); text.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_TXT_MSG<<2);
	CHECK(f.allow(text,sw,p,0,0,100,true,0)); CHECK(!f.allow(text,sw,p,1,0,100,true,0));
	CHECK(f.stats.drops[PacketFilter::Rate]==1);

	PacketFilter g; PacketFilterPrefs q; packetFilterDefaults(q); q.advert_hours=1;
	const uint32_t epoch=1800000000u;
	mesh::Packet advert; advert.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ADVERT<<2); advert.path_len=0; advert.payload_len=100; memset(advert.payload,0,100);
	auto stamp=[&](uint32_t ts) { memcpy(advert.payload+32,&ts,4); };
	stamp(epoch-7200); CHECK(g.allow(advert,sw,q,0,epoch,100,false,0));
	stamp(epoch); CHECK(g.allow(advert,sw,q,1,epoch,100,false,0));
	stamp(epoch+60); CHECK(!g.allow(advert,sw,q,2,epoch,100,false,0));
	CHECK(g.stats.drops[PacketFilter::Advert]==1);
	PacketFilter h; q.rates[4].limit=1; advert.payload[0]=2;
	stamp(epoch-7200); CHECK(h.allow(advert,sw,q,0,epoch,100,false,0));
	stamp(epoch); CHECK(!h.allow(advert,sw,q,1,epoch,100,false,0));
	CHECK(h.stats.drops[PacketFilter::Rate]==1 && !h.stats.drops[PacketFilter::Advert]);
	q.rates[4].limit=0; CHECK(h.allow(advert,sw,q,2,epoch,100,false,0));
	CHECK(!h.allow(advert,sw,q,3,epoch,100,false,0) && h.stats.drops[PacketFilter::Advert]==1);

	PacketFilter s; PacketFilterPrefs r; packetFilterDefaults(r); r.rates[0]={4,60,2,0};
	for (unsigned i=0;i<4;++i) CHECK(s.allow(request(1,2),sw,r,i,0,100,false,2));
	CHECK(!s.allow(request(1,2),sw,r,4,0,100,false,2));
}

TEST(packet_filter_reclaim,"UNIT-PFILTER-024","A full rate table reuses the oldest one-off source but never limit-one state or active sources") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.rates[0].limit=2;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(f.allow(request(1,i),sw,p,i,0,100,false,0));
	auto fresh=request(9,9);
	CHECK(f.allow(fresh,sw,p,100,0,100,false,0)); CHECK(f.allow(fresh,sw,p,101,0,100,false,0));
	CHECK(!f.allow(fresh,sw,p,102,0,100,false,0)); CHECK(f.stats.full==0);

	PacketFilter g; PacketFilterPrefs one; packetFilterDefaults(one); one.rates[0].limit=1;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(g.allow(request(1,i),sw,one,i,0,100,false,0));
	CHECK(g.allow(request(9,9),sw,one,100,0,100,false,0)); CHECK(g.stats.full==1);
	CHECK(!g.allow(request(1,0),sw,one,101,0,100,false,0));

	PacketFilter h;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) { CHECK(h.allow(request(1,i),sw,p,i,0,100,false,0)); CHECK(h.allow(request(1,i),sw,p,i,0,100,false,0)); }
	CHECK(h.allow(request(9,9),sw,p,100,0,100,false,0)); CHECK(h.stats.full==1);
	CHECK(!h.allow(request(1,0),sw,p,101,0,100,false,0));
}

TEST(packet_filter_cap,"UNIT-PFILTER-025","Emergency type caps apply after per-source rules persist and count identically in dry run") {
	PacketFilter live, dry; PacketFilterPrefs p; packetFilterDefaults(p); char out[161];
	CHECK(!p.caps[0].limit && p.caps[0].seconds==60);
	CHECK(live.command(switches,p,"filter cap 0 3 10",out,sizeof(out))==2 && p.caps[0].limit==3 && p.caps[0].seconds==10);
	for (const char *bad : {"filter cap 12 1 10","filter cap 0 1 0","filter cap 0 x 10"}) {
		PacketFilterPrefs before=p; CHECK(live.command(switches,p,bad,out,sizeof(out))==1 && !memcmp(&p,&before,sizeof(p)));
	}
	PacketFilterPrefs q=p; q.dryrun=1;
	for (unsigned i=0;i<5;++i) {
		CHECK(live.allow(request(1,i),sw,p,i,0,100,false,0)==(i<3));
		CHECK(dry.allow(request(1,i),sw,q,i,0,100,false,0));
		CHECK(live.stats.drops[PacketFilter::Cap]==dry.stats.drops[PacketFilter::Cap]);
	}
	CHECK(live.allow(request(1,7),sw,p,10000,0,100,false,0));
	p.rates[0].limit=1; PacketFilter order;
	CHECK(order.allow(request(2,2),sw,p,0,0,100,false,0)); CHECK(!order.allow(request(2,2),sw,p,1,0,100,false,0));
	CHECK(order.stats.drops[PacketFilter::Rate]==1 && !order.stats.drops[PacketFilter::Cap]);
	CHECK(live.command(switches,p,"filter",out,sizeof(out))==1 && strstr(out,"cap:1") && strstr(out,"cap:2"));
	CHECK(live.command(switches,p,"filter cap 0",out,sizeof(out))==1 && !strcmp(out,"00:3,10"));
	NodePrefs original; initNodePrefs(&original); original.packet_filter.caps[6]={9,30};
	for (bool server : {false,true}) {
		FilterStream stream; CHECK(server?serverPrefsToJson(original,stream):companionPrefsToJson(original,stream));
		NodePrefs loaded; initNodePrefs(&loaded);
		CHECK(server?serverPrefsFromJson(loaded,stream):companionPrefsFromJson(loaded,stream));
		CHECK(loaded.packet_filter.caps[6].limit==9 && loaded.packet_filter.caps[6].seconds==30 && !loaded.packet_filter.caps[0].limit);
	}
}

TEST(packet_filter_wardriving,"UNIT-PFILTER-026","Wardriving is a filter rule: command summary master switch dry run reset and statistics") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); ForwardFilters s; forwardFilterDefaults(s); char out[161];
	CHECK(!s.wardriving);
	mesh::Packet w; w.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_GRP_TXT<<2); w.path_len=0; w.payload_len=19;
	w.payload[0]=0x81; w.payload[1]=0x19; w.payload[2]=0x64; for (int i=0;i<16;++i) w.payload[3+i]=i;
	CHECK(f.allow(w,s,p,0,0,100,false,0));
	CHECK(f.command(s,p,"filter wardriving",out,sizeof(out))==1 && !strcmp(out,"> filter wardriving allow"));
	CHECK(f.command(s,p,"filter wardriving block",out,sizeof(out))==2 && s.wardriving==2);
	CHECK(f.command(s,p,"filter wardriving block",out,sizeof(out))==1);
	CHECK(f.command(s,p,"filter wardriving maybe",out,sizeof(out))==1 && s.wardriving==2 && strstr(out,"Error"));
	CHECK(!f.allow(w,s,p,1,0,100,false,0) && f.stats.drops[PacketFilter::Wardriving]==1);
	CHECK(f.allow(w,s,p,2,0,100,true,0)==false);
	CHECK(f.command(s,p,"filter",out,sizeof(out))==1 && strstr(out,"wardriving:block") && strstr(out,"wardriving:2"));
	p.dryrun=1; CHECK(f.allow(w,s,p,3,0,100,false,0) && f.stats.drops[PacketFilter::Wardriving]==3);
	p.dryrun=0; p.enabled=0; CHECK(f.allow(w,s,p,4,0,100,false,0));
	p.enabled=1; CHECK(f.command(s,p,"filter wardriving scoped",out,sizeof(out))==2 && s.wardriving==1);
	w.header=ROUTE_TYPE_TRANSPORT_FLOOD|(PAYLOAD_TYPE_GRP_TXT<<2); w.transport_codes[0]=7; w.transport_codes[1]=0;
	CHECK(f.allow(w,s,p,5,0,100,false,0));
	CHECK(f.command(s,p,"filter reset",out,sizeof(out))==2 && !s.wardriving);
	CHECK(f.command(s,p,"filter stats wardriving",out,sizeof(out))==1 && strstr(out,"drops=3"));
}

#include "test.h"
#include <helpers/PacketFilter.h>
#include <helpers/NodePrefs.h>
#include <cstring>

namespace {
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
		CHECK(f.allow(noisy,p,t,0,100,false,0)==expected);
		CHECK(f.allow(other,p,t+1,0,100,false,0)==expected);
		CHECK(f.allow(other_pair,p,t+2,0,100,false,0)==expected);
		CHECK(f.allow(request(1,20+t/19000),p,t+3,0,100,false,0));
		CHECK(f.allow(request(20+t/19000,2),p,t+4,0,100,false,0));
	}
	CHECK(f.stats.drops[PacketFilter::Rate]>0);
	if (PacketFilter::FlowSlots>=16) CHECK(f.stats.full==0);
}
TEST(packet_filter_cli,"UNIT-PFILTER-002","Advanced filter defaults strict configuration and bounded queries preserve the legacy switches") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); char out[161];
	CHECK(packetFilterValid(p) && !p.enabled && !p.dryrun && p.rates[5].hops==32);
	CHECK(f.command(p,"filter on",out,sizeof(out))==2 && p.enabled);
	CHECK(f.command(p,"filter rate 0 2 60 1",out,sizeof(out))==2);
	CHECK(p.rates[0].limit==2 && p.rates[0].soft==1);
	CHECK(f.command(p,"filter path add A1B2",out,sizeof(out))==2);
	CHECK(f.command(p,"filter sender add Bob 60 50",out,sizeof(out))==2);
	CHECK(f.command(p,"filter watch add #bots",out,sizeof(out))==2);
	CHECK(packetFilterValid(p));
	for (const char *cmd : {"filter rate -1 2 60","filter rate 0 1 0","filter rate 0 1 60 2","filter hops 12 1","filter hash 4","filter path add 123","filter sender add Bob2 -1","filter age 10081"}) {
		PacketFilterPrefs before=p;
		CHECK(f.command(p,cmd,out,sizeof(out))==1 && !memcmp(&p,&before,sizeof(p)));
	}
	CHECK(f.command(p,"filter data on",out,sizeof(out))==0);
}
TEST(packet_filter_reply,"UNIT-PFILTER-003","Local reply budgets isolate requesters and classes while preserving protected administration") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.reply_limit=1;
	uint8_t a[32]={1}, b[32]={1}; b[31]=2;
	CHECK(f.allowReply(p,a,1,0,false)); CHECK(!f.allowReply(p,a,1,1,false));
	CHECK(f.allowReply(p,b,1,1,false)); CHECK(f.allowReply(p,a,2,1,false));
	CHECK(f.allowReply(p,a,1,1,true)); CHECK(f.allowReply(p,a,1,60000,false));
}
TEST(packet_filter_hops,"UNIT-PFILTER-004","Hop hash and aligned path filters honor dry run and forwarding exemptions") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1;
	auto packet=request(1,2); packet.path_len=9;
	CHECK(!f.allow(packet,p,0,0,123,false,0));
	p.dryrun=1; CHECK(f.allow(packet,p,0,0,123,false,0));
	CHECK(f.stats.saved_ms==123 && f.stats.projected_ms==123);
	p.dryrun=0; CHECK(f.allow(packet,p,0,0,123,true,0));
	p.rates[0].limit=0; packet.path_len=7; CHECK(f.allow(packet,p,0,0,123,false,0));
	packet.path_len=8; CHECK(!f.allow(packet,p,0,0,123,false,0));
	packet.header=(packet.header&~3)|ROUTE_TYPE_DIRECT; CHECK(f.allow(packet,p,0,0,123,false,0));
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
	CHECK(!f.allow(group(0),p,0,1767225600,100,false,0));
	CHECK(f.allow(group(4),p,0,1767225600,100,false,0));
	p.channels[0][0]=0; strcpy(p.watch[0],"#bots");
	strcpy(p.senders[0].pattern,"Alice"); p.senders[0].probability=100;
	CHECK(!f.allow(group(0),p,1,1767225600,100,false,0));
	CHECK(f.allow(group(2),p,1,1767225600,100,false,0));
	CHECK(!f.allow(group(3),p,1,1767225600,100,false,0));
	p.senders[0].seconds=60;
	CHECK(f.allow(group(0),p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(0),p,19000,1767225600,100,false,0));
	CHECK(!f.allow(group(0),p,38000,1767225600,100,false,0));
	CHECK(f.allow(group(0),p,60000,1767225600,100,false,0));
	p.senders[0]={}; strcpy(p.texts[0].pattern,"^hell"); p.texts[0].probability=100;
	CHECK(!f.allow(group(0),p,60001,1767225600,100,false,0));
	p.texts[0]={}; p.age_minutes=60;
	CHECK(!f.allow(group(5),p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(9),p,0,1767225600,100,false,0));
	CHECK(f.allow(group(5),p,0,1000,100,false,0));
	p.age_minutes=0; p.malformed=1;
	CHECK(!f.allow(group(6),p,0,1000,100,false,0));
	CHECK(!f.allow(group(7),p,0,1767225600,100,false,0));
	CHECK(!f.allow(group(8),p,0,1767225600,100,false,0));
	auto bad=group(0); bad.payload[1]^=1;
	CHECK(f.allow(bad,p,0,1767225600,100,false,0));
}
TEST(packet_filter_scoring,"UNIT-PFILTER-006","Group text flow scoring isolates senders decays after idle and permits conversational bursts") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[5].limit=0; p.flow=1;
	CHECK(f.allow(group(1),p,0,1767225600,100,false,0));
	CHECK(f.allow(group(1),p,1000,1767225600,100,false,0));
	CHECK(f.allow(group(1),p,2000,1767225600,100,false,0));
	CHECK(f.allow(group(1),p,3000,1767225600,100,false,0));
	CHECK(!f.allow(group(1),p,4000,1767225600,100,false,0));
	CHECK(f.allow(group(2),p,4000,1767225600,100,false,0));
	CHECK(f.allow(group(1),p,500000,1767225600,100,false,0));
	CHECK(f.stats.drops[PacketFilter::Flow]==1);
}
TEST(packet_filter_storage,"UNIT-PFILTER-007","Advanced filter JSON round trips all roles while old preferences retain disabled defaults") {
	NodePrefs original; initNodePrefs(&original); PacketFilter f; char out[160];
	for (const char *cmd : {"filter on","filter dryrun on","filter hash 2","filter malformed on","filter reply 2 45","filter flow 10 15 20","filter advert 24","filter age 60","filter flow on","filter cancel on","filter rate 0 2 60 1","filter sender add Alice 60","filter text add ^hello 30 50","filter watch add #bots","filter channel add Public","filter path add 12AB"})
		CHECK(f.command(original.packet_filter,cmd,out,sizeof(out))==2);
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
		CHECK(!loaded.packet_filter.enabled && loaded.packet_filter.hash_bytes==1 && !loaded.forward_filters.data);
		FilterStream corrupt; corrupt.data="{zc:{packet_filter:{enabled:1,hash:4}}}";
		CHECK(server?serverPrefsFromJson(loaded,corrupt):companionPrefsFromJson(loaded,corrupt));
		CHECK(!loaded.packet_filter.enabled && packetFilterValid(loaded.packet_filter));
	}
}
TEST(packet_filter_state_bounds,"UNIT-PFILTER-008","Rate tables fail open on exhaustion without evicting active pairs and recover across timer wrap") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=1;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(f.allow(request(1,i),p,UINT32_MAX-1000,0,100,false,0));
	CHECK(f.allow(request(2,100),p,UINT32_MAX-999,0,100,false,0));
	CHECK(!f.allow(request(1,0),p,UINT32_MAX-998,0,100,false,0));
	CHECK(f.stats.full>0);
	CHECK(f.allow(request(1,0),p,60000,0,100,false,0));
	CHECK(f.allow(request(2,100),p,60000,0,100,false,0));
	p.dryrun=1; CHECK(f.allow(request(1,0),p,60001,0,100,false,0));
	CHECK(f.stats.projected_ms==100);
	f.resetStats(); CHECK(f.stats.saved_ms==0 && f.stats.projected_ms==0);
	p.dryrun=0; CHECK(!f.allow(request(1,0),p,60002,0,100,false,0));
	f.resetState(); p.rates[1].seconds=1;
	for (unsigned i=0;i<PacketFilter::FlowSlots;++i) CHECK(f.allow(request(1,i),p,0,0,100,false,0));
	auto response=request(2,100); response.header=(response.header&3)|(PAYLOAD_TYPE_RESPONSE<<2);
	CHECK(f.allow(response,p,2000,0,100,false,0));
	CHECK(!f.allow(request(1,0),p,2001,0,100,false,0));
}

TEST(packet_filter_transaction,"UNIT-PFILTER-011","Filter settings rollback on storage failure and runtime commands do not persist or reset rate state") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); char out[161]; unsigned saves=0; bool persist=true;
	auto run=[&](const char *cmd) { return f.handle(p,cmd,out,sizeof(out),[&](){ ++saves; return persist; }); };
	CHECK(run("filter on")==2 && p.enabled && saves==1);
	CHECK(run("filter rate 0 1 60")==2);
	CHECK(f.allow(request(1,2),p,0,0,100,false,0));
	persist=false; CHECK(run("filter reset")==2 && p.enabled && p.rates[0].limit==1);
	CHECK(strstr(out,"could not save")); CHECK(!f.allow(request(1,2),p,1,0,100,false,0));
	unsigned before=saves;
	CHECK(run("filter stats rate")==1 && saves==before);
	CHECK(run("filter advert clear")==1 && saves==before);
	persist=true; CHECK(run("filter reset")==2 && !p.enabled && f.stats.drops[PacketFilter::Rate]==1);
	CHECK(run("filter on")==2);
	CHECK(f.allow(request(1,2),p,2,0,100,false,0));
}
TEST(packet_filter_adverts,"UNIT-PFILTER-012","Advert windows use complete origin keys honor monotonic expiry and retain bounded cache capacity") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.advert_hours=1; p.rates[4].limit=0;
	mesh::Packet advert; advert.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ADVERT<<2); advert.payload_len=96; memset(advert.payload,0,96);
	CHECK(f.allow(advert,p,0,0,100,false,0));
	CHECK(!f.allow(advert,p,1,0,100,false,0));
	advert.payload[31]=1; CHECK(f.allow(advert,p,1,0,100,false,0));
	advert.payload[31]=0; CHECK(f.allow(advert,p,3600000,0,100,false,0));
	for (unsigned i=2;i<PacketFilter::AdvertSlots+16;++i) { advert.payload[30]=i>>8; advert.payload[31]=i; CHECK(f.allow(advert,p,3600001+i,0,100,false,0)); }
	char out[161]; char capacity[32]; snprintf(capacity,sizeof(capacity),"cache=%u/%u",PacketFilter::AdvertSlots,PacketFilter::AdvertSlots);
	CHECK(f.command(p,"filter advert",out,sizeof(out))==1 && strstr(out,capacity));
	CHECK(f.command(p,"filter advert clear",out,sizeof(out))==1);
	CHECK(f.allow(advert,p,3600500,0,100,false,0));
}
TEST(packet_filter_alignment,"UNIT-PFILTER-013","Path prefixes match whole aligned hops and invalid packed lengths are rejected without reading payload") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=0;
	p.paths[0]={{0xa1,0xb2,0,0},2}; auto packet=request(1,2); packet.path_len=2; packet.path[0]=0xa1; packet.path[1]=0xb2;
	CHECK(f.allow(packet,p,0,0,100,false,0));
	packet.path_len=0x41; CHECK(!f.allow(packet,p,0,0,100,false,0));
	packet.path[0]=0; packet.path[1]=0xa1; packet.path[2]=0xb2; packet.path[3]=0; packet.path_len=0x42;
	CHECK(f.allow(packet,p,0,0,100,false,0));
	packet.path_len=0xc1; CHECK(!f.allow(packet,p,0,0,100,false,0));
	packet.path_len=0; packet.payload_len=MAX_PACKET_PAYLOAD+1; CHECK(!f.allow(packet,p,0,0,100,false,0));
}
TEST(packet_filter_soft_dryrun,"UNIT-PFILTER-014","Soft cutoff boundaries and dry run produce identical counted decisions with saturating airtime statistics") {
	PacketFilter live, dry; PacketFilterPrefs p,q; packetFilterDefaults(p); p.enabled=1; p.rates[0]={4,60,2,8}; q=p; q.dryrun=1;
	const bool expected[]={true,true,false,false,false};
	for (unsigned i=0;i<5;++i) {
		CHECK(live.allow(request(1,2),p,i,0,100,false,0)==expected[i]);
		CHECK(dry.allow(request(1,2),q,i,0,100,false,0));
		CHECK(live.stats.drops[PacketFilter::Rate]==dry.stats.drops[PacketFilter::Rate]);
	}
	CHECK(live.stats.saved_ms==300 && dry.stats.projected_ms==300 && !dry.stats.saved_ms);
	live.stats.saved_ms=UINT32_MAX-1; live.stats.drops[PacketFilter::Rate]=UINT32_MAX;
	CHECK(!live.allow(request(1,2),p,10,0,100,false,0));
	CHECK(live.stats.saved_ms==UINT32_MAX && live.stats.drops[PacketFilter::Rate]==UINT32_MAX);
	live.resetStats(); char out[161]; live.command(p,"filter stats top",out,sizeof(out)); CHECK(!strstr(out,"t0"));
}

TEST(packet_filter_truncated_groups,"UNIT-PFILTER-015","Malformed group ciphertext framing is rejected before crypto while opaque valid blocks remain forwardable") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1;
	mesh::Packet packet; packet.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_GRP_TXT<<2); memset(packet.payload,0xff,sizeof(packet.payload));
	for (unsigned len=0;len<=MAX_PACKET_PAYLOAD;++len) {
		packet.payload_len=len;
		bool valid=len>=19 && (len-3)%16==0;
		CHECK(f.allow(packet,p,0,0,100,false,0)==valid);
	}
}

TEST(packet_filter_observable_keys,"UNIT-PFILTER-016","Anonymous budgets use full source keys and destination pairs while identity-free traffic never shares a global bucket") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[7].limit=1; p.rates[3].limit=1;
	mesh::Packet a; a.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ANON_REQ<<2); a.payload_len=51;
	memset(a.payload,0,51); a.payload[0]=1; a.payload[1]=0xab; a.payload[32]=1;
	auto b=a; b.payload[32]=2;
	CHECK(f.allow(a,p,0,0,100,false,0)); CHECK(!f.allow(a,p,1,0,100,false,0));
	CHECK(f.allow(b,p,1,0,100,false,0)); a.payload[0]=2; CHECK(f.allow(a,p,1,0,100,false,0));
	mesh::Packet ack; ack.header=ROUTE_TYPE_FLOOD|(PAYLOAD_TYPE_ACK<<2); ack.payload_len=4; memset(ack.payload,0,4);
	CHECK(f.allow(ack,p,1,0,100,false,0)); CHECK(f.allow(ack,p,2,0,100,false,0)); CHECK(f.stats.unknown==2);
}
TEST(packet_filter_rule_order,"UNIT-PFILTER-017","Throttled rule passes continue to later rules and dosing at 100 percent remains deterministic") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[5].limit=0;
	strcpy(p.senders[0].pattern,"Alice"); p.senders[0].seconds=60; p.senders[0].probability=100;
	strcpy(p.texts[0].pattern,"^hello"); p.texts[0].probability=100;
	CHECK(!f.allow(group(0),p,0,1767225600,100,false,0));
	CHECK(f.stats.sender_pass[0]==1 && f.stats.texts[0]==1 && !f.stats.senders[0]);
	CHECK(!f.allow(group(0),p,1,1767225600,100,false,0));
	CHECK(f.stats.senders[0]==1 && f.stats.texts[0]==1);
}

TEST(packet_filter_priority_request,"UNIT-PFILTER-019","ACL forwarding priority bypasses hop policy without bypassing independent request pair budgets") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1; p.rates[0].limit=1; p.rates[0].hops=0;
	CHECK(f.allow(request(1,2),p,0,0,100,true,0));
	CHECK(!f.allow(request(1,2),p,1,0,100,true,0));
	CHECK(f.allow(request(1,3),p,1,0,100,true,0));
	CHECK(!f.stats.drops[PacketFilter::Hops] && f.stats.drops[PacketFilter::Rate]==1);
}

TEST(packet_filter_max_limit,"UNIT-PFILTER-020","Maximum configured request and reply limits stop at 65535 without counter rollover or unlimited admission") {
	PacketFilter f; PacketFilterPrefs p; packetFilterDefaults(p); p.enabled=1;
	p.rates[0]={65535,65535,0,8}; p.reply_limit=65535; p.reply_seconds=65535;
	uint8_t source[32]={1};
	for (unsigned i=0;i<65535;++i) {
		CHECK(f.allow(request(1,2),p,0,0,100,false,0));
		CHECK(f.allowReply(p,source,1,0,false));
	}
	for (unsigned i=0;i<4;++i) {
		CHECK(!f.allow(request(1,2),p,0,0,100,false,0));
		CHECK(!f.allowReply(p,source,1,0,false));
	}
	CHECK(f.allow(request(1,2),p,65535000,0,100,false,0));
	CHECK(f.allowReply(p,source,1,65535000,false));
}

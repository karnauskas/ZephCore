#include "dispatcher_fixture.h"
#include <mesh/Mesh.h>
using namespace test_support;

TEST(dispatch_send, "UNIT-DISPATCH-001", "Immediate wake delayed dispatch and exactly-once completion") {
    Fixture f; f.begin();
    f.dispatcher.sendPacket(f.packet(), 2, 20);
    CHECK(f.dispatcher.wakes == std::vector<uint32_t>({20}));
    f.clock.now = 119; f.dispatcher.loop(); CHECK(f.radio.attempts == 0);
    f.clock.now = 120; f.dispatcher.loop();
    CHECK(f.radio.sent == std::vector<std::vector<uint8_t>>({{9, 0, 0xAA}}));
    CHECK(f.pool.getFreeCount() == 31 && f.dispatcher.getNumSentFlood() == 0);
    f.complete(); f.dispatcher.loop();
    CHECK(f.radio.finished == 1 && f.pool.getFreeCount() == 32);
    CHECK(f.dispatcher.getNumSentFlood() == 1 && f.dispatcher.getTotalAirTime() == 100);
    f.dispatcher.sendPacket(f.packet(), 2, 0); CHECK(f.dispatcher.wakes.back() == 0);
    f.dispatcher.loop(); f.complete(); CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_timeout, "UNIT-DISPATCH-002", "TX timeout releases ownership and next send recovers") {
    Fixture f; f.begin(); f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop();
    f.clock.now = 400; f.dispatcher.loop(); CHECK(f.pool.getFreeCount() == 31);
    f.clock.now = 401; f.dispatcher.loop();  // expired, but the radio has not concluded: hold
    CHECK(f.dispatcher.failures == 0 && f.radio.finished == 0 && f.pool.getFreeCount() == 31);
    f.radio.active = false; f.dispatcher.loop();  // the radio's own TX watchdog gave up
    CHECK(f.dispatcher.failures == 1 && f.radio.finished == 1 && f.pool.getFreeCount() == 32);
    CHECK(f.dispatcher.getNumSentFlood() == 0 && f.dispatcher.getTotalAirTime() == 0);
    f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop(); f.complete();
    CHECK(f.dispatcher.getNumSentFlood() == 1 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_refusal, "UNIT-DISPATCH-003", "Driver refusal preserves priority schedule and accounting") {
    Fixture f; f.begin(); f.radio.accept = false;
    auto p = f.packet(); f.dispatcher.sendPacket(p, 3); f.dispatcher.loop();
    CHECK(f.pool.getOutboundByIdx(0) == p && f.pool.getOutboundSchedule(0) == 200);
    CHECK(f.pool.peekNextOutboundPriority(200) == 3);
    CHECK(f.dispatcher.getTotalAirTime() == 0 && f.dispatcher.getNumSentFlood() == 0);
    f.clock.now = 199; f.dispatcher.loop(); CHECK(f.radio.attempts == 1);
    f.radio.accept = true; f.clock.now = 200; f.dispatcher.loop(); f.complete();
    CHECK(f.radio.attempts == 2 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_lbt, "UNIT-DISPATCH-004", "LBT starvation survives interleaved retry-gap wakes") {
    Fixture f; f.begin(); f.radio.accept = false;
    f.dispatcher.sendPacket(f.packet(), 1);
    for (unsigned now = 100; now <= 60200; now += 100) {
        f.clock.now = now; f.dispatcher.loop();
        f.clock.now = now + 50; f.dispatcher.loop(); // RX wake while nothing is due
    }
    CHECK((f.dispatcher.getErrFlags() & ERR_EVENT_CAD_TIMEOUT) != 0);
    CHECK(f.radio.relaxations == 1 && f.radio.recoveries == 0);
    CHECK(f.dispatcher.getNumSentFlood() == 0 && f.pool.getOutboundTotal() == 1);
    f.radio.accept = true; f.clock.now = 60300; f.dispatcher.loop(); f.complete();
    CHECK(f.pool.getFreeCount() == 32);
    f.radio.accept = false; f.dispatcher.sendPacket(f.packet(), 1); f.dispatcher.loop();
    CHECK(f.radio.relaxations == 1); // successful send ended the old streak
    f.radio.accept = true; f.clock.now += 100; f.dispatcher.loop(); f.complete();
}
TEST(dispatch_final_gate, "UNIT-DISPATCH-005", "Final RX gate requeues without driver call or lost priority") {
    Fixture f; f.begin(); f.radio.block_final_gate = true;
    auto p = f.packet(); f.dispatcher.sendPacket(p, 3); f.dispatcher.loop();
    CHECK(f.radio.attempts == 0 && f.pool.getOutboundByIdx(0) == p);
    CHECK(f.pool.peekNextOutboundPriority(200) == 3 && f.dispatcher.wakes.back() == 100);
    f.radio.block_final_gate = false; f.clock.now = 200; f.dispatcher.loop(); f.complete();
    CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_busy_recovery, "UNIT-DISPATCH-006", "Persistent RX busy recovers and resumes sending") {
    Fixture f; f.begin(); f.radio.receiving = true;
    f.dispatcher.sendPacket(f.packet(), 0);
    f.clock.now = 101; f.dispatcher.loop(); CHECK(f.radio.attempts == 0);
    f.clock.now = 4102; f.dispatcher.loop();
    CHECK(f.radio.recoveries == 1 && f.radio.attempts == 1);
    CHECK((f.dispatcher.getErrFlags() & ERR_EVENT_CAD_TIMEOUT) != 0);
    f.complete(); CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_budget, "UNIT-DISPATCH-007", "Airtime budget gates and refills at the exact threshold") {
    Fixture f; f.begin(10); // 100ms initial budget, 50ms admission threshold
    f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop(); f.complete();
    f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop();
    CHECK(f.radio.attempts == 1 && f.dispatcher.wakes.back() == 501);
    f.clock.now = 599; f.dispatcher.loop(); CHECK(f.radio.attempts == 1);
    f.clock.now = 609; f.dispatcher.loop(); CHECK(f.radio.attempts == 2);
    f.complete(); CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_admin_budget, "UNIT-DISPATCH-008", "Due admin packet can transmit after budget depletion") {
    Fixture f; f.begin(10);
    f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop(); f.complete();
    f.dispatcher.sendPacket(f.packet(PAYLOAD_TYPE_REQ), 0, 10);
    f.dispatcher.loop(); CHECK(f.radio.attempts == 1);
    f.clock.now += 10; f.dispatcher.loop(); CHECK(f.radio.attempts == 2);
    f.complete(); CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_admin_scope, "UNIT-DISPATCH-018", "Only this node's due admin packet bypasses a short budget and it is the packet sent") {
    Fixture f; f.begin(10);
    f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop(); f.complete();
    auto forwarded = f.packet(PAYLOAD_TYPE_REQ); forwarded->forwarding_state = 1;
    f.dispatcher.sendPacket(forwarded, 0);
    f.dispatcher.loop(); CHECK(f.radio.attempts == 1);
    f.dispatcher.sendPacket(f.packet(PAYLOAD_TYPE_TXT_MSG), 0);
    auto own = f.packet(PAYLOAD_TYPE_RESPONSE); uint8_t own_header = own->header;
    f.dispatcher.sendPacket(own, 5);
    f.dispatcher.loop();
    CHECK(f.radio.attempts == 2 && f.radio.sent.back()[0] == own_header);
    f.complete(); f.dispatcher.loop();
    CHECK(f.radio.attempts == 2 && f.pool.getOutboundTotal() == 2);
    for (int i = 0; i < 2; ++i) { f.clock.now += 3600000; f.dispatcher.loop(); f.complete(); }
    CHECK(f.radio.attempts == 4 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_rx_drain, "UNIT-DISPATCH-009", "One wake drains RX ring rejects invalid packets and returns slots") {
    Fixture f; f.begin();
    f.radio.incoming = {{8}, {9, 0, 0xAA}, {0x49, 0, 0xAA}, {9, 0xC0, 0xAA}, {10, 0, 0xBB}};
    f.dispatcher.loop();
    CHECK(f.radio.incoming.empty() && f.dispatcher.received.size() == 2);
    CHECK(f.dispatcher.received[0]._snr == -9);
    CHECK(f.dispatcher.getNumRecvFlood() == 1 && f.dispatcher.getNumRecvDirect() == 1);
    CHECK(f.dispatcher.getReceiveAirTime() == 200 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_rx_pool_full, "UNIT-DISPATCH-019", "A full packet pool leaves received data queued until a slot frees") {
    Fixture f; f.begin();
    std::vector<mesh::Packet*> held;
    while (auto *p = f.pool.allocNew()) held.push_back(p);
    f.radio.incoming = {{9, 0, 0xAA}, {10, 0, 0xBB}};
    f.dispatcher.loop();
    CHECK(f.radio.incoming.size() == 2 && f.dispatcher.received.empty());
    f.pool.free(held.back()); held.pop_back();
    f.dispatcher.loop();
    CHECK(f.radio.incoming.empty() && f.dispatcher.received.size() == 2);
    CHECK(f.dispatcher.received[0].payload[0] == 0xAA && f.dispatcher.received[1].payload[0] == 0xBB);
    for (auto *p : held) f.pool.free(p);
    CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_rx_ownership, "UNIT-DISPATCH-010", "Manual hold and delayed retransmit retain correct ownership") {
    Fixture f; f.begin(); f.dispatcher.action = ACTION_MANUAL_HOLD;
    f.radio.incoming = {{9, 0, 0xAA}}; f.dispatcher.loop();
    CHECK(f.dispatcher.held.size() == 1 && f.pool.getFreeCount() == 31);
    f.dispatcher.releasePacket(f.dispatcher.held[0]); f.dispatcher.held.clear();
    f.dispatcher.action = ACTION_RETRANSMIT_DELAYED(3, 200);
    f.radio.incoming = {{9, 0, 0xBB}}; f.dispatcher.loop();
    CHECK(f.pool.getOutboundTotal() == 1 && f.radio.attempts == 0);
    CHECK(f.dispatcher.wakes.back() == 200 && f.pool.peekNextOutboundPriority(300) == 3);
    f.clock.now = 300; f.dispatcher.loop(); f.complete(); CHECK(f.pool.getFreeCount() == 32);
}
TEST(dispatch_maintenance, "UNIT-DISPATCH-011", "Maintenance never consumes TX completion and reports CAD changes") {
    Fixture f; f.begin(); f.dispatcher.sendPacket(f.packet(), 0); f.dispatcher.loop();
    f.radio.completion = true; auto queries = f.radio.completion_queries;
    f.dispatcher.maintenanceLoop(); CHECK(f.radio.completion_queries == queries && f.radio.completion);
    f.radio.cad_offset = 2; f.dispatcher.maintenanceLoop(); f.dispatcher.maintenanceLoop();
    CHECK(f.dispatcher.offsets == std::vector<int8_t>({2}));
    CHECK(f.radio.cad_ticks == 3 && f.radio.radio_ticks == 3 && f.radio.noise_ticks == 3);
    f.dispatcher.loop(); CHECK(f.dispatcher.getNumSentFlood() == 1 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_stall, "UNIT-DISPATCH-012", "Stall watchdog latches without perpetual immediate deadline") {
    Fixture f; f.begin(); f.radio.recv_mode = false; f.dispatcher.maintenanceLoop();
    CHECK(f.dispatcher.msUntilNextMaintenance() == 8000);
    f.clock.now += 8001; f.dispatcher.maintenanceLoop();
    CHECK((f.dispatcher.getErrFlags() & ERR_EVENT_STARTRX_TIMEOUT) != 0);
    CHECK(f.dispatcher.msUntilNextMaintenance() == mesh::MAINTENANCE_IDLE);
    f.radio.maintenance = 75; CHECK(f.dispatcher.msUntilNextMaintenance() == 75);
}
TEST(dispatch_invalid_send, "UNIT-DISPATCH-013", "Invalid outbound packet releases slot without queue wake") {
    Fixture f; f.begin();
    auto p = f.packet(); p->path_len = 0xC0; f.dispatcher.sendPacket(p, 0);
    p = f.packet(); p->payload_len = 185; f.dispatcher.sendPacket(p, 0);
    CHECK(f.pool.getFreeCount() == 32 && f.pool.getOutboundTotal() == 0 && f.dispatcher.wakes.empty());
    std::vector<mesh::Packet*> held;
    for (int i = 0; i < 32; ++i) held.push_back(f.packet());
    CHECK(f.dispatcher.obtainNewPacket() == nullptr);
    CHECK((f.dispatcher.getErrFlags() & ERR_EVENT_FULL) != 0);
    for (auto slot : held) f.dispatcher.releasePacket(slot);
    f.dispatcher.resetStats(); CHECK(f.dispatcher.getErrFlags() == 0);
}
TEST(dispatch_truncated_header, "UNIT-DISPATCH-014", "Dispatcher parser rejects incomplete route headers before reading") {
    Fixture f; f.begin();
    for (uint8_t header : {0x08, 0x09, 0x0A, 0x0B}) {
        unsigned required = (header == 0x08 || header == 0x0B) ? 6 : 2;
        for (unsigned len = 1; len < required; ++len) {
            std::vector<uint8_t> input(len, 0); if (len) input[0] = header;
            mesh::Packet p;
            CHECK(!f.dispatcher.tryParsePacket(&p, input.data(), len));
        }
    }
    mesh::Packet p;
    CHECK(!f.dispatcher.tryParsePacket(&p, nullptr, 0));
    CHECK(!f.dispatcher.tryParsePacket(&p, nullptr, -1));
    std::vector<uint8_t> oversized(256, 0);
    CHECK(!f.dispatcher.tryParsePacket(&p, oversized.data(), 256));
}
TEST(dispatch_airtime_reset, "UNIT-DISPATCH-015", "TX accounting uses modem airtime across stats reset while active") {
    Fixture f; f.begin();
    f.dispatcher.sendPacket(f.packet(PAYLOAD_TYPE_TXT_MSG, ROUTE_TYPE_DIRECT), 0);
    f.dispatcher.loop(); f.clock.now = 350;
    f.dispatcher.resetStats(); f.complete();
    CHECK(f.dispatcher.getNumSentDirect() == 1 && f.dispatcher.getNumSentFlood() == 0);
    CHECK(f.dispatcher.getTotalAirTime() == 100); // wall time was 250ms
    CHECK(f.radio.finished == 1 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_clock_wrap, "UNIT-DISPATCH-016", "Delayed send and TX expiry operate across clock wrap") {
    Fixture f; f.clock.now = 0xFFFFFFF0u; f.begin();
    f.dispatcher.sendPacket(f.packet(), 1, 32);
    f.clock.now = 0x0Fu; f.dispatcher.loop(); CHECK(f.radio.attempts == 0);
    f.clock.now = 0x10u; f.dispatcher.loop(); CHECK(f.radio.attempts == 1);
    f.clock.now = 0x10u + 301u; f.dispatcher.loop(); CHECK(f.dispatcher.failures == 0);
    f.radio.active = false; f.dispatcher.loop();
    CHECK(f.dispatcher.failures == 1 && f.pool.getFreeCount() == 32);
}
TEST(dispatch_generated_rx, "UNIT-DISPATCH-017", "Generated dispatcher inputs obey version header and path bounds") {
    Fixture f; f.begin(); uint32_t seed = 0xD15CA7C4;
    for (unsigned len = 0; len <= 255; ++len) for (unsigned n = 0; n < 16; ++n) {
        std::vector<uint8_t> input(len);
        for (auto& b : input) b = nextRandom(seed) >> 24;
        mesh::Packet p;
        if (f.dispatcher.tryParsePacket(&p, input.data(), len)) {
            CHECK(p.getPayloadVer() == 0 && p.getPathHashSize() <= 3);
            CHECK(p.getPathByteLen() <= 64 && p.payload_len <= 184);
            CHECK(p.getRawLength() == int(len));
        }
    }
    // Retain the existing Dispatcher contract for a complete, empty-payload frame.
    // Packet::readFrom has a stricter nonempty-payload contract; don't conflate them.
    const uint8_t empty[] = {9, 0}; mesh::Packet p;
    CHECK(f.dispatcher.tryParsePacket(&p, empty, sizeof(empty)) && p.payload_len == 0);
}

TEST(dispatch_cancel_forward,"UNIT-PFILTER-009","Duplicate heard cancels only matching queued forwarded floods with exactly once ownership") {
    Fixture f; f.begin();
    auto pending=f.packet(); pending->path_len=1; pending->path[0]=1; pending->forwarding_state=1;
    mesh::Packet heard=*pending;
    f.dispatcher.sendPacket(pending,2,1000);
    auto local=f.packet(); local->path_len=1; local->path[0]=1;
    f.dispatcher.sendPacket(local,2,1000);
    uint32_t airtime=0;
    CHECK(f.dispatcher.cancelPendingFlood(heard,true,airtime)==1 && airtime==100);
    CHECK(f.pool.getOutboundTotal()==2);
    CHECK(f.dispatcher.cancelPendingFlood(heard,true,airtime)==0);
    CHECK(f.dispatcher.cancelPendingFlood(heard,false,airtime)==1 && airtime==100);
    CHECK(f.pool.getOutboundTotal()==1 && f.pool.getFreeCount()==31);
    CHECK(f.dispatcher.cancelPendingFlood(heard,false,airtime)==0);
    f.clock.now=1100; f.dispatcher.loop();
    CHECK(f.dispatcher.cancelPendingFlood(heard,false,airtime)==0);
    f.complete(); CHECK(f.pool.getFreeCount()==32);
}
TEST(dispatch_cancel_boundaries,"UNIT-PFILTER-010","Cancellation preserves other scopes payloads routes hop progress and already started TX") {
    Fixture f; f.begin();
    auto p=f.packet(PAYLOAD_TYPE_TXT_MSG,ROUTE_TYPE_TRANSPORT_FLOOD);
    p->path_len=2; p->path[0]=1; p->path[1]=2; p->transport_codes[0]=12; p->forwarding_state=1;
    mesh::Packet heard=*p;
    f.dispatcher.sendPacket(p,2,1000); uint32_t air;
    heard.transport_codes[0]=13; CHECK(!f.dispatcher.cancelPendingFlood(heard,false,air)); heard=*p;
    heard.payload[0]^=1; CHECK(!f.dispatcher.cancelPendingFlood(heard,false,air)); heard=*p;
    heard.path_len=1; CHECK(!f.dispatcher.cancelPendingFlood(heard,false,air)); heard=*p;
    heard.header=(heard.header&~3)|ROUTE_TYPE_DIRECT; CHECK(!f.dispatcher.cancelPendingFlood(heard,false,air)); heard=*p;
    f.clock.now=1100; f.dispatcher.loop();
    CHECK(f.radio.attempts==1 && !f.dispatcher.cancelPendingFlood(heard,false,air));
    f.complete(); CHECK(f.pool.getFreeCount()==32);
    auto reused=f.packet(); CHECK(reused->forwarding_state==0); f.pool.free(reused);
}

TEST(dispatch_receive_provenance,"UNIT-PFILTER-018","Receive pipeline marks forwarded queue entries while local allocation resets provenance") {
    Fixture f; f.begin(); f.dispatcher.action=ACTION_RETRANSMIT_DELAYED(0,1000);
    f.radio.incoming.push_back({uint8_t((PAYLOAD_TYPE_TXT_MSG<<2)|ROUTE_TYPE_FLOOD),0,0xaa});
    f.dispatcher.loop(); CHECK(f.pool.getOutboundTotal()==1);
    auto queued=f.pool.getOutboundByIdx(0); CHECK(queued && (queued->forwarding_state&1));
    mesh::Packet heard=*queued; uint32_t airtime;
    CHECK(f.dispatcher.cancelPendingFlood(heard,false,airtime)==1 && airtime==100);
    CHECK(f.pool.getFreeCount()==32 && f.pool.getOutboundTotal()==0);
    auto local=f.packet(); CHECK(local->forwarding_state==0); f.pool.free(local);
}

TEST(mesh_trace_bounds, "UNIT-DISPATCH-020", "TRACE forwards only when the complete next-hop hash lies inside the payload") {
    struct Rng : mesh::RNG { void random(uint8_t *dest, size_t len) override { memset(dest, 0, len); } } rng;
    struct Rtc : mesh::RTCClock {
        uint32_t getCurrentTime() override { return 0; }
        void setCurrentTime(uint32_t) override {}
    } rtc;
    struct Tables : mesh::MeshTables {
        bool wasSeen(const mesh::Packet*) override { return false; }
        void markSeen(const mesh::Packet*) override {}
        void clear(const mesh::Packet*) override {}
    } tables;
    Clock clock; Radio radio; StaticPoolPacketManager pool;
    struct TraceMesh : mesh::Mesh {
        unsigned traces = 0;
        TraceMesh(mesh::Radio& r, mesh::MillisecondClock& c, mesh::RNG& g, mesh::RTCClock& t,
            mesh::PacketManager& p, mesh::MeshTables& m) : mesh::Mesh(r, c, g, t, p, m) {}
        bool allowPacketForward(const mesh::Packet*) override { return true; }
        void onTraceRecv(mesh::Packet*, uint32_t, uint32_t, uint8_t, const uint8_t*, const uint8_t*, uint8_t) override { ++traces; }
        mesh::DispatcherAction recv(mesh::Packet *p) { return onRecvPacket(p); }
    } mesh{radio, clock, rng, rtc, pool, tables};
    memset(mesh.self_id.pub_key, 0x5A, PUB_KEY_SIZE);
    mesh::Packet full{}; full.header = (PAYLOAD_TYPE_TRACE << 2) | ROUTE_TYPE_DIRECT;
    full.payload_len = 9 + 8; full.payload[8] = 3; memset(full.payload + 9, 0x5A, 8);
    CHECK(full.payload_len < sizeof(full.payload));
    mesh::Packet partial = full; partial.payload_len = 9 + 4;
    CHECK(mesh.recv(&partial) == ACTION_RELEASE && mesh.traces == 0 && partial.path_len == 0);
    CHECK(mesh.recv(&full) != ACTION_RELEASE && full.path_len == 1);
}

TEST(pool_stats, "UNIT-DISPATCH-021", "Pool statistics record allocation failures and the low-water mark") {
    Fixture f; f.begin();
    mesh::PoolStats before; f.pool.getPoolStats(before);
    CHECK(before.free_now == 32);
    std::vector<mesh::Packet*> held;
    while (auto *p = f.pool.allocNew()) held.push_back(p);
    CHECK(f.pool.allocNew() == nullptr);
    mesh::PoolStats full; f.pool.getPoolStats(full);
    CHECK(full.free_now == 0 && full.min_free == 0 && full.alloc_fail == before.alloc_fail + 2);
    for (auto *p : held) f.pool.free(p);
    mesh::PoolStats after; f.pool.getPoolStats(after);
    CHECK(after.free_now == 32 && after.min_free == 0 && after.alloc_fail == full.alloc_fail);
}

#include "test.h"
#include <helpers/RequestPolicy.h>
#include <cstring>
#include <vector>

namespace {
struct Client {
	struct { uint8_t pub_key[PUB_KEY_SIZE]; } id{};
	bool admin = false;
	bool isAdmin() const { return admin; }
};
struct Acl {
	std::vector<Client> clients;
	int getNumClients() const { return int(clients.size()); }
	Client* getClientByIdx(int i) { return &clients[i]; }
	void add(uint8_t first, bool admin, uint8_t last = 0) {
		Client c; c.admin = admin; c.id.pub_key[0] = first; c.id.pub_key[PUB_KEY_SIZE - 1] = last; clients.push_back(c);
	}
};
mesh::Packet flood(uint8_t type, uint8_t dest, uint8_t src, unsigned len = 20) {
	mesh::Packet p; memset(p.payload, 0, sizeof(p.payload));
	p.header = ROUTE_TYPE_FLOOD | (type << PH_TYPE_SHIFT); p.payload_len = len;
	p.payload[0] = dest; p.payload[1] = src; return p;
}
}

TEST(request_priority, "UNIT-REQUEST-001", "Forwarding priority needs an admin entry and never comes from a guest or a direct route") {
	Acl acl; acl.add(0x11, false); acl.add(0x22, true);
	CHECK(!request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_TXT_MSG, 0x11, 0x33)));
	CHECK(request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_TXT_MSG, 0x33, 0x22)));
	CHECK(request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_RESPONSE, 0x22, 0x33)));
	for (uint8_t type : {PAYLOAD_TYPE_REQ, PAYLOAD_TYPE_PATH}) CHECK(request_policy::forwardPriority(acl, flood(type, 0x22, 0x01)));
	CHECK(!request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_TXT_MSG, 0x22, 0x01, 19)));
	CHECK(!request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_GRP_TXT, 0x22, 0x22)));
	auto direct = flood(PAYLOAD_TYPE_REQ, 0x22, 0x22); direct.header = ROUTE_TYPE_DIRECT | (PAYLOAD_TYPE_REQ << PH_TYPE_SHIFT);
	CHECK(!request_policy::forwardPriority(acl, direct));
	acl.add(0x11, true);
	CHECK(request_policy::forwardPriority(acl, flood(PAYLOAD_TYPE_TXT_MSG, 0x11, 0x33)));
}

TEST(request_anon_priority, "UNIT-REQUEST-002", "ANON_REQ priority matches the full sender key of an admin, not a one-byte prefix") {
	Acl acl; acl.add(0x44, true, 0x99);
	auto anon = flood(PAYLOAD_TYPE_ANON_REQ, 0x01, 0x44, 51);
	CHECK(!request_policy::forwardPriority(acl, anon));
	anon.payload[PUB_KEY_SIZE] = 0x99;
	CHECK(request_policy::forwardPriority(acl, anon));
	anon.payload_len = 32; CHECK(!request_policy::forwardPriority(acl, anon));
	auto to_admin = flood(PAYLOAD_TYPE_ANON_REQ, 0x44, 0x01, 51);
	CHECK(request_policy::forwardPriority(acl, to_admin));
}

TEST(request_login_replay, "UNIT-REQUEST-003", "Only a replayed login from a known requester skips the reply budget") {
	uint8_t data[8] = {};
	CHECK(request_policy::isLoginRequest(data, 5));
	data[4] = 'p'; CHECK(request_policy::isLoginRequest(data, 5));
	data[4] = 3; CHECK(!request_policy::isLoginRequest(data, 5));
	data[4] = 0; CHECK(!request_policy::isLoginRequest(data, 4));
	uint32_t last = 1000;
	CHECK(request_policy::isReplayedLogin(true, &last, 1000));
	CHECK(request_policy::isReplayedLogin(true, &last, 999));
	CHECK(!request_policy::isReplayedLogin(true, &last, 1001));
	CHECK(!request_policy::isReplayedLogin(true, nullptr, 0));
	CHECK(!request_policy::isReplayedLogin(false, &last, 1));
}

/* SPDX-License-Identifier: MIT */
#pragma once

#include <mesh/Packet.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Repeater request decisions, templated on the access list so host tests can
 * supply a fake one. RepeaterMesh passes its ClientACL. */
namespace request_policy {

// An admin entry whose public key starts with prefix. Guests log in without a
// password, so they never earn forwarding priority.
template<class ACL>
bool isAdminHash(ACL& acl, const uint8_t* prefix, int len) {
  for (int i = 0; i < acl.getNumClients(); i++) {
    auto* c = acl.getClientByIdx(i);
    if (c->isAdmin() && memcmp(prefix, c->id.pub_key, len) == 0) return true;
  }
  return false;
}

// Flood forwarding priority: traffic addressed to or sent by an admin. Packet
// identities are 1-byte hashes (full key for the ANON_REQ sender), so a match is
// a hint, not proof; the filter lets priority skip only hop, hash and path rules.
template<class ACL>
bool forwardPriority(ACL& acl, const mesh::Packet& p) {
  if (!p.isRouteFlood()) return false;
  uint8_t type = p.getPayloadType();
  if ((type == PAYLOAD_TYPE_REQ || type == PAYLOAD_TYPE_RESPONSE || type == PAYLOAD_TYPE_TXT_MSG ||
       type == PAYLOAD_TYPE_PATH) && p.payload_len >= 2 + CIPHER_MAC_SIZE + CIPHER_BLOCK_SIZE)
    return isAdminHash(acl, p.payload, 1) || isAdminHash(acl, p.payload + 1, 1);
  if (type == PAYLOAD_TYPE_ANON_REQ && p.payload_len >= 33)
    return isAdminHash(acl, p.payload, 1) || isAdminHash(acl, p.payload + 1, PUB_KEY_SIZE);
  return false;
}

// Decrypted ANON_REQ data: timestamp, then a password (login) or a request type below ' '.
inline bool isLoginRequest(const uint8_t* data, size_t len) {
  return len >= 5 && (data[4] == 0 || data[4] >= ' ');
}

// A login the login handler will reject as a replay; it must not spend the
// requester's reply budget. last_timestamp is null for an unknown requester.
inline bool isReplayedLogin(bool login, const uint32_t* last_timestamp, uint32_t timestamp) {
  return login && last_timestamp && timestamp <= *last_timestamp;
}

}  // namespace request_policy

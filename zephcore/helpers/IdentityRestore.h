/* SPDX-License-Identifier: MIT */
#pragma once
#include <mesh/Identity.h>
#include <mesh/Utils.h>
#include <stdio.h>
#include <string.h>

inline bool exportPrivateKeyCommand(const char *command, const mesh::LocalIdentity &identity,
	char *reply, size_t size)
{
	if (strcmp(command, "get prv.key") && strcmp(command, "get priv.key")) return false;
	if (size < PRV_KEY_SIZE * 2 + 1) {
		snprintf(reply, size, "Error, reply buffer too small");
		return true;
	}
	uint8_t key[PRV_KEY_SIZE];
	identity.writeTo(key, sizeof(key));
	mesh::Utils::toHex(reply, key, sizeof(key));
	mesh::Utils::secureZeroize(key, sizeof(key));
	return true;
}

template<class Save>
bool restorePrivateKeyCommand(const char *command, char *reply, size_t size, Save save)
{
	if (strncmp(command, "set prv.key ", 12)) return false;
	const char *hex = command + 12;
	bool valid = strlen(hex) == PRV_KEY_SIZE * 2;
	for (const char *p = hex; valid && *p; ++p)
		valid = (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F');
	uint8_t key[PRV_KEY_SIZE] = {};
	if (!valid || !mesh::Utils::fromHex(key, sizeof(key), hex) || !mesh::LocalIdentity::validatePrivateKey(key)) {
		mesh::Utils::secureZeroize(key, sizeof(key));
		snprintf(reply, size, "Error, bad key");
		return true;
	}
	mesh::LocalIdentity identity;
	identity.readFrom(key, sizeof(key));
	mesh::Utils::secureZeroize(key, sizeof(key));
	if (save(identity)) {
		char public_key[PUB_KEY_SIZE * 2 + 1];
		mesh::Utils::toHex(public_key, identity.pub_key, PUB_KEY_SIZE);
		snprintf(reply, size, "OK, reboot to apply! New pubkey: %s", public_key);
	} else snprintf(reply, size, "Error, could not save key");
	mesh::Utils::secureZeroize(&identity, sizeof(identity));
	return true;
}

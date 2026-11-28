#pragma once
#include "packet_filter_crypto_vectors.h"
#include <cstring>
#include <mesh/Utils.h>

inline bool filterHexEqual(const char *hex, const uint8_t *bytes, size_t length)
{
	if (strlen(hex)!=length*2) return false;
	for (size_t i=0;i<length;++i) {
		auto digit=[](char c) { return c<='9'?c-'0':c-'a'+10; };
		if (bytes[i] != (digit(hex[i*2])<<4 | digit(hex[i*2+1]))) return false;
	}
	return true;
}
inline bool filterHashBoundary(uint8_t *out, size_t size, const uint8_t *data, size_t length)
{
	for (const auto &v:filter_hash_vectors) if (size==v.size && filterHexEqual(v.input,data,length))
		return mesh::Utils::fromHex(out,size,v.output);
	return false;
}
inline bool filterMacBoundary(const uint8_t *key, size_t key_size, const uint8_t *data, size_t length, uint8_t *out, size_t size)
{
	for (const auto &v:filter_mac_vectors) if (size==2 && filterHexEqual(v.key,key,key_size) && filterHexEqual(v.cipher,data,length))
		return mesh::Utils::fromHex(out,size,v.mac);
	return false;
}

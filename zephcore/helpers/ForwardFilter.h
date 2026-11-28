/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdint.h>

/* SaveMeshcore forwarding switches. Stored outside PacketFilterPrefs so builds
 * without the filter engine keep the saved choices; enforced by PacketFilter. */
struct ForwardFilters {
	uint8_t one_byte;
	uint8_t data;
	uint8_t public_channel;
};

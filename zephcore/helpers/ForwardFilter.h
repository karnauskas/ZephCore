/* SPDX-License-Identifier: MIT */
#pragma once

#include <stdint.h>

/* SaveMeshcore forwarding switches and the #wardriving policy. Stored outside
 * PacketFilterPrefs so builds without the filter engine keep the saved choices;
 * enforced by PacketFilter. */
struct ForwardFilters {
	uint8_t one_byte;
	uint8_t data;
	uint8_t public_channel;
	uint8_t wardriving;  // #wardriving floods: 0 allow, 1 block unscoped, 2 block all
};

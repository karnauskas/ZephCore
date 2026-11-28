/* SPDX-License-Identifier: MIT */
#pragma once
#include <stdint.h>
#include <stddef.h>

struct RxPowerSavingPrefs {
	uint32_t rx_us;
	uint32_t sleep_us;
	uint8_t level;
	uint8_t preamble;
};
struct RxPowerSavingTiming { uint32_t rx_us, sleep_us; };

/* Level 0 with zero periods preserves the original automatic rxduty policy. */
bool rxPowerSavingTiming(const RxPowerSavingPrefs &prefs, uint8_t sf, uint32_t bw_hz,
	uint16_t preamble, uint16_t detect, uint32_t wake_us, uint8_t margin_pct,
	RxPowerSavingTiming &timing);
/* Noise-floor and CAD probe interval: 4x the configured one, at least 60 s, while
 * RX duty cycling is armed, so periodic sampling does not keep a sleeping radio awake. */
inline uint32_t rxPowerSavingMeasureIntervalMs(uint32_t base_ms, bool duty_cycling)
{
	if (!duty_cycling) return base_ms;
	uint64_t ms = (uint64_t)base_ms * 4;
	if (ms < 60000) ms = 60000;
	return ms > UINT32_MAX ? UINT32_MAX : (uint32_t)ms;
}
/* 0: unrelated, 1: query/error, 2: valid setting. No mutation on errors. */
int rxPowerSavingCommand(const char *command, uint8_t &enabled, RxPowerSavingPrefs &prefs,
	char *reply, size_t size);

#include "test.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
constexpr size_t CLI_REPLY_SIZE = 256;
struct Board {
	float multiplier = 1100.0f;
	unsigned reads = 0;
	float getAdcMultiplier() { return multiplier; }
	uint16_t getBattMilliVolts() { ++reads; return 4100; }
	bool setAdcMultiplier(float value) { multiplier = value ? value : 1100.0f; return true; }
};
struct Prefs { float adc_multiplier = 0; };
struct { uint16_t ocv_mv[1] = {4200}; } battery_curve_default;
struct Callbacks {
	float getContentionEstimate() { return 2; }
	float getFloodDelayFactor() { return 1.5f; }
	unsigned getLbtWindowSlots() { return 10; }
};
struct Harness {
	struct Regions {
		const char *tree = "* F\n EU F\n";
		int count = 1;
		void exportTo(char *out, int size) { snprintf(out, size, "%s", tree); }
		int getCount() { return count; }
	} region_map;
	Regions *_region_map = &region_map;
	uint32_t sender_timestamp = 0;
	int cap = 160;
	Board board;
	Board *_board = &board;
	Prefs prefs, defaults;
	Prefs *_prefs = &prefs;
	Callbacks callbacks;
	Callbacks *_callbacks = &callbacks;
	unsigned saves = 0;
	Prefs *cliDefaults() { return &defaults; }
	void savePrefs() { ++saves; }
	void adc(const char *, char *);
	void status(const char *, char *);
	void setAdc(const char *, char *);
	void rxDelay(const char *, char *);
	void txDelay(const char *, char *);
	void directDelay(const char *, char *);
	void regions(const char *, char *);
};
#include "configurator_cli.inc"
}

TEST(configurator_adc, "UNIT-CONFIGUI-001", "Configurator ADC values round trip as numbers while diagnostics remain separate") {
	Harness h;
	char reply[CLI_REPLY_SIZE], command[CLI_REPLY_SIZE];
	for (float value : {100.0f, 1100.125f, 30000.0f}) {
		h.board.multiplier = value;
		h.adc("adc.multiplier", reply);
		CHECK(!strncmp(reply, "> ", 2));
		char *end;
		CHECK(std::fabs(strtof(reply+2, &end)-value) < 0.001f);
		CHECK(*end == 0);
		snprintf(command, sizeof(command), "adc.multiplier %s", reply+2);
		h.board.multiplier = 100;
		h.setAdc(command, reply);
		CHECK(!strncmp(reply, "OK", 2));
		CHECK(h.board.multiplier == value && h.prefs.adc_multiplier == value);
	}
	CHECK(h.saves == 3 && h.board.reads == 0);
	h.status("adc.status", reply);
	CHECK(strstr(reply, "4100 mV") && h.board.reads == 1);
	h.board.multiplier = 0;
	h.adc("adc.multiplier", reply);
	CHECK(!strcmp(reply, "Error: unsupported by this board"));
}

TEST(configurator_removed, "UNIT-CONFIGUI-002", "Configurator omits adaptive delay diagnostics instead of exporting strings as settings") {
	Harness h;
	char reply[CLI_REPLY_SIZE];
	for (auto getter : {&Harness::rxDelay, &Harness::txDelay, &Harness::directDelay}) {
		(h.*getter)("", reply);
		CHECK(!strncmp(reply, "Removed - ", 10));
		CHECK(strstr(reply, "adaptive"));
		CHECK(strncmp(reply, "> ", 2) != 0);
	}
	CHECK(h.saves == 0);
}

TEST(configurator_regions, "UNIT-CONFIGUI-003", "Configurator rejects incomplete region trees without changing remote whole-line replies") {
	Harness h;
	char reply[CLI_REPLY_SIZE];
	h.regions("", reply);
	CHECK(!strcmp(reply, "* F\n EU F\n"));
	h.region_map.count = 2;
	h.regions("", reply);
	CHECK(!strncmp(reply, "Err - ??", 8));
	h.sender_timestamp = 123;
	h.regions("", reply);
	CHECK(!strcmp(reply, "* F\n EU F\n"));
	h.sender_timestamp = 0;
	h.region_map.count = 0;
	h.region_map.tree = "*^ F\n";
	h.regions("", reply);
	CHECK(!strcmp(reply, "*^ F\n"));
}

#include "test.h"
#include <helpers/CliHelp.h>
#include <cstring>
#include <cstdio>

namespace {
bool contains(CliHelp::Context context, const char *text)
{
	for (size_t i = 0; const char *line = CliHelp::line(context, i); ++i)
		if (strstr(line, text)) return true;
	return false;
}
}

TEST(cli_help_roles, "UNIT-CLIHELP-001", "Help selects role commands features and local access without leaking other roles")
{
	using namespace CliHelp;
	Context companion{Companion, 0, true}, repeater{Repeater, 0, true};
	Context room{Room, 0, true}, observer{Observer, 0, true};
	for (auto c : {companion, repeater, room, observer}) {
		CHECK(!contains(c, "filter -"));
		CHECK(!contains(c, "filter 1byte"));
		CHECK(!contains(c, "filter data"));
		CHECK(!contains(c, "filter public"));
		c.features = Filtering;
		bool forwarder = c.role == Companion || c.role == Repeater;
		CHECK(contains(c, "filter 1byte") == forwarder);
		CHECK(contains(c, "filter data") == forwarder);
		CHECK(contains(c, "filter public") == forwarder);
		CHECK(contains(c, "filter status") == forwarder);
	}
	for (auto c : {companion, repeater, room, observer}) {
		CHECK(contains(c, "help / .help / ?"));
		CHECK(contains(c, "get|set name"));
		CHECK(contains(c, "radio.rxps"));
		CHECK(!contains(c, "NTP")); // Build setting, not a CLI command.
	}
	for (auto c : {companion, repeater, room}) {
		CHECK(!contains(c, "gps - GPS status"));
		CHECK(!contains(c, "get|set gps duty"));
		CHECK(!contains(c, "gps advert"));
		c.features = Gps;
		CHECK(contains(c, "gps - GPS status"));
		CHECK(contains(c, "get|set gps duty"));
		CHECK(contains(c, "gps advert"));
	}
	CHECK(contains(companion, "v.contact"));
	CHECK(!contains(companion, "setperm"));
	CHECK(!contains(companion, "region def"));
	CHECK(!contains(companion, "mqttN"));
	CHECK(!contains(companion, "wifi.enabled"));
	CHECK(!contains(companion, "get mem -"));
	companion.features = Memory | PowerDiag | WakeStats;
	CHECK(contains(companion, "get mem -"));
	CHECK(contains(companion, "get pwr -"));
	CHECK(contains(companion, "get loop.wakes"));
	companion.features = Wifi | AutoShutdown;
	CHECK(contains(companion, "wifi.enabled"));
	CHECK(contains(companion, "autoshutdown"));
	CHECK(!contains(repeater, "wardriving"));
	repeater.features = Filtering;
	CHECK(contains(repeater, "filter wardriving"));
	repeater.features = 0;
	CHECK(contains(repeater, "setperm"));
	CHECK(!contains(repeater, "room.post"));
	CHECK(!contains(repeater, "uplink.enable"));
	CHECK(!contains(repeater, "get|set wifi.ssid"));
	repeater.features = Uplink;
	CHECK(contains(repeater, "uplink.enable"));
	CHECK(contains(repeater, "get|set wifi.ssid / uplink.wifi.ssid"));
	CHECK(contains(repeater, "set wifi.psk / uplink.wifi.psk"));
	CHECK(contains(repeater, "get mqtt.presets"));
	CHECK(contains(repeater, "get|set mqttN.preset"));
	CHECK(contains(room, "room.post"));
	CHECK(contains(room, "allow.read.only"));
	CHECK(!contains(room, "wardriving"));
	CHECK(!contains(room, "spingbot"));
	CHECK(contains(observer, "get version"));
	CHECK(contains(observer, "mqttN.filter"));
	CHECK(!contains(observer, "set tx"));
	CHECK(!contains(observer, "region"));
	CHECK(!contains(observer, "antenna"));
	CHECK(contains(repeater, "get acl"));
	repeater.local = false;
	CHECK(!contains(repeater, "get|set mqttN.preset"));
	CHECK(!contains(repeater, "get acl"));
	CHECK(!contains(repeater, "get prv.key"));
	CHECK(!contains(repeater, "erase - Erase settings"));
	CHECK(contains(repeater, "setperm"));
}

TEST(cli_help_pages, "UNIT-CLIHELP-002", "Help pagination covers every selected command within reply bounds and rejects malformed indexes")
{
	using namespace CliHelp;
	for (uint8_t role : {Companion, Repeater, Room, Observer}) {
		for (size_t capacity : {size_t(140), size_t(253), size_t(256)}) {
			Context c{role, Wifi | Uplink | AutoShutdown | Memory | PowerDiag | WakeStats | Filtering, true};
			size_t index = 0;
			char request[32] = "help", storage[258];
			for (unsigned page = 0; ; ++page) {
				CHECK(page < 250);
				memset(storage, '#', sizeof(storage));
				char *out = storage + 1;
				CHECK(command(request, c, out, capacity));
				CHECK(storage[0] == '#' && storage[capacity + 1] == '#');
				CHECK(strlen(out) < capacity);
				char *next = strstr(out, "\r\nNext: help ");
				if (next) *next = 0;
				char *text = out;
				while (*text) {
					char *end = strstr(text, "\r\n");
					if (end) *end = 0;
					CHECK(line(c, index) && !strcmp(text, line(c, index)));
					++index;
					if (!end) break;
					text = end + 2;
				}
				if (!next) break;
				unsigned cursor;
				CHECK(sscanf(next + 2, "Next: help %u", &cursor) == 1);
				CHECK(cursor == index);
				snprintf(request, sizeof(request), "help %u", cursor);
			}
			CHECK(line(c, index) == nullptr);
		}
	}
	Context c{Observer, 0, true};
	char out[256], alias[256];
	CHECK(command("help", c, out, sizeof(out)));
	CHECK(command("?", c, alias, sizeof(alias)) && !strcmp(out, alias));
	CHECK(command(".help", c, alias, sizeof(alias)) && !strcmp(out, alias));
	CHECK(command("help 1", c, out, sizeof(out)));
	CHECK(command(".help 1", c, alias, sizeof(alias)) && !strcmp(out, alias));
	CHECK(isBareCommand(".help"));
	CHECK(!isBareCommand(".help 1"));
	CHECK(!command(".helpful", c, out, sizeof(out)));
	CHECK(command(".help -1", c, out, sizeof(out)) && strstr(out, "Error:"));
	for (const char *input : {"help -1", "help 1x", "help 9999999999999999999999999999"}) {
		CHECK(command(input, c, out, sizeof(out)) && strstr(out, "Error:"));
	}
	CHECK(!command("helpful", c, out, sizeof(out)));
	CHECK(!command("?name", c, out, sizeof(out)));
	CHECK(command("help 999", c, out, sizeof(out)) && !strcmp(out, "End of help"));
	for (size_t size = 0; size < 100; ++size) {
		memset(out, '#', sizeof(out));
		CHECK(command("help", c, out + 1, size));
		CHECK(out[0] == '#' && out[size + 1] == '#');
		if (size) CHECK(memchr(out + 1, 0, size));
	}
}

TEST(cli_help_stream, "UNIT-CLIHELP-003", "Full USB help resumes after partial writes without losing bytes and can cancel or restart")
{
	using namespace CliHelp;
	Context c{Companion, Wifi | AutoShutdown | Memory, true};
	std::string expected;
	for (size_t i = 0; const char *text = line(c, i); ++i) expected += std::string(text) + "\r\n";
	CHECK(expected.size() > 2048);
	for (size_t chunk : {size_t(1), size_t(17), size_t(2048)}) {
		Stream stream;
		std::string output;
		size_t remaining = 0;
		auto write = [&](const char *text, size_t length) {
			size_t accepted = length < remaining ? length : remaining;
			output.append(text, accepted);
			remaining -= accepted;
			return accepted;
		};
		stream.start();
		stream.pump(c, write);
		CHECK(stream.active() && output.empty());
		for (unsigned event = 0; stream.active(); ++event) {
			CHECK(event <= expected.size());
			remaining = chunk;
			stream.pump(c, write);
		}
		CHECK(output == expected);
		stream.start();
		remaining = 5;
		stream.pump(c, write);
		CHECK(stream.active());
		stream.stop();
		CHECK(!stream.active());
		size_t stopped = output.size();
		remaining = 100;
		stream.pump(c, write);
		CHECK(output.size() == stopped);
		output.clear();
		stream.start();
		remaining = expected.size();
		stream.pump(c, write);
		CHECK(!stream.active() && output == expected);
	}
}

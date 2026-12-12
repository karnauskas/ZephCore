/* SPDX-License-Identifier: MIT */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace CliHelp {
enum Role : uint8_t { Companion = 1, Repeater = 2, Room = 4, Observer = 8 };
enum Feature : uint8_t { Wifi = 1, Uplink = 2, AutoShutdown = 4, Memory = 8, PowerDiag = 16, WakeStats = 32, Filtering = 64, Gps = 128 };
struct Context { uint8_t role, features; bool local; };

inline Context context(bool local = true)
{
	Context c{Companion, 0, local};
#if defined(CONFIG_ZEPHCORE_ROLE_OBSERVER)
	c.role = Observer;
#elif defined(CONFIG_ZEPHCORE_ROLE_REPEATER)
	c.role = Repeater;
#elif defined(CONFIG_ZEPHCORE_ROLE_ROOM_SERVER)
	c.role = Room;
#endif
#if defined(CONFIG_ZEPHCORE_COMPANION_WIFI)
	c.features |= Wifi;
#endif
#if defined(CONFIG_ZEPHCORE_REPEATER_UPLINK) && defined(CONFIG_MQTT_LIB)
	c.features |= Uplink;
#endif
#if defined(CONFIG_ZEPHCORE_AUTO_SHUTDOWN_MILLIVOLTS) && CONFIG_ZEPHCORE_AUTO_SHUTDOWN_MILLIVOLTS > 0
	c.features |= AutoShutdown;
#endif
#if defined(CONFIG_ZEPHCORE_MEM_STATS)
	c.features |= Memory;
#endif
#if defined(CONFIG_ZEPHCORE_POWER_DIAG)
	c.features |= PowerDiag;
#endif
#if defined(CONFIG_ZEPHCORE_LOOP_WAKE_STATS)
	c.features |= WakeStats;
#endif
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	c.features |= Filtering;
#endif
#if defined(CONFIG_ZEPHCORE_HAS_GPS)
	c.features |= Gps;
#endif
	return c;
}

const char *line(Context context, size_t index);
bool isBareCommand(const char *command);
bool command(const char *command, Context context, char *reply, size_t size);

class Stream {
	size_t _index = 0, _offset = 0;
	bool _active = false, _newline = false;
public:
	void start() { _index = _offset = 0; _active = true; _newline = false; }
	void stop() { _active = false; }
	bool active() const { return _active; }

	/* Resume on TX drained; the writer returns the number of bytes queued. */
	template<class Write>
	void pump(Context context, Write write)
	{
		while (_active) {
			const char *text = _newline ? "\r\n" : line(context, _index);
			if (!text) { stop(); return; }
			size_t length = strlen(text);
			_offset += write(text + _offset, length - _offset);
			if (_offset < length) return;
			_offset = 0;
			if (_newline) ++_index;
			_newline = !_newline;
		}
	}
};
}

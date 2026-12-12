/* SPDX-License-Identifier: MIT */
#include "CliHelp.h"
#include <stdio.h>
#include <string.h>

namespace CliHelp {
namespace {
constexpr uint8_t Common = Companion | Repeater | Room;
constexpr uint8_t All = Common | Observer;
constexpr uint8_t Servers = Repeater | Room;
constexpr uint8_t Forwarders = Companion | Repeater;
struct Entry { uint8_t roles, feature; bool local; const char *text; };
const Entry entries[] = {
	{All, 0, false, "help / .help / ? [start] - List commands; continue at the returned index"},
	{All, 0, false, "reboot - Restart the device"},
	{All, 0, true, "erase - Erase settings and restart"},
	{All, 0, false, "get role - Device role"},
	{All, 0, false, "get public.key - Public identity key"},
	{All, 0, false, "get|set name <text> - Node name"},
	{All, 0, false, "get|set lat <degrees> - Latitude"},
	{All, 0, false, "get|set lon <degrees> - Longitude"},
	{All, 0, false, "get|set meshtimesync <on|off> - Mesh clock consensus"},
	{All, 0, false, "get immune / immune.status - Radio observations"},
	{All, 0, false, "get winter / winter.status - Battery observations"},
	{All, 0, false, "get|set winter.auto <on|off|default> - Winter observation flag"},
	{All, 0, false, "winter reset - Clear battery observation history"},
	{All, 0, false, "get|set power.budget <on|off|default> - Adaptive power budget"},
	{All, 0, false, "get radio.rxps - RX power saving status"},
	{All, 0, false, "set radio.rxps <off|on|conservative|balanced|max> - RX saving mode"},
	{All, 0, false, "set immune <on|off|default> - Radio observation flag"},
	{All, 0, false, "set winter <on|off|default> - Battery observation flag"},
	{Common, 0, false, "ver - Firmware version, Git revision and build date"},
	{Common, 0, false, "board - Board name"},
	{Common, 0, false, "power - Power source and battery voltage"},
	{Common, 0, false, "poweroff / shutdown - Power off the device"},
	{Common, 0, false, "start dfu - Enter the board's firmware download mode"},
	{Common, 0, false, "start ota / stop ota - Start or stop supported OTA updates"},
	{Common, 0, false, "clkreboot - Reset clock to reference time and reboot"},
	{Common, 0, false, "clock - Current UTC time"},
	{Common, 0, false, "clock sync - Advance clock to sender timestamp"},
	{Common, 0, false, "time <unix> - Advance clock to Unix timestamp"},
	{Common, 0, false, "advert / advert.zerohop - Send an advertisement"},
	{Common, 0, false, "neighbors - List observed neighbours"},
	{Common, 0, false, "neighbor.remove <key> - Remove a neighbour"},
	{Common, 0, false, "password <text> - Set admin password"},
	{Common, 0, false, "clear stats - Reset packet and radio counters"},
	{Common, 0, false, "sensor list - List sensors"},
	{Common, 0, false, "sensor get <key> - Read a sensor setting"},
	{Common, 0, false, "sensor set <key> <value> - Change a sensor setting"},
	{Common, Gps, false, "gps - GPS status"},
	{Common, Gps, false, "gps on / gps off - Enable or disable GPS"},
	{Common, Gps, false, "gps sync - Sync time from GPS"},
	{Common, Gps, false, "gps diag - GPS diagnostics"},
	{Common, Gps, false, "gps setloc - Save current GPS position"},
	{Common, Gps, false, "gps advert <none|share|prefs> - Advertisement location policy"},
	{Common, 0, false, "powersaving [on|off] - Power saving policy"},
	{Common, 0, false, "log start / log stop / log erase - Control packet log"},
	{Common, 0, false, "get radio - Frequency, bandwidth, spreading and coding factors"},
	{Common, 0, false, "set radio <freq>,<bw>,<sf>,<cr> - Set radio parameters"},
	{Common, 0, false, "tempradio <freq>,<bw>,<sf>,<cr>,<minutes> - Temporary radio parameters"},
	{Common, 0, true, "log - Read packet log"},
	{Common, 0, true, "stats-packets - Packet counters"},
	{Common, 0, true, "stats-radio - Radio counters"},
	{Common, 0, true, "stats-core - Core counters"},
	{Common, 0, true, "stats-pool - Packet pool free slots, low-water mark, allocation failures"},
	{Common, 0, true, "get prv.key - Export expanded private key"},
	{Common, 0, true, "set freq <MHz> - Set frequency"},
	{Common, 0, false, "get|set dutycycle <percent> - TX airtime limit"},
	{Common, 0, false, "get|set af <factor> - Airtime contention factor"},
	{Common, 0, false, "get|set int.thresh <value> - Interference threshold"},
	{Common, 0, false, "get|set agc.reset.interval <seconds> - AGC reset interval"},
	{Common, 0, false, "get|set multi.acks <0|1> - Multiple acknowledgements"},
	{Common, 0, false, "get|set radio.fem.rxgain <dB> - External FEM receive gain"},
	{Common, 0, false, "get|set radio.rxgain <0|1> - Radio receive gain boost"},
	{Common, 0, false, "get|set rxdelay <factor> - Legacy RX delay; now adaptive"},
	{Common, 0, false, "get|set txdelay <factor> - Legacy flood delay; now adaptive"},
	{Common, 0, false, "get|set direct.txdelay <factor> - Legacy direct delay; now adaptive"},
	{Common, 0, false, "get|set path.hash.mode <0|1|2> - Path hash mode (0 uses 1)"},
	{Common, 0, false, "get|set tx <dBm> - Transmit power"},
	{Common, 0, false, "get|set leds <on|off> - Master LED switch"},
	{Common, 0, false, "get|set leds.radio <mode> - Radio LED mode"},
	{Common, 0, false, "get|set leds.hb <mode> - Heartbeat LED mode"},
	{Common, 0, false, "get|set leds.brightness <percent> - LED brightness"},
	{Common, 0, false, "get|set flood.advert.interval <hours> - Flood advertisement interval"},
	{Common, 0, false, "get|set advert.interval <minutes> - Local advert interval"},
	{Common, 0, false, "get|set guest.password <text> - Guest password"},
	{Common, 0, false, "get|set repeat <on|off> - Repeating policy"},
	{Common, 0, false, "get|set flood.max <hops> - Flood hop limit"},
	{Common, 0, false, "get|set flood.max.advert <hops> - Advertisement hop limit"},
	{Common, 0, false, "get|set flood.max.unscoped <hops> - Unscoped flood hop limit"},
	{Common, 0, false, "get|set backoff.multiplier <factor> - Contention backoff"},
	{Common, 0, false, "get|set owner.info <text> - Owner information"},
	{Common, 0, false, "get|set loop.detect <mode> - Loop detection policy"},
	{Common, 0, false, "get|set adc.multiplier <factor> - Battery ADC calibration"},
	{Common, 0, false, "get adc.status - ADC voltage and calibration diagnostics"},
	{Common, 0, false, "get|set rxduty <on|off> - Legacy RX duty cycling"},
	{Common, 0, false, "get|set display.rotate <0..3> - Display orientation"},
	{Common, 0, false, "get|set input.rotate <0..3> - Input orientation"},
	{Common, 0, false, "get|set tz.offset <hours> - Display timezone"},
	{Common, Gps, false, "get|set gps <0|1> - GPS enable setting"},
	{Common, Gps, false, "get|set gps diag <0|1> - GPS diagnostic output"},
	{Common, Gps, false, "get|set gps standby <value> - GPS standby policy"},
	{Common, Gps, false, "get|set gps duty <value> - GPS acquisition schedule"},
	{Common, 0, false, "get|set probe.interval <seconds> - Probe interval"},
	{Common, 0, false, "get|set cad.auto <on|off> - Automatic CAD calibration"},
	{Common, 0, false, "get|set cad.offset <value> - CAD threshold offset"},
	{Common, 0, false, "get|set cad.busycap <percent> - CAD busy limit"},
	{Common, 0, false, "get|set extra.sf <list> - Additional spreading factors"},
	{Common, 0, false, "get freq - Radio frequency"},
	{Common, 0, false, "get freqerr - Received carrier frequency error"},
	{Common, 0, false, "get pm - Light sleep diagnostics"},
	{Common, 0, false, "get pwrmgt.support - Power management capabilities"},
	{Common, 0, false, "get pwrmgt.source - Power source"},
	{Common, 0, false, "get pwrmgt.bootreason - Last boot reason"},
	{Common, 0, false, "get pwrmgt.bootmv - Boot battery voltage"},
	{Common, 0, false, "get sensors [<start>] - Read detected sensors"},
	{Common, 0, false, "get bootloader.ver - Bootloader version"},
	{Common, Memory, false, "get mem - Memory diagnostics"},
	{Common, PowerDiag, false, "get pwr - Power diagnostics"},
	{Common, WakeStats, false, "get loop.wakes - Main loop wake counters"},
	{Common, 0, false, "get dc.restarts - Duty-cycle restart counters"},
	{Common, 0, false, "get cad / cad.stats - CAD calibration and counters"},
	{Common, 0, false, "set cad.reset - Reset CAD counters"},
	{Common, 0, false, "set adc.multiplier target <mV> - Calibrate against measured voltage"},
	{Common, 0, false, "set adc.multiplier full - Calibrate at full battery voltage"},
	{Common, 0, false, "set prv.key <128 hex> - Restore identity; reboot to apply"},
	{Companion | Room, 0, false, "get|set buzzer <mode> - Buzzer and vibration policy"},
	{Servers, 0, false, "get|set advert.adaptive <on|off|default> - Adaptive periodic adverts"},
	{Servers, 0, false, "setperm <key> <permissions> - Change client permissions"},
	{Servers, 0, false, "region - List regions"},
	{Servers, 0, false, "region def <definitions> - Define regions"},
	{Servers, 0, false, "region load / region save - Import or save regions"},
	{Servers, 0, false, "region allowf <name> / region denyf <name> - Flood region policy"},
	{Servers, 0, false, "region get <name> - Read region"},
	{Servers, 0, false, "region home [name] - Read or set home region"},
	{Servers, 0, false, "region default [name] - Read or set default region"},
	{Servers, 0, false, "region put <definition> - Add or update region"},
	{Servers, 0, false, "region remove <name> - Remove region"},
	{Servers, 0, false, "region list <allowed|denied> - List region policies"},
	{Servers, 0, true, "get acl - List client access permissions"},
	{Repeater, 0, false, "discover.neighbors - Discover direct neighbours"},
	{Repeater, 0, false, "get|set repeat.all <on|off> - Repeat all scopes"},
	{Room, 0, false, "room.post <text> - Post a room message"},
	{Room, 0, false, "get|set allow.read.only <on|off> - Read-only guest access"},
	{Forwarders, 0, false, "get|set antenna.stats <on|off> - Collect antenna statistics"},
	{Forwarders, 0, false, "antenna [index] - Reception and peer signal statistics"},
	{Forwarders, 0, false, "antenna link <index> / links - Relayed-flood link quality per neighbour"},
	{Forwarders, 0, false, "antenna reset - Reset antenna statistics"},
	{Forwarders, 0, false, "antenna probe - Probe direct neighbours"},
	{Forwarders, 0, false, "get|set pingbot <on|off> - Channel ping replies"},
	{Forwarders, 0, false, "get|set pingbot.nick <@name|off> - Target !ping/!sping by nickname"},
	{Forwarders, 0, false, "get|set spingbot <on|off> - Reply along the received ping path"},
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	{Forwarders, Filtering, false, "filter / filter status - Master, switches, active rules, drops"},
	{Forwarders, Filtering, false, "filter capacity - Source/flow/reply and advert table capacity"},
	{Forwarders, Filtering, false, "filter help / types - Filter subcommands or packet types"},
	{Forwarders, Filtering, false, "filter on / off - Master switch for every filter rule (default on)"},
	{Forwarders, Filtering, false, "filter reset - Reset every filter setting to defaults"},
	{Forwarders, Filtering, false, "filter dryrun [on|off] - Count drops of every rule without enforcing"},
	{Forwarders, Filtering, false, "filter hops [type max] - Per-type flood hop ceilings (0 off)"},
	{Forwarders, Filtering, false, "filter rate [type limit secs [soft]] - Independent source/pair budgets"},
	{Forwarders, Filtering, false, "filter cap [type limit secs] - Emergency total per type (0 off)"},
	{Forwarders, Filtering, false, "filter channel list / add / remove <name> - Block readable group text"},
	{Forwarders, Filtering, false, "filter watch list / add / remove <#name> - Read channels for rules"},
	{Forwarders, Filtering, false, "filter hash [1..3] - Minimum flood path hash width"},
	{Forwarders, Filtering, false, "filter malformed [on|off] - Validate Public group text"},
	{Forwarders, Filtering, false, "filter advert [hours|clear] - Per-origin advert window or cache clear"},
	{Forwarders, Filtering, false, "filter path list / add / remove <hex> - Block aligned path prefixes"},
	{Forwarders, Filtering, false, "filter sender list / add / remove <name> [secs] [prob] - Sender rules"},
	{Forwarders, Filtering, false, "filter text list / add / remove <pattern> [secs] [prob] - Text rules"},
	{Forwarders, Filtering, false, "filter age [minutes|off] - Past/future message age limit"},
	{Forwarders, Filtering, false, "filter flow [on|off] - Group-text flow scoring"},
	{Forwarders, Filtering, false, "filter flow <threshold> <interval_s> <decay_s> - Scoring parameters"},
	{Forwarders, Filtering, false, "filter reply [limit secs] - Local replies per requester/class"},
	{Forwarders, Filtering, false, "filter cancel [on|off] - Cancel pending duplicate flood forwards"},
	{Forwarders, Filtering, false, "filter count - Hop and rate drop totals by packet type"},
	{Forwarders, Filtering, false, "filter stats [topic] - Filter rule, source and airtime diagnostics"},
	{Forwarders, Filtering, false, "filter wardriving [allow|scoped|block] - #wardriving floods (alias get|set wardriving)"},
	{Forwarders, Filtering, false, "filter 1byte [on|off] - Filter one-byte paths"},
	{Forwarders, Filtering, false, "filter data [on|off] - Filter data packets"},
	{Forwarders, Filtering, false, "filter public [on|off] - Filter public channel packets"},
#endif
	{Companion, 0, true, "get|set v.contact <on|off> - Virtual contact"},
	{Companion, 0, true, "get|set v.batteryalert <mV|0|default> - Battery alert threshold"},
	{Companion, 0, true, "privacy [status] - Location privacy status"},
	{Companion, 0, true, "privacy off - Clear privacy settings"},
	{Companion, 0, true, "privacy zone list - List privacy zones"},
	{Companion, 0, true, "privacy zone add <name> <lat> <lon> <radius> - Add privacy zone"},
	{Companion, 0, true, "privacy zone delete <name> - Remove privacy zone"},
	{Companion, 0, true, "privacy gps fuzz <meters> - Random location displacement"},
	{Companion, 0, true, "privacy gps precision <meters> - Location precision"},
	{Companion, 0, true, "privacy gps movement <meters> - Minimum movement before publication"},
	{Companion, 0, true, "privacy gps delay <seconds> - Delay location publication"},
	{Companion, 0, true, "privacy gps schedule <start> <end> - Daily privacy schedule"},
	{Companion, 0, true, "privacy gps schedule off - Disable privacy schedule"},
	{Companion, AutoShutdown, false, "get|set autoshutdown <mV|0> - Low battery shutdown threshold"},
	{Companion, Wifi, false, "get|set wifi.enabled <0|1> - WiFi companion enable"},
	{Companion, Wifi, false, "get|set wifi.ssid <name> - WiFi network"},
	{Companion, Wifi, false, "get|set wifi.pwd <password> - WiFi password"},
	{Companion, Wifi, false, "set wifi.clear - Clear WiFi network and password"},
	{Companion, Wifi, false, "get wifi.status - WiFi connection status"},
	{Companion, Wifi, false, "get wifi.ip - WiFi IPv4 address"},
	{Companion, 0, true, "privacy zone <name> action suppress / apply all - Zone policy"},
	{All, 0, false, "set radio.rxps level <1..8> [preamble 16|32] - RX saving level"},
	{All, 0, false, "set radio.rxps <rx_us> <sleep_us> - Manual RX saving timing"},
	{Observer, 0, false, "get board - Board name"},
	{Observer, 0, false, "get version - Firmware version, Git revision and build date"},
	{Observer, 0, false, "get prv.key / get priv.key - Export full expanded private key"},
	{Observer, 0, false, "set prv.key <128 hex> - Restore identity; reboot to apply"},
	{Observer, 0, false, "get radio - LoRa radio parameters"},
	{Observer, 0, false, "set freq <MHz|Hz> - Radio frequency"},
	{Observer, 0, false, "set bw <index|kHz> - LoRa bandwidth"},
	{Observer, 0, false, "set sf <7..12> - Spreading factor"},
	{Observer, 0, false, "set cr <5..8> - Coding rate"},
	{Observer, 0, false, "get wifi.ssid - WiFi network"},
	{Observer, 0, false, "set wifi.ssid <name> - Join WiFi network"},
	{Observer, 0, false, "set wifi.psk / wifi.pwd <password> - WiFi password"},
	{Observer, 0, false, "get wifi.status - WiFi connection status"},
	{Observer, 0, false, "get link.status - WiFi and MQTT connection state"},
	{Observer, 0, false, "get mqtt.status - Broker connections and radio counters"},
	{Observer, 0, false, "get mqtt.stats - Aggregate publish counters"},
	{Observer, 0, false, "get mqtt.host - Legacy primary hostname"},
	{Observer, 0, false, "set mqtt.host <hostname> - Legacy primary broker"},
	{Observer, 0, false, "get|set mqtt.port <port> - Legacy primary port"},
	{Observer, 0, false, "get|set mqtt.tls <0|1> - Legacy primary TLS switch"},
	{Observer, 0, false, "get mqtt.user - Identity-derived MQTT username"},
	{Observer, 0, false, "get|set mqtt.iata <code> - MQTT location code"},
	{Observer, 0, false, "get mqtt.capacity / mqtt.slots - Supported active collector count"},
	{Repeater, Uplink, true, "get mqtt.capacity / mqtt.slots - Supported active collector count"},
	{Observer, 0, false, "get|set mqtt.batch <0-30> - Seconds between publish wakes (0 immediate)"},
	{Repeater, Uplink, true, "get|set mqtt.batch <0-30> - Seconds between publish wakes (0 immediate)"},
	{Observer, 0, false, "get mqtt.presets [start] - List broker presets"},
	{Repeater, Uplink, true, "get mqtt.presets [start] - List broker presets"},
	{Observer, 0, false, "get mqttN.diag / mqttN.status - Per-collector diagnostics"},
	{Observer, 0, false, "get|set mqttN.preset <name> - Collector preset, custom or none"},
	{Repeater, Uplink, true, "get|set mqttN.preset <name> - Collector preset, custom or none"},
	{Observer, 0, false, "get|set mqttN.server <URL> - Custom collector endpoint"},
	{Repeater, Uplink, true, "get|set mqttN.server <URL> - Custom collector endpoint"},
	{Observer, 0, false, "get|set mqttN.port <port> - Custom collector port"},
	{Repeater, Uplink, true, "get|set mqttN.port <port> - Custom collector port"},
	{Observer, 0, false, "get|set mqttN.username <text> - Collector login username"},
	{Repeater, Uplink, true, "get|set mqttN.username <text> - Collector login username"},
	{Observer, 0, false, "get|set mqttN.password <text> - Collector login password"},
	{Repeater, Uplink, true, "get|set mqttN.password <text> - Collector login password"},
	{Observer, 0, false, "get|set mqttN.token <text> - Collector authentication token"},
	{Repeater, Uplink, true, "get|set mqttN.token <text> - Collector authentication token"},
	{Observer, 0, false, "get|set mqttN.topic <template> - Collector topic template"},
	{Repeater, Uplink, true, "get|set mqttN.topic <template> - Collector topic template"},
	{Observer, 0, false, "get|set mqttN.audience <host> - JWT authentication audience"},
	{Repeater, Uplink, true, "get|set mqttN.audience <host> - JWT authentication audience"},
	{Observer, 0, false, "get|set mqttN.filter <list> - Published packet types; N starts at 1"},
	{Repeater, Uplink, true, "get|set mqttN.filter <list> - Published packet types; N starts at 1"},
	{Repeater, Uplink, false, "get|set uplink.enable <on|off> - Repeater WiFi uplink"},
	{Repeater, Uplink, false, "get uplink.status - Uplink state and pending reboot"},
	{Repeater, Uplink, false, "get wifi.status - WiFi connection status"},
	{Repeater, Uplink, false, "get|set wifi.ssid / uplink.wifi.ssid <name> - Uplink network"},
	{Repeater, Uplink, false, "set wifi.psk / uplink.wifi.psk <password> - Uplink WiFi password"},
	{Repeater, Uplink, false, "get|set uplink.mqtt.host <host> - Legacy primary endpoint"},
	{Repeater, Uplink, false, "get|set uplink.mqtt.port <port> - Legacy primary port"},
	{Repeater, Uplink, false, "get|set uplink.mqtt.tls <0|1> - Legacy primary TLS"},
	{Repeater, Uplink, false, "get uplink.mqtt.user - Identity-derived MQTT username"},
	{Repeater, Uplink, false, "get|set uplink.mqtt.iata <code> - Uplink location code"},
	{Repeater, Uplink, false, "get uplink.mqtt.status - Aggregate publish counters"},
};
}

const char *line(Context context, size_t index)
{
	for (const auto &entry : entries) {
		if (!(entry.roles & context.role) || (entry.feature & context.features) != entry.feature ||
		    (entry.local && !context.local)) continue;
		if (index-- == 0) return entry.text;
	}
	return nullptr;
}

bool isBareCommand(const char *command)
{
	return !strcmp(command, "help") || !strcmp(command, ".help") || !strcmp(command, "?");
}

bool command(const char *command, Context context, char *reply, size_t size)
{
	const char *arg;
	if (!strncmp(command, "help", 4) && (!command[4] || command[4] == ' ')) arg = command + 4;
	else if (!strncmp(command, ".help", 5) && (!command[5] || command[5] == ' ')) arg = command + 5;
	else if (command[0] == '?' && (!command[1] || command[1] == ' ')) arg = command + 1;
	else return false;
	while (*arg == ' ') ++arg;
	size_t start = 0;
	for (; *arg; ++arg) {
		if (*arg < '0' || *arg > '9' || start > sizeof(entries) / sizeof(entries[0])) {
			snprintf(reply, size, "Error: use help [start]");
			return true;
		}
		start = start * 10 + (*arg - '0');
	}
	if (size) reply[0] = 0;
	size_t used = 0, next = start;
	const char *text;
	while ((text = line(context, next))) {
		size_t length = strlen(text);
		/* Reserve room for the continuation command and the terminator. */
		if (used + length + 24 >= size) break;
		used += snprintf(reply + used, size - used, "%s%s", used ? "\r\n" : "", text);
		++next;
	}
	if (!used) snprintf(reply, size, "%s", text ? "Error: help buffer too small" : "End of help");
	else if (text) snprintf(reply + used, size - used, "\r\nNext: help %u", (unsigned)next);
	return true;
}
}

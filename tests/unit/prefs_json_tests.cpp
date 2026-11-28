// prefs.json (helpers/PrefsJson.cpp over upstream's ConfigSerializer).
#include "test.h"
#include "PrefsJson.h"
#include <helpers/RadioRecovery.h>
#include "PrefsCodec.h"
#include <adapters/mqtt/uplink_creds.h>

#include <cstring>
#include <string>
#include "companion_cli.inc"

namespace {

class MemStream : public Stream {
public:
    std::string data;
    size_t pos = 0;
    explicit MemStream(std::string s = "") : data(std::move(s)) {}
    size_t write(uint8_t c) override { data.push_back((char)c); return 1; }
    int available() override { return (int)(data.size() - pos); }
    int read() override { return pos < data.size() ? (uint8_t)data[pos++] : -1; }
    int peek() override { return pos < data.size() ? (uint8_t)data[pos] : -1; }
};

NodePrefs defaults() { NodePrefs p; initNodePrefs(&p); return p; }

// Same field values as the codec tests: every serialized field off its default.
NodePrefs sample() {
    NodePrefs p = defaults();
    p.airtime_factor = 3.5f; strcpy(p.node_name, "Node-Test");
    p.node_lat = 47.5; p.node_lon = 19.04;
    strcpy(p.password, "adminpw"); strcpy(p.guest_password, "guestpw");
    p.freq = 869.525f; p.sf = 9; p.cr = 6; p.bw = 125.0f; p.tx_power_dbm = 14;
    p.disable_fwd = 1; p.advert_interval = 30; p.flood_advert_interval = 12;
    p.rx_delay_base = 1.5f; p.tx_delay_factor = 0.7f; p.direct_tx_delay_factor = 0.4f;
    p.backoff_multiplier = 0.6f; p.allow_read_only = 1; p.multi_acks = 1;
    p.flood_max = 20; p.flood_max_unscoped = 10; p.flood_max_advert = 4;
    p.interference_threshold = 7; p.leds_disabled = 1; p.leds_radio_mode = LEDS_RADIO_RX;
    p.leds_hb_mode = LEDS_HB_UNREAD; p.led_brightness = 42; p.powersaving_enabled = 1; p.gps_enabled = 1;
    p.gps_interval = 600; p.advert_loc_policy = ADVERT_LOC_SHARE; p.discovery_mod_timestamp = 123456;
    p.adc_multiplier = 1.25f; strcpy(p.owner_info, "owner info");
    p.rx_boost = 0; p.fem_rxgain = 0; p.rx_duty_cycle = 1;
    p.meshtimesync = 1; p.cad_auto = 0; p.cad_offset = -3; p.probe_interval = 30; p.cad_busycap = 40;
    p.extra_sf[0] = 10; p.extra_sf[1] = 11; p.extra_sf[2] = 0;
    p.display_rotate = 1; p.input_rotate = 1; p.tz_offset = -5; p.cad_base = 21;
    p.manual_add_contacts = 1; p.telemetry_mode_base = 1; p.telemetry_mode_loc = 2;
    p.telemetry_mode_env = 1; p.ble_pin = 123456; p.buzzer_quiet = 1; p.autoadd_config = 0x1E;
    p.client_repeat = 1; p.path_hash_mode = 2; p.autoadd_max_hops = 5; p.loop_detect = 3;
    strcpy(p.default_scope_name, "#hu");
    for (int i = 0; i < 16; i++) p.default_scope_key[i] = (uint8_t)(i + 1);
    p.ble_disabled = 1; p.display_brightness = 50; p.wake_on_msg = 0; p.screen_off_secs = 60;
    p.auto_shutdown_mv = 3300; p.v_contact_enabled = 0; p.v_battery_alert_mv = 3500;
    p.v_contact_flags = 0x81; p.wifi_enabled = 0; p.offgrid_home_freq = 869.618f;
    strcpy(p.wifi_ssid, "MyNet"); strcpy(p.wifi_pwd, "secret");
    return p;
}

std::string companionBytes(const NodePrefs &p) {
    uint8_t b[COMPANION_PREFS_SIZE];
    companionPrefsEncode(p, b, sizeof(b));
    return std::string((const char *)b, sizeof(b));
}
std::string serverBytes(const NodePrefs &p) {
    uint8_t b[SERVER_PREFS_SIZE];
    serverPrefsEncode(p, b, sizeof(b));
    return std::string((const char *)b, sizeof(b));
}

}  // namespace

TEST(pjson_companion_roundtrip, "UNIT-PJSON-001", "Companion prefs survive prefs.json field for field") {
    NodePrefs p = sample();
    MemStream s;
    CHECK(companionPrefsToJson(p, s));
    NodePrefs q = defaults();
    CHECK(companionPrefsFromJson(q, s));
    // Every field of the binary layout, as a legacy file migrated to JSON.
    CHECK(companionBytes(q) == companionBytes(p));
    // prefs.json only: not in the binary layout.
    CHECK(q.led_brightness == 42);
    CHECK(q.offgrid_home_freq == 869.618f);
}

TEST(pjson_server_roundtrip, "UNIT-PJSON-002", "Server prefs survive prefs.json field for field") {
    NodePrefs p = sample();
    MemStream s;
    CHECK(serverPrefsToJson(p, s));
    NodePrefs q = defaults();
    CHECK(serverPrefsFromJson(q, s));
    CHECK(serverBytes(q) == serverBytes(p));
    CHECK(q.led_brightness == 42);
}

TEST(pjson_upstream_file, "UNIT-PJSON-003", "A companion prefs.json as upstream v1.17 writes it loads") {
    MemStream s("{name:\"Up\",lat:1.5,lon:2.5,radio:{freq:869.6180,bw:62.5000,sf:8,cr:5,cad:1,"
                "int_thr:0,rxgain:1,fem_rxgain:0,fem_txgain:0,tx:20,af:9.0000,rxdelay:0,"
                "f_txdelay:0.5000,d_txdelay:0.3000,agc_int:0,hash_mode:1,multi_ack:0},"
                "gps:{en:0,int:300,adv_loc:0},repeat:{disable:0},comp:{auto_max:3,defs_nm:\"\","
                "defs_key:\"000102030405060708090A0B0C0D0E0F\",pin:0,buzz_q:1,vibe_q:0,auto_add:0,"
                "man_add:0,tel_base:0,tel_loc:0,tel_env:0,tz_offset:2},custom:{},"
                "wifi:{ssid:\"x\",pwd:\"y\",enabled:1}}");
    NodePrefs q = defaults();
    CHECK(companionPrefsFromJson(q, s));
    CHECK(std::strcmp(q.node_name, "Up") == 0);
    CHECK(q.sf == 8 && q.tx_power_dbm == 20 && q.freq == 869.618f && q.bw == 62.5f);
    CHECK(q.client_repeat == 1);
    CHECK(q.autoadd_max_hops == 3 && q.buzzer_quiet == 1 && q.tz_offset == 2);
    CHECK(q.default_scope_key[15] == 0x0F);
    CHECK(std::strcmp(q.wifi_ssid, "x") == 0 && std::strcmp(q.wifi_pwd, "y") == 0);
    // No "zc" object: ZephCore's own fields keep their defaults.
    NodePrefs d = defaults();
    CHECK(q.cad_auto == d.cad_auto && q.probe_interval == d.probe_interval && q.wake_on_msg == d.wake_on_msg);
}

TEST(pjson_parse_errors, "UNIT-PJSON-004", "A broken prefs.json leaves prefs untouched, an empty object changes nothing") {
    const char *broken[] = { "{name:\"x\"", "{radio:{sf:9}", "name:\"x\"}", "{na-me:1}" };
    for (const char *text : broken) {
        NodePrefs q = sample();
        std::string before = companionBytes(q);
        MemStream s(text);
        if (companionPrefsFromJson(q, s)) throw std::runtime_error(std::string("accepted: ") + text);
        CHECK(companionBytes(q) == before);
    }
    NodePrefs q = sample();
    std::string before = serverBytes(q);
    MemStream s("{}");
    CHECK(serverPrefsFromJson(q, s));
    CHECK(serverBytes(q) == before);
}

TEST(pjson_strings, "UNIT-PJSON-005", "Quotes, backslashes, newlines and UTF-8 in strings round trip") {
    NodePrefs p = sample();
    strcpy(p.node_name, "A \"q\" \\b \xF0\x9F\x93\xA1");
    strcpy(p.owner_info, "line1\nline2\r\"x\"");
    strcpy(p.wifi_pwd, "p\"w\\d");
    MemStream s;
    CHECK(serverPrefsToJson(p, s));
    NodePrefs q = defaults();
    CHECK(serverPrefsFromJson(q, s));
    CHECK(std::strcmp(q.node_name, p.node_name) == 0);
    CHECK(std::strcmp(q.owner_info, p.owner_info) == 0);
    MemStream c;
    CHECK(companionPrefsToJson(p, c));
    NodePrefs r = defaults();
    CHECK(companionPrefsFromJson(r, c));
    CHECK(std::strcmp(r.wifi_pwd, p.wifi_pwd) == 0);
}

TEST(pjson_radio_floats, "UNIT-PJSON-006", "Frequencies and bandwidths survive the 4-decimal float encoding exactly") {
    const float freqs[] = { 433.175f, 433.875f, 868.1f, 869.4125f, 869.525f, 869.618f, 902.125f,
                            915.0f, 916.575f, 918.25f, 923.2f, 2400.0f, 2450.12f };
    const float bws[] = { 7.8f, 10.4f, 15.6f, 20.8f, 31.25f, 41.7f, 62.5f, 125.0f, 250.0f, 500.0f };
    for (float f : freqs) {
        for (float bw : bws) {
            NodePrefs p = sample();
            p.freq = f; p.bw = bw;
            MemStream s;
            CHECK(companionPrefsToJson(p, s));
            NodePrefs q = defaults();
            CHECK(companionPrefsFromJson(q, s));
            if (q.freq != f || q.bw != bw)
                throw std::runtime_error("freq " + std::to_string(f) + " bw " + std::to_string(bw));
        }
    }
}

TEST(pjson_bad_radio, "UNIT-PJSON-007", "An implausible radio preset in prefs.json falls back to the defaults") {
    MemStream s("{name:\"Z\",radio:{freq:5000,sf:9,tx:14},gps:{int:900}}");
    NodePrefs q = defaults();
    CHECK(serverPrefsFromJson(q, s));
    CHECK(q.freq == mesh::LoRaConfig::FREQ_MHZ);
    CHECK(q.sf == mesh::LoRaConfig::SPREADING_FACTOR);
    CHECK(q.tx_power_dbm == mesh::LoRaConfig::TX_POWER_DBM);
    CHECK(std::strcmp(q.node_name, "Z") == 0);
    CHECK(q.gps_interval == 900);
}

TEST(pjson_server_gps_upgrade, "UNIT-PJSON-008", "Server gps.en: a file without zc.gps_set is upgraded to on once, then honoured") {
    // Written before slice 10, when servers ran the GPS whatever gps.en said.
    MemStream old_file("{name:\"R\",gps:{en:0,int:172800}}");
    NodePrefs q = defaults();
    CHECK(serverPrefsFromJson(q, old_file));
    CHECK(q.gps_enabled == 1 && q.gps_enabled_set == 1);

    // `gps off` after the upgrade: saved with the marker, so it holds.
    q.gps_enabled = 0;
    MemStream s;
    CHECK(serverPrefsToJson(q, s));
    NodePrefs r = defaults();
    r.gps_enabled = 1;
    CHECK(serverPrefsFromJson(r, s));
    CHECK(r.gps_enabled == 0 && r.gps_enabled_set == 1);

    // The companion has no such history: its gps.en is taken as written.
    MemStream comp("{name:\"C\",gps:{en:0}}");
    NodePrefs c = defaults();
    c.gps_enabled = 1;
    CHECK(companionPrefsFromJson(c, comp));
    CHECK(c.gps_enabled == 0);
}

TEST(pjson_tz_fraction, "UNIT-PJSON-009", "A quarter-hour timezone survives prefs.json; upstream's float tz_offset loads") {
    NodePrefs p = sample();
    p.tz_offset = 5.75f;
    MemStream s;
    CHECK(companionPrefsToJson(p, s));
    NodePrefs q = defaults();
    CHECK(companionPrefsFromJson(q, s));
    CHECK(q.tz_offset == 5.75f);
    p.tz_offset = -9.5f;
    MemStream t;
    CHECK(serverPrefsToJson(p, t));
    q = defaults();
    CHECK(serverPrefsFromJson(q, t));
    CHECK(q.tz_offset == -9.5f);
    // Upstream v1.18+ writes the float with four decimals.
    MemStream u("{comp:{tz_offset:5.5000}}");
    q = defaults();
    CHECK(companionPrefsFromJson(q, u));
    CHECK(q.tz_offset == 5.5f);
}

TEST(adaptive_json, "UNIT-ADAPTIVE-003", "Adaptive adverts persist only in server JSON") {
    NodePrefs p = defaults();
    CHECK(p.adaptive_advert == 0);
    std::string legacy = serverBytes(p);
    p.adaptive_advert = 1;
    CHECK(serverBytes(p) == legacy);
    MemStream stream;
    CHECK(serverPrefsToJson(p, stream));
    NodePrefs loaded = defaults();
    CHECK(serverPrefsFromJson(loaded, stream));
    CHECK(loaded.adaptive_advert == 1);
    loaded = defaults();
    MemStream old("{}");
    CHECK(serverPrefsFromJson(loaded, old));
    CHECK(loaded.adaptive_advert == 0);
    MemStream invalid("{zc:{adaptive_adv:255}}");
    CHECK(serverPrefsFromJson(loaded, invalid));
    CHECK(loaded.adaptive_advert == 0);
}

TEST(power_json, "UNIT-BUDGET-004", "Power budget persists in both JSON roles without changing legacy bytes") {
	NodePrefs p = defaults();
	CHECK(p.adaptive_power == 0);
	auto comp = companionBytes(p), server = serverBytes(p);
	p.adaptive_power = 1;
	CHECK(companionBytes(p) == comp && serverBytes(p) == server);
	MemStream c, s;
	CHECK(companionPrefsToJson(p, c) && serverPrefsToJson(p, s));
	NodePrefs q = defaults(), r = defaults();
	CHECK(companionPrefsFromJson(q, c) && serverPrefsFromJson(r, s));
	CHECK(q.adaptive_power == 1 && r.adaptive_power == 1);
}

TEST(recovery_json, "UNIT-RECOVERY-005", "Recovery checkpoint round trips in JSON while legacy bytes stay frozen") {
	NodePrefs p = defaults();
	p.freq = 869.61817f;
	auto c = companionBytes(p), s = serverBytes(p);
	RadioRecovery::confirm(p);
	p.radio_checkpoint.pending = 1;
	p.radio_checkpoint.attempts = 2;
	p.radio_checkpoint.candidate = RadioRecovery::candidate(p);
	CHECK(c == companionBytes(p) && s == serverBytes(p));
	MemStream cs, ss;
	CHECK(companionPrefsToJson(p, cs) && serverPrefsToJson(p, ss));
	NodePrefs q = defaults(), r = defaults();
	CHECK(companionPrefsFromJson(q, cs) && serverPrefsFromJson(r, ss));
	CHECK(RadioRecovery::hasGood(q) && RadioRecovery::hasGood(r));
	CHECK(q.radio_checkpoint.attempts == 2 && r.radio_checkpoint.pending == 1);
	CHECK(q.radio_checkpoint.candidate == RadioRecovery::candidate(q));
}

TEST(privacy_json, "UNIT-PRIVACY-009", "Privacy settings round trip only in companion JSON and legacy layouts remain unchanged") {
	NodePrefs p = defaults();
	CHECK(!PrivacyEngine::active(p.privacy));
	auto c = companionBytes(p), s = serverBytes(p);
	char reply[256];
	for (const char *line : {"privacy zone add home 55.70 21.15 500", "privacy gps fuzz 1000",
		"privacy gps precision 2000", "privacy gps movement 500", "privacy gps delay 1800",
		"privacy gps schedule 22:00 07:00"}) {
		CHECK(PrivacyEngine::command(p.privacy, line, reply, sizeof(reply)));
		CHECK(!strcmp(reply, "OK"));
	}
	CHECK(companionBytes(p) == c && serverBytes(p) == s);
	MemStream cs, ss;
	CHECK(companionPrefsToJson(p, cs) && serverPrefsToJson(p, ss));
	CHECK(cs.data.find("privacy") != std::string::npos && ss.data.find("privacy") == std::string::npos);
	NodePrefs q = defaults();
	CHECK(companionPrefsFromJson(q, cs));
	CHECK(PrivacyEngine::valid(q.privacy));
	CHECK(q.privacy.zones[0].lat_e6 == 55700000 && q.privacy.zones[0].lon_e6 == 21150000);
	CHECK(q.privacy.zones[0].radius_m == 500 && !strcmp(q.privacy.zones[0].name, "home"));
	CHECK(q.privacy.fuzz_m == 1000 && q.privacy.precision_m == 2000);
	CHECK(q.privacy.movement_m == 500 && q.privacy.delay_s == 1800);
	CHECK(q.privacy.schedule && q.privacy.start_min == 1320 && q.privacy.end_min == 420);
	MemStream old("{}"); q = defaults();
	CHECK(companionPrefsFromJson(q, old) && !PrivacyEngine::active(q.privacy));
	MemStream corrupt("{zc:{privacy:{fuzz:100001}}}");
	CHECK(companionPrefsFromJson(q, corrupt));
	PrivacyEngine engine;
	CHECK(engine.blocked(q.privacy, {55, 21, 0}, 1735689600, 2));
	q = defaults();
	q.privacy.recovery_hold = true;
	MemStream held;
	CHECK(companionPrefsToJson(q, held));
	NodePrefs recovered = defaults();
	CHECK(companionPrefsFromJson(recovered, held));
	CHECK(recovered.privacy.recovery_hold);
	CHECK(engine.blocked(recovered.privacy, {55, 21, 0}, 1735689600, 2));
	CHECK(PrivacyEngine::command(recovered.privacy, "privacy off", reply, sizeof(reply)));
	CHECK(!engine.blocked(recovered.privacy, {55, 21, 0}, 1735689600, 2));
}

TEST(mqtt_prefs, "UNIT-MQTT-003", "Removed secondary broker settings are ignored and omitted when saving prefs") {
    NodePrefs p = defaults();
    MemStream old("{name:\"Observer\",zc:{mqtt2:{host:\"old.example\",port:443,tls:1}}}");
    CHECK(serverPrefsFromJson(p, old));
    CHECK(std::strcmp(p.node_name, "Observer") == 0);
    MemStream out;
    CHECK(serverPrefsToJson(p, out));
    CHECK(out.data.find("mqtt2") == std::string::npos);
}

TEST(pingbot_prefs, "UNIT-PINGBOT-004", "Pingbot defaults off persists in both JSON roles and leaves legacy bytes unchanged") {
	NodePrefs p = defaults();
	CHECK(p.pingbot == 0);
	auto companion_before = companionBytes(p);
	uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
	serverPrefsEncode(p, before, sizeof(before));
	p.pingbot = 1;
	CHECK(companionBytes(p) == companion_before);
	serverPrefsEncode(p, after, sizeof(after));
	CHECK(memcmp(before, after, sizeof(before)) == 0);
	for (bool companion : {false, true}) {
		MemStream encoded;
		CHECK(companion ? companionPrefsToJson(p, encoded) : serverPrefsToJson(p, encoded));
		NodePrefs restored = defaults();
		CHECK(companion ? companionPrefsFromJson(restored, encoded) : serverPrefsFromJson(restored, encoded));
		CHECK(restored.pingbot == 1);
	}
	p.pingbot = 2;
	sanitizeNodePrefs(&p);
	CHECK(p.pingbot == 0);
}

TEST(observation_json, "UNIT-OBSERVE-004", "Observation flags persist in both JSON layouts and leave legacy bytes frozen") {
	NodePrefs p = defaults();
	CHECK(!p.immune && !p.winter && !p.winter_auto);
	auto c = companionBytes(p), s = serverBytes(p);
	p.immune = p.winter = p.winter_auto = 1;
	CHECK(companionBytes(p) == c && serverBytes(p) == s);
	MemStream cj, sj;
	CHECK(companionPrefsToJson(p, cj) && serverPrefsToJson(p, sj));
	NodePrefs q = defaults(), r = defaults();
	CHECK(companionPrefsFromJson(q, cj) && serverPrefsFromJson(r, sj));
	CHECK(q.immune && q.winter && q.winter_auto);
	CHECK(r.immune && r.winter && r.winter_auto);
	MemStream bad("{zc:{immune:255,winter:2,winter_auto:254}}");
	q = defaults();
	CHECK(serverPrefsFromJson(q, bad));
	CHECK(!q.immune && !q.winter && !q.winter_auto);
}

TEST(pjson_repeat_all, "UNIT-PJSON-011", "Repeat all is opt-in and persists in server JSON only") {
	NodePrefs p = defaults();
	CHECK(p.repeat_all == 0);
	std::string legacy = serverBytes(p);
	p.repeat_all = 1;
	CHECK(serverBytes(p) == legacy);
	MemStream companion;
	CHECK(companionPrefsToJson(p, companion));
	CHECK(companion.data.find("repeat_all") == std::string::npos);
	MemStream out;
	CHECK(serverPrefsToJson(p, out));
	NodePrefs loaded = defaults();
	CHECK(serverPrefsFromJson(loaded, out));
	CHECK(loaded.repeat_all == 1);
	MemStream old("{}");
	loaded = defaults();
	CHECK(serverPrefsFromJson(loaded, old));
	CHECK(loaded.repeat_all == 0);
}

TEST(pjson_wardriving, "UNIT-PJSON-019", "Wardriving policy defaults allow and persists in both JSON roles under the same key") {
	NodePrefs p = defaults();
	CHECK(p.forward_filters.wardriving == 0);
	std::string legacy = serverBytes(p);
	for (uint8_t mode : {1, 2}) {
		p.forward_filters.wardriving = mode;
		CHECK(serverBytes(p) == legacy);
		for (bool server : {false, true}) {
			MemStream out;
			CHECK(server ? serverPrefsToJson(p, out) : companionPrefsToJson(p, out));
			CHECK(out.data.find("wardriving") != std::string::npos);
			NodePrefs loaded = defaults();
			CHECK(server ? serverPrefsFromJson(loaded, out) : companionPrefsFromJson(loaded, out));
			CHECK(loaded.forward_filters.wardriving == mode);
		}
	}
	MemStream old("{zc:{wardriving:2}}");
	NodePrefs upgraded = defaults();
	CHECK(serverPrefsFromJson(upgraded, old) && upgraded.forward_filters.wardriving == 2);
	MemStream bad("{zc:{wardriving:3}}");
	CHECK(serverPrefsFromJson(p, bad));
	CHECK(p.forward_filters.wardriving == 0);
}

TEST(pjson_mqtt, "UNIT-PJSON-020", "MQTT credentials and independent slots round trip in prefs.json without changing legacy codecs") {
	CHECK(OBSERVER_LEGACY_CREDS_SIZE == 404);
	ObserverCreds creds{};
	observer_creds_init(&creds);
	strcpy(creds.wifi_ssid, "network"); strcpy(creds.wifi_psk, "wifi-secret");
	strcpy(creds.mqtt_host, "legacy.example.org"); creds.mqtt_port = 443; creds.mqtt_tls = 1;
	mqtt_migrate_legacy(&creds);
	CHECK(!strcmp(creds.slots[0].preset, "custom"));
	CHECK(!strcmp(creds.slots[0].audience, "legacy.example.org"));
	mqtt_slot_init(&creds.slots[1], "inwmesh");
	strcpy(creds.slots[1].username, "user"); strcpy(creds.slots[1].password, "secret");
	creds.slots[1].filter = 0x24;
	NodePrefs p = defaults();
	std::string legacy = serverBytes(p);
	p.uplink_creds = &creds;
	CHECK(serverBytes(p) == legacy);
	MemStream out;
	CHECK(serverPrefsToJson(p, out));
	ObserverCreds loaded{}; observer_creds_init(&loaded);
	NodePrefs node = defaults(); node.uplink_creds = &loaded;
	CHECK(serverPrefsFromJson(node, out));
	CHECK(node.uplink_creds == &loaded);
	CHECK(!strcmp(loaded.wifi_ssid, "network") && !strcmp(loaded.wifi_psk, "wifi-secret"));
	CHECK(!strcmp(loaded.slots[0].audience, "legacy.example.org"));
	CHECK(loaded.slots[0].lifetime == 3600);
	CHECK(!strcmp(loaded.slots[1].preset, "inwmesh") && loaded.slots[1].filter == 0x24);
	CHECK(!strcmp(loaded.slots[1].username, "user") && !strcmp(loaded.slots[1].password, "secret"));
	std::string long_host = std::string(63, 'a') + "." + std::string(63, 'b');
	strcpy(creds.mqtt_host, long_host.c_str()); creds.mqtt_configured = 0;
	mqtt_migrate_legacy(&creds);
	CHECK(std::string(creds.slots[0].server) == "wss://" + long_host);
	CHECK(!strcmp(creds.slots[1].preset, "inwmesh"));
	MemStream longer;
	CHECK(serverPrefsToJson(p, longer));
	NodePrefs without_network = defaults();
	CHECK(serverPrefsFromJson(without_network, longer));
	MemStream broken("{zc:{uplink:{ssid:\"changed\"},");
	CHECK(!serverPrefsFromJson(node, broken));
	CHECK(!strcmp(loaded.wifi_ssid, "network"));
	MemStream old("{}");
	CHECK(serverPrefsFromJson(node, old));
	CHECK(!strcmp(loaded.slots[1].preset, "inwmesh"));
}

TEST(pjson_filters, "UNIT-PJSON-021", "Forwarding filter defaults saved choices binary compatibility and remote commands") {
    for (bool server : {false, true}) {
        NodePrefs original = defaults(), loaded = defaults();
        uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
        size_t n = server ? serverPrefsEncode(original, before, sizeof(before)) : companionPrefsEncode(original, before, sizeof(before));
        original.forward_filters = {1,0,1};
        size_t m = server ? serverPrefsEncode(original, after, sizeof(after)) : companionPrefsEncode(original, after, sizeof(after));
        CHECK(n == m && !memcmp(before, after, n));
        MemStream out;
        CHECK(server ? serverPrefsToJson(original, out) : companionPrefsToJson(original, out));
        CHECK(server ? serverPrefsFromJson(loaded, out) : companionPrefsFromJson(loaded, out));
        CHECK(loaded.forward_filters.one_byte && !loaded.forward_filters.data && loaded.forward_filters.public_channel);
        MemStream missing("{}"); loaded = defaults();
        CHECK(server ? serverPrefsFromJson(loaded, missing) : companionPrefsFromJson(loaded, missing));
        CHECK(!loaded.forward_filters.one_byte && loaded.forward_filters.data && !loaded.forward_filters.public_channel);
        MemStream explicit_off("{zc:{filter_data:0}}");
        CHECK(server ? serverPrefsFromJson(loaded, explicit_off) : companionPrefsFromJson(loaded, explicit_off));
        CHECK(!loaded.forward_filters.data);
        MemStream bad("{zc:{filter_data:1},");
        CHECK(!(server ? serverPrefsFromJson(loaded, bad) : companionPrefsFromJson(loaded, bad)));
        CHECK(!loaded.forward_filters.data);
    }
    for (const char *cmd : {"filter", "filter data", "filter data off", "filter public on", "filter 1byte on"})
        CHECK(isRemoteCompanionCommand(cmd));
    CHECK(!isRemoteCompanionCommand("filtering"));
}

TEST(pjson_rxps, "UNIT-PJSON-022", "RX power saving settings round trip without changing legacy preferences and retain remote authorization") {
    for (bool server : {false,true}) {
        NodePrefs original = defaults(), loaded = defaults();
        uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
        size_t n = server ? serverPrefsEncode(original,before,sizeof(before)) : companionPrefsEncode(original,before,sizeof(before));
        original.rxps = {100000,20000,0,32};
        size_t m = server ? serverPrefsEncode(original,after,sizeof(after)) : companionPrefsEncode(original,after,sizeof(after));
        CHECK(n == m && !memcmp(before,after,n));
        original.rx_duty_cycle = 1;
        MemStream out;
        CHECK(server ? serverPrefsToJson(original,out) : companionPrefsToJson(original,out));
        CHECK(server ? serverPrefsFromJson(loaded,out) : companionPrefsFromJson(loaded,out));
        CHECK(loaded.rx_duty_cycle && loaded.rxps.rx_us == 100000 && loaded.rxps.sleep_us == 20000 && loaded.rxps.preamble == 32);
        loaded = defaults(); MemStream missing("{}");
        CHECK(server ? serverPrefsFromJson(loaded,missing) : companionPrefsFromJson(loaded,missing));
        CHECK(!loaded.rx_duty_cycle && !loaded.rxps.level && !loaded.rxps.rx_us);
        MemStream off("{zc:{rx_dc:0,rxps_level:6,rxps_pre:16}}");
        CHECK(server ? serverPrefsFromJson(loaded,off) : companionPrefsFromJson(loaded,off));
        CHECK(!loaded.rx_duty_cycle && loaded.rxps.level == 6 && loaded.rxps.preamble == 16);
    }
    for (const char *cmd : {"get radio.rxps", "set radio.rxps balanced", "powersaving", "powersaving on", "powersaving off", "gps sync"})
        CHECK(isRemoteCompanionCommand(cmd));
    CHECK(!isRemoteCompanionCommand("set radio.rxpsx on"));
}

TEST(spingbot_prefs, "UNIT-PINGBOT-008", "Same-path ping defaults off persists independently and leaves legacy codec bytes unchanged") {
	for (bool server : {false,true}) {
		NodePrefs p = defaults(), loaded = defaults();
		CHECK(!p.spingbot && !p.pingbot);
		uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
		size_t n = server ? serverPrefsEncode(p,before,sizeof(before)) : companionPrefsEncode(p,before,sizeof(before));
		p.spingbot = 1;
		size_t m = server ? serverPrefsEncode(p,after,sizeof(after)) : companionPrefsEncode(p,after,sizeof(after));
		CHECK(n == m && !memcmp(before,after,n));
		MemStream out; CHECK(server ? serverPrefsToJson(p,out) : companionPrefsToJson(p,out));
		CHECK(server ? serverPrefsFromJson(loaded,out) : companionPrefsFromJson(loaded,out));
		CHECK(loaded.spingbot && !loaded.pingbot);
		loaded = defaults(); MemStream missing("{}");
		CHECK(server ? serverPrefsFromJson(loaded,missing) : companionPrefsFromJson(loaded,missing));
		CHECK(!loaded.spingbot);
	}
}

TEST(pingbot_nickname_prefs, "UNIT-PINGBOT-010", "Pingbot nickname persists in JSON and defaults to empty for old preferences") {
	for (bool server : {false, true}) {
		NodePrefs p = defaults(), loaded = defaults();
		CHECK(!p.pingbot_nick[0]);
		uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
		size_t n = server ? serverPrefsEncode(p, before, sizeof(before)) : companionPrefsEncode(p, before, sizeof(before));
		strcpy(p.pingbot_nick, "@abcdefghijklmnop");
		size_t m = server ? serverPrefsEncode(p, after, sizeof(after)) : companionPrefsEncode(p, after, sizeof(after));
		CHECK(n == m && !memcmp(before, after, n));
		MemStream out;
		CHECK(server ? serverPrefsToJson(p, out) : companionPrefsToJson(p, out));
		CHECK(server ? serverPrefsFromJson(loaded, out) : companionPrefsFromJson(loaded, out));
		CHECK(!strcmp(loaded.pingbot_nick, p.pingbot_nick));
		loaded = defaults();
		MemStream older("{}");
		CHECK(server ? serverPrefsFromJson(loaded, older) : companionPrefsFromJson(loaded, older));
		CHECK(!loaded.pingbot_nick[0]);
	}
}

TEST(antenna_stats_prefs, "UNIT-ANTENNA-008", "Antenna collection defaults off and persists in both JSON roles without changing legacy bytes") {
	for (bool server : {false, true}) {
		NodePrefs p = defaults(), loaded = defaults();
		CHECK(!p.antenna_stats);
		uint8_t before[SERVER_PREFS_SIZE], after[SERVER_PREFS_SIZE];
		size_t n = server ? serverPrefsEncode(p, before, sizeof(before)) : companionPrefsEncode(p, before, sizeof(before));
		p.antenna_stats = 1;
		size_t m = server ? serverPrefsEncode(p, after, sizeof(after)) : companionPrefsEncode(p, after, sizeof(after));
		CHECK(n == m && !memcmp(before, after, n));
		MemStream out;
		CHECK(server ? serverPrefsToJson(p, out) : companionPrefsToJson(p, out));
		CHECK(server ? serverPrefsFromJson(loaded, out) : companionPrefsFromJson(loaded, out));
		CHECK(loaded.antenna_stats == 1);
		loaded = defaults();
		MemStream older("{}");
		CHECK(server ? serverPrefsFromJson(loaded, older) : companionPrefsFromJson(loaded, older));
		CHECK(!loaded.antenna_stats);
	}
}

TEST(pjson_leds_default, "UNIT-PJSON-025", "LEDs default off for fresh and keyless preferences while a saved choice is kept") {
	for (bool server : {false, true}) {
		NodePrefs p = defaults();
		CHECK(p.leds_disabled == 1);
		NodePrefs loaded = defaults(); MemStream keyless("{}");
		CHECK(server ? serverPrefsFromJson(loaded, keyless) : companionPrefsFromJson(loaded, keyless));
		CHECK(loaded.leds_disabled == 1);
		p.leds_disabled = 0;
		MemStream out; CHECK(server ? serverPrefsToJson(p, out) : companionPrefsToJson(p, out));
		loaded = defaults();
		CHECK(server ? serverPrefsFromJson(loaded, out) : companionPrefsFromJson(loaded, out));
		CHECK(loaded.leds_disabled == 0);
	}
}

TEST(mqtt_batch_setting, "UNIT-MQTT-022", "MQTT batch setting validates its range persists in prefs.json and leaves slots untouched") {
	ObserverCreds creds{}; observer_creds_init(&creds); creds.mqtt_configured = 1;
	CHECK(creds.batch_s == 0);
	char out[96];
	CHECK(mqtt_config_command(&creds, "get mqtt.batch", out, sizeof(out)) == 1 && !strcmp(out, "> 0"));
	ObserverCreds before = creds;
	for (const char *bad : {"set mqtt.batch 31", "set mqtt.batch -1", "set mqtt.batch x", "set mqtt.batch "}) {
		CHECK(mqtt_config_command(&creds, bad, out, sizeof(out)) == 1 && !memcmp(&creds, &before, sizeof(creds)));
	}
	CHECK(mqtt_config_command(&creds, "set mqtt.batch 10", out, sizeof(out)) == 2 && creds.batch_s == 10);
	CHECK(!memcmp(creds.slots, before.slots, sizeof(creds.slots)));
	NodePrefs p = defaults(); p.uplink_creds = &creds;
	MemStream saved; CHECK(serverPrefsToJson(p, saved));
	ObserverCreds loaded{}; observer_creds_init(&loaded);
	NodePrefs q = defaults(); q.uplink_creds = &loaded;
	CHECK(serverPrefsFromJson(q, saved) && loaded.batch_s == 10);
	ObserverCreds old_file{}; observer_creds_init(&old_file); q.uplink_creds = &old_file;
	MemStream keyless("{zc:{uplink:{configured:1}}}");
	CHECK(serverPrefsFromJson(q, keyless) && old_file.batch_s == 0);
}

TEST(pjson_six_slots, "UNIT-PJSON-023", "Sixth MQTT slot persists across smaller active budgets and old five-slot preferences") {
	ObserverCreds creds{}; observer_creds_init(&creds); creds.mqtt_configured = 1;
	NodePrefs p = defaults(); p.uplink_creds = &creds;
	CHECK(OBSERVER_LEGACY_CREDS_SIZE == 404);
	mqtt_slot_init(&creds.slots[5],"custom");
	strcpy(creds.slots[5].server,"wss://six.example.org:443/mqtt");
	strcpy(creds.slots[5].password,"six-secret"); creds.slots[5].filter = 0x25;
	MemStream out; CHECK(serverPrefsToJson(p,out));
	CHECK(out.data.find("mqtt6") != std::string::npos);
	ObserverCreds loaded{}; observer_creds_init(&loaded);
	NodePrefs q = defaults(); q.uplink_creds = &loaded;
	CHECK(serverPrefsFromJson(q,out));
	CHECK(!strcmp(loaded.slots[5].server,creds.slots[5].server));
	CHECK(!strcmp(loaded.slots[5].password,"six-secret") && loaded.slots[5].filter == 0x25);
	loaded = {}; observer_creds_init(&loaded);
	MemStream old("{zc:{uplink:{configured:1,mqtt1:{preset:\"analyzer-eu\"},mqtt5:{preset:\"atvirastinklas\"}}}}");
	CHECK(serverPrefsFromJson(q,old));
	CHECK(!strcmp(loaded.slots[0].preset,"analyzer-eu"));
	CHECK(!strcmp(loaded.slots[4].preset,"atvirastinklas"));
	CHECK(!strcmp(loaded.slots[5].preset,"none") && loaded.slots[5].filter == UINT16_MAX);
}

TEST(pjson_uplink_enable, "UNIT-PJSON-024", "Repeater uplink enable persists in prefs.json and old files keep the legacy migrated value") {
	CHECK(OBSERVER_LEGACY_CREDS_SIZE == 404);
	CHECK(offsetof(ObserverCreds, uplink_flags) == 395);
	ObserverCreds creds{}; observer_creds_init(&creds);
	creds.uplink_flags = 1;
	NodePrefs p = defaults(); p.uplink_creds = &creds;
	MemStream out; CHECK(serverPrefsToJson(p, out));
	ObserverCreds loaded{}; observer_creds_init(&loaded);
	NodePrefs q = defaults(); q.uplink_creds = &loaded;
	CHECK(serverPrefsFromJson(q, out));
	CHECK(loaded.uplink_flags == 1);
	creds.uplink_flags = 0;
	MemStream off; CHECK(serverPrefsToJson(p, off));
	CHECK(serverPrefsFromJson(q, off));
	CHECK(loaded.uplink_flags == 0);
	loaded.uplink_flags = 1;
	MemStream old("{zc:{uplink:{configured:1}}}");
	CHECK(serverPrefsFromJson(q, old));
	CHECK(loaded.uplink_flags == 1);
}

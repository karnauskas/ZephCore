/*
 * SPDX-License-Identifier: MIT
 * PrefsJson - prefs.json for both roles. See PrefsJson.h.
 */

#include "PrefsJson.h"
#include "MqttConfigJson.h"

namespace {

/* radio{} and gps{}: the same keys in both of upstream's trees. Not written:
 * "cad" (ZephCore always runs CAD), "agc_int" (periodic AGC reset removed),
 * "fem_txgain" (no such setting here). */
class RadioJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("freq", _p->freq);
		def("bw", _p->bw);
		def("sf", _p->sf);
		def("cr", _p->cr);
		def("int_thr", _p->interference_threshold);
		def("rxgain", _p->rx_boost);
		def("fem_rxgain", _p->fem_rxgain);
		def("tx", _p->tx_power_dbm);
		def("af", _p->airtime_factor);
		def("rxdelay", _p->rx_delay_base);
		def("f_txdelay", _p->tx_delay_factor);
		def("d_txdelay", _p->direct_tx_delay_factor);
		def("hash_mode", _p->path_hash_mode);
		def("multi_ack", _p->multi_acks);
	}

public:
	explicit RadioJson(NodePrefs *p) : _p(p) {}
};

class GpsJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("en", _p->gps_enabled);
		def("int", _p->gps_interval);
		def("adv_loc", _p->advert_loc_policy);
		def("ffix", _p->gps_first_fix);
#ifdef CONFIG_ZEPHCORE_GPS_GUARD
		def("fence", _p->gps_fence);
		def("guard", _p->gps_guard);
#endif
	}

public:
	explicit GpsJson(NodePrefs *p) : _p(p) {}
};

/* zc{}: ZephCore's own settings, common to both roles */
class RadioCheckpointJson : public ConfigSerializer {
	RadioCheckpoint *_c;
protected:
	void structure() override {
		def("freq", _c->freq); def("bw", _c->bw);
		def("sf", _c->sf); def("cr", _c->cr); def("tx", _c->power);
		def("check", _c->checksum); def("candidate", _c->candidate);
		def("pending", _c->pending); def("attempts", _c->attempts);
	}
public:
	explicit RadioCheckpointJson(RadioCheckpoint *c) : _c(c) {}
};

#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
class PacketFilterRateJson : public ConfigSerializer {
	PacketFilterRate &_r;
	void structure() override { def("limit",_r.limit); def("seconds",_r.seconds); def("soft",_r.soft); def("hops",_r.hops); }
public: explicit PacketFilterRateJson(PacketFilterRate &r):_r(r) {}
};
class PacketFilterRuleJson : public ConfigSerializer {
	PacketFilterRule &_r;
	void structure() override { def("pattern",_r.pattern,sizeof(_r.pattern)); def("seconds",_r.seconds); def("probability",_r.probability); }
public: explicit PacketFilterRuleJson(PacketFilterRule &r):_r(r) {}
};
class PacketFilterCapJson : public ConfigSerializer {
	PacketFilterCap &_c;
	void structure() override { def("limit",_c.limit); def("seconds",_c.seconds); }
public: explicit PacketFilterCapJson(PacketFilterCap &c):_c(c) {}
};
class PacketFilterPrefixJson : public ConfigSerializer {
	PacketFilterPrefix &_p;
	void structure() override { def("bytes",(void *)_p.bytes,sizeof(_p.bytes)); def("length",_p.length); }
public: explicit PacketFilterPrefixJson(PacketFilterPrefix &p):_p(p) {}
};
class PacketFilterJson : public ConfigSerializer {
	PacketFilterPrefs &_p;
	void structure() override {
		// "on" is the master switch; "enabled" is the old advanced-only switch, read for migration.
		def("on",_p.enabled);
		if (_context && _context->op()==READ) def("enabled",_p.migrate_enabled);
		def("dryrun",_p.dryrun); def("hash",_p.hash_bytes);
		def("malformed",_p.malformed); def("flow",_p.flow); def("cancel",_p.cancel_duplicates);
		def("advert_hours",_p.advert_hours); def("age_minutes",_p.age_minutes);
		def("reply_limit",_p.reply_limit); def("reply_seconds",_p.reply_seconds);
		def("flow_threshold",_p.flow_threshold); def("flow_interval",_p.flow_interval); def("flow_decay",_p.flow_decay);
		char key[16];
		for (unsigned i=0;i<12;++i) { snprintf(key,sizeof(key),"rate%u",i); PacketFilterRateJson r(_p.rates[i]); def(key,r); }
		for (unsigned i=0;i<12;++i) { snprintf(key,sizeof(key),"cap%u",i); PacketFilterCapJson c(_p.caps[i]); def(key,c); }
		for (unsigned i=0;i<16;++i) { snprintf(key,sizeof(key),"channel%u",i); def(key,_p.channels[i],sizeof(_p.channels[i])); }
		for (unsigned i=0;i<4;++i) { snprintf(key,sizeof(key),"watch%u",i); def(key,_p.watch[i],sizeof(_p.watch[i])); }
		for (unsigned i=0;i<8;++i) {
			snprintf(key,sizeof(key),"sender%u",i); PacketFilterRuleJson sender(_p.senders[i]); def(key,sender);
			snprintf(key,sizeof(key),"text%u",i); PacketFilterRuleJson text(_p.texts[i]); def(key,text);
			snprintf(key,sizeof(key),"path%u",i); PacketFilterPrefixJson path(_p.paths[i]); def(key,path);
		}
	}
public: explicit PacketFilterJson(PacketFilterPrefs &p):_p(p) {}
};

#endif

class ZcCommonJson : public ConfigSerializer {
	RadioCheckpointJson _recovery;
protected:
	NodePrefs *_p;

	void structure() override
	{
		def("radio_good", _recovery);
		def("pingbot", _p->pingbot);
		def("pingbot_nick", _p->pingbot_nick, sizeof(_p->pingbot_nick));
		def("spingbot", _p->spingbot);
		def("antenna_stats", _p->antenna_stats);
		def("filter_1byte", _p->forward_filters.one_byte);
		def("filter_data", _p->forward_filters.data);
		def("filter_public", _p->forward_filters.public_channel);
		def("wardriving", _p->forward_filters.wardriving);
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
		PacketFilterJson packet_filter(_p->packet_filter); def("packet_filter",packet_filter);
#endif
		def("power_budget", _p->adaptive_power);
		def("immune", _p->immune);
		def("winter", _p->winter);
		def("winter_auto", _p->winter_auto);
		def("leds_off", _p->leds_disabled);
		def("leds_radio", _p->leds_radio_mode);
		def("leds_hb", _p->leds_hb_mode);
		def("leds_brightness", _p->led_brightness);
		def("rx_dc", _p->rx_duty_cycle);
		def("rxps_level", _p->rxps.level);
		def("rxps_pre", _p->rxps.preamble);
		def("rxps_rx", _p->rxps.rx_us);
		def("rxps_sleep", _p->rxps.sleep_us);
		def("mts", _p->meshtimesync);
		def("cad_auto", _p->cad_auto);
		def("cad_off", _p->cad_offset);
		def("cad_base", _p->cad_base);
		def("probe_int", _p->probe_interval);
		def("busycap", _p->cad_busycap);
		def("cad_ceil", _p->cad_ceiling);
		def("xsf", (void *)_p->extra_sf, EXTRA_SF_MAX);
		def("disp_rot", _p->display_rotate);
		def("in_rot", _p->input_rotate);
		def("pwr_sav_set", _p->powersaving_set);
		def("gps_stby", _p->gps_standby_max);
	}

public:
	explicit ZcCommonJson(NodePrefs *p) : _recovery(&p->radio_checkpoint), _p(p) {}
};

/* ── Companion: upstream examples/companion_radio/NodePrefs.h ──────── */

class RepeatDisableJson : public ConfigSerializer {
protected:
	void structure() override { def("disable", disable); }

public:
	uint8_t disable = 1;
};

class CompJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("auto_max", _p->autoadd_max_hops);
		def("defs_nm", _p->default_scope_name, sizeof(_p->default_scope_name));
		def("defs_key", (void *)_p->default_scope_key, sizeof(_p->default_scope_key));
		def("pin", _p->ble_pin);
		def("ble_name", _p->ble_name, sizeof(_p->ble_name));
		def("buzz_q", _p->buzzer_quiet);
		def("auto_add", _p->autoadd_config);
		def("man_add", _p->manual_add_contacts);
		def("tel_base", _p->telemetry_mode_base);
		def("tel_loc", _p->telemetry_mode_loc);
		def("tel_env", _p->telemetry_mode_env);
		def("tz_offset", _p->tz_offset);
	}

public:
	explicit CompJson(NodePrefs *p) : _p(p) {}
};

class WifiJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("ssid", _p->wifi_ssid, sizeof(_p->wifi_ssid));
		def("pwd", _p->wifi_pwd, sizeof(_p->wifi_pwd));
		def("enabled", _p->wifi_enabled);
	}

public:
	explicit WifiJson(NodePrefs *p) : _p(p) {}
};

class PrivacyZoneJson : public ConfigSerializer {
	PrivacyZone *_z;
protected:
	void structure() override {
		def("name", _z->name, sizeof(_z->name));
		def("lat_e6", _z->lat_e6); def("lon_e6", _z->lon_e6);
		def("radius", _z->radius_m);
	}
public:
	explicit PrivacyZoneJson(PrivacyZone *z) : _z(z) {}
};

class PrivacyJson : public ConfigSerializer {
	PrivacyPrefs *_p;
	PrivacyZoneJson _z0, _z1, _z2, _z3;
protected:
	void structure() override {
		def("zone0", _z0); def("zone1", _z1); def("zone2", _z2); def("zone3", _z3);
		def("fuzz", _p->fuzz_m); def("precision", _p->precision_m);
		def("movement", _p->movement_m); def("delay", _p->delay_s);
		def("schedule", _p->schedule); def("start", _p->start_min); def("end", _p->end_min);
		def("hold", _p->recovery_hold);
	}
public:
	explicit PrivacyJson(PrivacyPrefs *p) : _p(p), _z0(&p->zones[0]),
		_z1(&p->zones[1]), _z2(&p->zones[2]), _z3(&p->zones[3]) {}
};

class ZcCompanionJson : public ZcCommonJson {
	PrivacyJson _privacy;
protected:
	void structure() override
	{
		ZcCommonJson::structure();
		def("privacy", _privacy);
		def("ble_off", _p->ble_disabled);
		def("bright", _p->display_brightness);
		def("wake", _p->wake_on_msg);
		def("scr_off", _p->screen_off_secs);
		def("auto_off_mv", _p->auto_shutdown_mv);
		def("aoff_set", _p->auto_shutdown_set);
		def("vc_en", _p->v_contact_enabled);
		def("vc_flags", _p->v_contact_flags);
		def("vbat_mv", _p->v_battery_alert_mv);
		def("adc_mult", _p->adc_multiplier);
		def("pwr_sav_en", _p->powersaving_enabled);
		def("og_home", _p->offgrid_home_freq);
	}

public:
	explicit ZcCompanionJson(NodePrefs *p) : ZcCommonJson(p), _privacy(&p->privacy) {}
};

class CompanionJson : public ConfigSerializer {
	NodePrefs *_p;
	RadioJson _radio;
	GpsJson _gps;
	RepeatDisableJson _repeat;
	CompJson _comp;
	WifiJson _wifi;
	ZcCompanionJson _zc;

protected:
	void structure() override
	{
		def("name", _p->node_name, sizeof(_p->node_name));
		def("lat", _p->node_lat);
		def("lon", _p->node_lon);
		def("radio", _radio);
		def("gps", _gps);
		def("repeat", _repeat);
		def("comp", _comp);
		def("wifi", _wifi);
		def("zc", _zc);
	}

public:
	explicit CompanionJson(NodePrefs *p)
		: _p(p), _radio(p), _gps(p), _comp(p), _wifi(p), _zc(p)
	{
		/* upstream: repeat.disable; ours: client_repeat (1 = forward) */
		_repeat.disable = p->client_repeat ? 0 : 1;
	}

	bool save(Stream &s) { return saveSerial(s); }
	bool load(Stream &s)
	{
		bool ok = loadSerial(s);

		_p->client_repeat = _repeat.disable ? 0 : 1;
		return ok;
	}
};

/* ── Servers: upstream helpers/CommonCLI.h ──────────────────────────── */

class RepeatJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("disable", _p->disable_fwd);
		def("f_max", _p->flood_max);
		def("f_max_uns", _p->flood_max_unscoped);
		def("f_max_adv", _p->flood_max_advert);
		def("loop", _p->loop_detect);
	}

public:
	explicit RepeatJson(NodePrefs *p) : _p(p) {}
};

class RoomJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override { def("rd_only", _p->allow_read_only); }

public:
	explicit RoomJson(NodePrefs *p) : _p(p) {}
};

class PowerJson : public ConfigSerializer {
	NodePrefs *_p;

protected:
	void structure() override
	{
		def("adc_mult", _p->adc_multiplier);
		def("pwr_sav_en", _p->powersaving_enabled);
	}

public:
	explicit PowerJson(NodePrefs *p) : _p(p) {}
};

class ZcServerJson : public ZcCommonJson {
protected:
	void structure() override
	{
		ZcCommonJson::structure();
		def("tz_offset", _p->tz_offset);
		def("backoff", _p->backoff_multiplier);
		def("adaptive_adv", _p->adaptive_advert);
		def("repeat_all", _p->repeat_all);
		def("disc_ts", _p->discovery_mod_timestamp);
		def("gps_set", _p->gps_enabled_set);
		def("twin", _p->twin_guard);
		if (_p->uplink_creds) {
			MqttConfigJson uplink(_p->uplink_creds);
			def("uplink", uplink);
		}
	}

public:
	explicit ZcServerJson(NodePrefs *p) : ZcCommonJson(p) {}
};

class ServerJson : public ConfigSerializer {
	NodePrefs *_p;
	RadioJson _radio;
	GpsJson _gps;
	RepeatJson _repeat;
	RoomJson _room;
	PowerJson _power;
	ZcServerJson _zc;

protected:
	void structure() override
	{
		def("name", _p->node_name, sizeof(_p->node_name));
		def("pass", _p->password, sizeof(_p->password));
		def("guest", _p->guest_password, sizeof(_p->guest_password));
		def("owner", _p->owner_info, sizeof(_p->owner_info));
		def("adv_int", _p->advert_interval);
		def("f_adv_int", _p->flood_advert_interval);
		def("lat", _p->node_lat);
		def("lon", _p->node_lon);
		def("radio", _radio);
		def("gps", _gps);
		def("repeat", _repeat);
		def("room", _room);
		def("power", _power);
		def("zc", _zc);
	}

public:
	explicit ServerJson(NodePrefs *p)
		: _p(p), _radio(p), _gps(p), _repeat(p), _room(p), _power(p), _zc(p) {}

	bool save(Stream &s) { return saveSerial(s); }
	bool load(Stream &s) { return loadSerial(s); }
};

void saneRadio(NodePrefs &p)
{
	if (p.freq < ZC_RADIO_FREQ_MIN_MHZ || p.freq > ZC_RADIO_FREQ_MAX_MHZ ||
	    p.sf < 5 || p.sf > 12 ||
	    p.bw < ZC_RADIO_BW_MIN_KHZ || p.bw > ZC_RADIO_BW_MAX_KHZ) {
		p.freq = mesh::LoRaConfig::FREQ_MHZ;
		p.bw = mesh::LoRaConfig::BANDWIDTH_KHZ;
		p.sf = mesh::LoRaConfig::SPREADING_FACTOR;
		p.cr = mesh::LoRaConfig::CODING_RATE;
		p.tx_power_dbm = mesh::LoRaConfig::TX_POWER_DBM;
	}
}

}  // namespace

/* Writing only reads the struct; the serializer API takes references. */

bool companionPrefsToJson(const NodePrefs &p, Stream &out)
{
	CompanionJson j(const_cast<NodePrefs *>(&p));

	return j.save(out);
}

bool serverPrefsToJson(const NodePrefs &p, Stream &out)
{
	ServerJson j(const_cast<NodePrefs *>(&p));

	return j.save(out);
}

bool companionPrefsFromJson(NodePrefs &p, Stream &in)
{
	NodePrefs t = p;
	CompanionJson j(&t);

	/* Absent keys keep the caller's value: clear the marker first, so a file
	 * from before it existed is recognised (NodePrefs.h). */
	t.auto_shutdown_set = 0;
	t.powersaving_set = 0;
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	t.packet_filter.enabled = 0xFF; t.packet_filter.migrate_enabled = 0;
#endif
	if (!j.load(in)) {
		return false;
	}
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	if (t.packet_filter.enabled == 0xFF) packetFilterMigrate(t.packet_filter);
#endif
	auto_shutdown_upgrade(&t);
	powersaving_upgrade(&t);
	saneRadio(t);
	sanitizeNodePrefs(&t);
	p = t;
	return true;
}

bool serverPrefsFromJson(NodePrefs &p, Stream &in)
{
	NodePrefs t = p;
	ObserverCreds *uplink = nullptr;
	if (p.uplink_creds) {
		uplink = new ObserverCreds(*p.uplink_creds);
		if (!uplink) return false;
		t.uplink_creds = uplink;
	}
	ServerJson j(&t);

	/* Absent keys keep the caller's value, so clear the marker first: a
	 * file from before it existed was written by firmware that ran the GPS
	 * regardless of gps.en, and keeps doing so (NodePrefs.h). */
	t.gps_enabled_set = 0;
	t.powersaving_set = 0;
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	t.packet_filter.enabled = 0xFF; t.packet_filter.migrate_enabled = 0;
#endif
	if (!j.load(in)) {
		delete uplink;
		return false;
	}
#if defined(CONFIG_ZEPHCORE_PACKET_FILTER)
	if (t.packet_filter.enabled == 0xFF) packetFilterMigrate(t.packet_filter);
#endif
	if (!t.gps_enabled_set) {
		t.gps_enabled = 1;
		t.gps_enabled_set = 1;
	}
	powersaving_upgrade(&t);
	saneRadio(t);
	sanitizeNodePrefs(&t);
	if (uplink) *p.uplink_creds = *uplink;
	delete uplink;
	t.uplink_creds = p.uplink_creds;
	p = t;
	return true;
}

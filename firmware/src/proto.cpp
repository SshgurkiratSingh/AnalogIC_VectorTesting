#include "proto.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>

#if defined(ARDUINO)
#include <Arduino.h>
#endif

ProtocolDispatcher Proto;

// ============================================================================
// Micro-JSON Zero-Allocation Parser
// ============================================================================

static void skip_ws(const char*& p) {
    while (*p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        p++;
    }
}

static bool json_find_key(const char* json, const char* key, const char*& val_start, size_t& val_len, char& val_type) {
    if (!json || !key) return false;
    const char* p = json;
    skip_ws(p);
    if (*p != '{') return false;
    p++;

    size_t klen = strlen(key);

    while (*p && *p != '}') {
        skip_ws(p);
        if (*p == '"') {
            p++;
            const char* kstart = p;
            while (*p && *p != '"') p++;
            if (*p != '"') return false;
            size_t found_len = p - kstart;
            p++; // skip closing quote

            skip_ws(p);
            if (*p != ':') return false;
            p++; // skip ':'
            skip_ws(p);

            bool is_target = (found_len == klen && strncmp(kstart, key, klen) == 0);

            if (*p == '"') {
                // String value
                p++;
                const char* vstart = p;
                while (*p && *p != '"') p++;
                if (*p != '"') return false;
                if (is_target) {
                    val_start = vstart;
                    val_len = p - vstart;
                    val_type = 's';
                    return true;
                }
                p++; // skip quote
            } else if (*p == 't' || *p == 'f') {
                // Boolean
                const char* vstart = p;
                while (*p && isalpha(static_cast<unsigned char>(*p))) p++;
                if (is_target) {
                    val_start = vstart;
                    val_len = p - vstart;
                    val_type = 'b';
                    return true;
                }
            } else if (*p == 'n') {
                // null
                const char* vstart = p;
                while (*p && isalpha(static_cast<unsigned char>(*p))) p++;
                if (is_target) {
                    val_start = vstart;
                    val_len = p - vstart;
                    val_type = '0';
                    return true;
                }
            } else if (*p == '-' || (*p >= '0' && *p <= '9')) {
                // Number
                const char* vstart = p;
                while (*p && (*p == '-' || *p == '+' || *p == '.' || (*p >= '0' && *p <= '9') || *p == 'e' || *p == 'E')) {
                    p++;
                }
                if (is_target) {
                    val_start = vstart;
                    val_len = p - vstart;
                    val_type = 'n';
                    return true;
                }
            } else {
                // Skip unknown value until next delimiter
                while (*p && *p != ',' && *p != '}') p++;
            }

            skip_ws(p);
            if (*p == ',') p++;
        } else {
            p++;
        }
    }
    return false;
}

static bool json_get_str(const char* json, const char* key, char* dest, size_t max_dest) {
    const char* vs = nullptr;
    size_t vl = 0;
    char vt = 0;
    if (!json_find_key(json, key, vs, vl, vt) || vt != 's') return false;
    size_t copy_len = (vl < max_dest - 1) ? vl : (max_dest - 1);
    memcpy(dest, vs, copy_len);
    dest[copy_len] = '\0';
    return true;
}

static bool json_get_int(const char* json, const char* key, int32_t& dest) {
    const char* vs = nullptr;
    size_t vl = 0;
    char vt = 0;
    if (!json_find_key(json, key, vs, vl, vt) || vt != 'n') return false;
    char tmp[32];
    size_t copy_len = (vl < sizeof(tmp) - 1) ? vl : (sizeof(tmp) - 1);
    memcpy(tmp, vs, copy_len);
    tmp[copy_len] = '\0';
    dest = strtol(tmp, nullptr, 10);
    return true;
}

static bool json_get_float(const char* json, const char* key, float& dest) {
    const char* vs = nullptr;
    size_t vl = 0;
    char vt = 0;
    if (!json_find_key(json, key, vs, vl, vt) || vt != 'n') return false;
    char tmp[32];
    size_t copy_len = (vl < sizeof(tmp) - 1) ? vl : (sizeof(tmp) - 1);
    memcpy(tmp, vs, copy_len);
    tmp[copy_len] = '\0';
    dest = static_cast<float>(strtod(tmp, nullptr));
    return true;
}

static bool json_get_bool(const char* json, const char* key, bool& dest) {
    const char* vs = nullptr;
    size_t vl = 0;
    char vt = 0;
    if (!json_find_key(json, key, vs, vl, vt) || vt != 'b') return false;
    if (vl >= 4 && strncmp(vs, "true", 4) == 0) {
        dest = true;
        return true;
    }
    if (vl >= 5 && strncmp(vs, "false", 5) == 0) {
        dest = false;
        return true;
    }
    return false;
}

// ============================================================================
// ProtocolDispatcher Implementation
// ============================================================================

ProtocolDispatcher::ProtocolDispatcher()
    : _tx_callback(nullptr),
      _streaming_enabled(false),
      _stream_interval_ms(200),
      _last_stream_ms(0),
      _custom_a_val(0),
      _custom_b_val(0),
      _custom_b_is_pwm(false) {
}

void ProtocolDispatcher::init(TxCallback tx_cb) {
    _tx_callback = tx_cb;
    _streaming_enabled = false;
    _stream_interval_ms = 200;
    _last_stream_ms = 0;
    _custom_a_val = 0;
    _custom_b_val = 0;
    _custom_b_is_pwm = false;

#if defined(ARDUINO)
    pinMode(PIN_CUSTOM_SIG_A, OUTPUT);
    digitalWrite(PIN_CUSTOM_SIG_A, LOW);
    pinMode(PIN_CUSTOM_SIG_B, OUTPUT);
    digitalWrite(PIN_CUSTOM_SIG_B, LOW);
#endif
}

void ProtocolDispatcher::send_line(const char* line) {
    if (_tx_callback) {
        _tx_callback(line);
    }
#if defined(ARDUINO)
    Serial.println(line);
    Serial3.println(line);
#endif
}

void ProtocolDispatcher::set_streaming(bool enable, uint8_t rate_hz) {
    _streaming_enabled = enable;
    if (rate_hz < 1) rate_hz = 1;
    if (rate_hz > 20) rate_hz = 20;
    _stream_interval_ms = 1000 / rate_hz;
}

size_t ProtocolDispatcher::format_error(char* buf, size_t max_len, const char* code, const char* msg) {
    return snprintf(buf, max_len, "{\"status\":\"error\",\"code\":\"%s\",\"msg\":\"%s\"}", code, msg);
}

size_t ProtocolDispatcher::format_frame(char* buf, size_t max_len, uint32_t timestamp_ms) {
    AdcSampleResult r0 = AdcEngine.read_channel(0, 4);
    AdcSampleResult r1 = AdcEngine.read_channel(1, 4);
    AdcSampleResult r2 = AdcEngine.read_channel(2, 4);

    const MuxCodes& c = Modes.get_codes();
    bool ain3_safe = (c.fbRoute == 1); // Negative feedback is safe
    AdcSampleResult r3;
    r3.voltage = 0.0f;
    r3.valid = false;
    if (ain3_safe) {
        r3 = AdcEngine.read_channel(3, 4);
    }

    // Output voltage reconstruction from AIN0 divider (R_out + 10k)
    float r_out = PROGMEM_OUT_MEAS_TAPS[c.outMeas & 0x07] + MUX_RON_OHMS_DEFAULT;
    float vout = r0.voltage * (r_out + GROUND_RESISTOR_OHMS) / GROUND_RESISTOR_OHMS;

    uint8_t flags = 0;
    if (vout > OPAMP_VSAT_POS_DEFAULT || vout < OPAMP_VSAT_NEG_DEFAULT) flags |= FrameFlags::SATURATED;
    if (!ain3_safe) flags |= FrameFlags::AIN3_SUPPRESSED;
    if (Safety.has_fault()) flags |= FrameFlags::FAULT_ACTIVE;

    if (ain3_safe) {
        return snprintf(buf, max_len,
            "{\"event\":\"frame\",\"ts\":%lu,\"ain0\":%.3f,\"ain1\":%.3f,\"ain2\":%.3f,\"ain3\":%.3f,\"vout\":%.2f,\"flags\":%u}",
            static_cast<unsigned long>(timestamp_ms), r0.voltage, r1.voltage, r2.voltage, r3.voltage, vout, flags);
    } else {
        return snprintf(buf, max_len,
            "{\"event\":\"frame\",\"ts\":%lu,\"ain0\":%.3f,\"ain1\":%.3f,\"ain2\":%.3f,\"ain3\":null,\"vout\":%.2f,\"flags\":%u}",
            static_cast<unsigned long>(timestamp_ms), r0.voltage, r1.voltage, r2.voltage, vout, flags);
    }
}

size_t ProtocolDispatcher::format_fault(char* buf, size_t max_len, const char* code, const char* msg) {
    return snprintf(buf, max_len, "{\"event\":\"fault\",\"code\":\"%s\",\"msg\":\"%s\"}", code, msg);
}

size_t ProtocolDispatcher::format_sweep_pt(char* buf, size_t max_len, uint8_t step, float vin, float vout, float pred_vout, bool saturated) {
    return snprintf(buf, max_len,
        "{\"event\":\"sweep_pt\",\"step\":%u,\"vin\":%.3f,\"vout\":%.2f,\"pred\":%.2f,\"sat\":%s}",
        step, vin, vout, pred_vout, saturated ? "true" : "false");
}

void ProtocolDispatcher::poll(uint32_t now_ms) {
    Safety.poll_watchdog(now_ms);

    if (_streaming_enabled && !Safety.is_safe()) {
        if (now_ms - _last_stream_ms >= _stream_interval_ms) {
            _last_stream_ms = now_ms;
            char frame_buf[MAX_LINE_BUFFER];
            format_frame(frame_buf, sizeof(frame_buf), now_ms);
            send_line(frame_buf);
        }
    }
}

static bool str_eq_ci(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower(static_cast<unsigned char>(*a)) != tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

bool ProtocolDispatcher::process_line(const char* input_line, char* out_buf, size_t max_out) {
    if (!input_line || !out_buf || max_out == 0) return false;

    const char* p = input_line;
    skip_ws(p);
    if (*p == '\0') return false; // Empty line

    if (*p != '{') {
        format_error(out_buf, max_out, ERR_BAD_JSON, "Line must be a JSON object starting with '{'");
        return true;
    }

    char cmd[32];
    if (!json_get_str(input_line, "cmd", cmd, sizeof(cmd))) {
        format_error(out_buf, max_out, ERR_BAD_PARAM, "Missing 'cmd' string field");
        return true;
    }

    if (str_eq_ci(cmd, "hello")) {
        return handle_hello(out_buf, max_out);
    } else if (str_eq_ci(cmd, "get_status") || str_eq_ci(cmd, "read_adc")) {
        return handle_get_status(out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_mode")) {
        return handle_set_mode(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_source")) {
        return handle_set_source(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_tap") || str_eq_ci(cmd, "manual_route")) {
        return handle_set_tap(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_gain") || str_eq_ci(cmd, "test_gain")) {
        return handle_set_gain(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_custom")) {
        return handle_set_custom(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "set_ads")) {
        return handle_set_ads(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "stream")) {
        return handle_stream(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "sweep") || str_eq_ci(cmd, "start_sweep")) {
        return handle_sweep(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "safe") || str_eq_ci(cmd, "idle")) {
        return handle_safe(out_buf, max_out);
    } else if (str_eq_ci(cmd, "calib") || str_eq_ci(cmd, "calibrate")) {
        return handle_calib(input_line, out_buf, max_out);
    } else if (str_eq_ci(cmd, "ping")) {
        return handle_ping(out_buf, max_out);
    }

    format_error(out_buf, max_out, ERR_UNKNOWN_CMD, "Unrecognized command");
    return true;
}

// ----------------------------------------------------------------------------
// Command Handlers
// ----------------------------------------------------------------------------

bool ProtocolDispatcher::handle_hello(char* out, size_t max_out) {
    snprintf(out, max_out,
        "{\"status\":\"ok\",\"firmware\":\"%s\",\"proto\":%u,\"ads_addr\":%u,\"safe\":%s}",
        FIRMWARE_VERSION, PROTOCOL_VERSION, AdcEngine.get_address(), Safety.is_safe() ? "true" : "false");
    return true;
}

bool ProtocolDispatcher::handle_get_status(char* out, size_t max_out) {
    AdcSampleResult r0 = AdcEngine.read_channel(0, 4);
    AdcSampleResult r1 = AdcEngine.read_channel(1, 4);
    AdcSampleResult r2 = AdcEngine.read_channel(2, 4);

    const MuxCodes& c = Modes.get_codes();
    bool ain3_safe = (c.fbRoute == 1);
    AdcSampleResult r3;
    r3.voltage = 0.0f;
    if (ain3_safe) {
        r3 = AdcEngine.read_channel(3, 4);
    }

    float r_out = PROGMEM_OUT_MEAS_TAPS[c.outMeas & 0x07] + MUX_RON_OHMS_DEFAULT;
    float vout = r0.voltage * (r_out + GROUND_RESISTOR_OHMS) / GROUND_RESISTOR_OHMS;

    const char* fault = Safety.get_fault_code();

    if (ain3_safe) {
        snprintf(out, max_out,
            "{\"status\":\"ok\",\"mode\":\"%s\",\"safe\":%s,\"fault\":%s%s%s,"
            "\"codes\":{\"sA\":%u,\"lA\":%u,\"sB\":%u,\"lB\":%u,\"om\":%u,\"fr\":%u,\"frs\":%u},"
            "\"v\":{\"a0\":%.3f,\"a1\":%.3f,\"a2\":%.3f,\"a3\":%.3f,\"vo\":%.2f}}",
            Modes.get_mode_name(),
            Safety.is_safe() ? "true" : "false",
            fault ? "\"" : "", fault ? fault : "null", fault ? "\"" : "",
            c.srcA, c.lvlA, c.srcB, c.lvlB, c.outMeas, c.fbRoute, c.fbRes,
            r0.voltage, r1.voltage, r2.voltage, r3.voltage, vout);
    } else {
        snprintf(out, max_out,
            "{\"status\":\"ok\",\"mode\":\"%s\",\"safe\":%s,\"fault\":%s%s%s,"
            "\"codes\":{\"sA\":%u,\"lA\":%u,\"sB\":%u,\"lB\":%u,\"om\":%u,\"fr\":%u,\"frs\":%u},"
            "\"v\":{\"a0\":%.3f,\"a1\":%.3f,\"a2\":%.3f,\"a3\":null,\"vo\":%.2f}}",
            Modes.get_mode_name(),
            Safety.is_safe() ? "true" : "false",
            fault ? "\"" : "", fault ? fault : "null", fault ? "\"" : "",
            c.srcA, c.lvlA, c.srcB, c.lvlB, c.outMeas, c.fbRoute, c.fbRes,
            r0.voltage, r1.voltage, r2.voltage, vout);
    }
    return true;
}

bool ProtocolDispatcher::handle_set_mode(const char* json, char* out, size_t max_out) {
    char mode_str[32];
    if (!json_get_str(json, "mode", mode_str, sizeof(mode_str))) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'mode' field");
        return true;
    }

    if (str_eq_ci(mode_str, "idle") || str_eq_ci(mode_str, "safe")) {
        return handle_safe(out, max_out);
    }

    if (!Modes.set_mode_by_name(mode_str)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Invalid operational mode name or configuration rejected by safety");
        return true;
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"mode\":\"%s\",\"safe\":false}", Modes.get_mode_name());
    return true;
}

bool ProtocolDispatcher::handle_set_source(const char* json, char* out, size_t max_out) {
    char ch_str[8];
    int32_t src = 0, lvl = 0;
    if (!json_get_str(json, "channel", ch_str, sizeof(ch_str))) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'channel' ('A' or 'B')");
        return true;
    }
    if (!json_get_int(json, "source", src) || !json_get_int(json, "level", lvl)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'source' or 'level' integer codes");
        return true;
    }

    if (src < 0 || src > 7 || lvl < 0 || lvl > 7) {
        format_error(out, max_out, ERR_BAD_PARAM, "Channel code must be between 0 and 7");
        return true;
    }

    if (!Modes.set_source(ch_str[0], static_cast<uint8_t>(src), static_cast<uint8_t>(lvl))) {
        format_error(out, max_out, ERR_UNSAFE_COMBO, "Source configuration rejected by safety validator");
        return true;
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"channel\":\"%c\",\"source\":%ld,\"level\":%ld}", ch_str[0], static_cast<long>(src), static_cast<long>(lvl));
    return true;
}

bool ProtocolDispatcher::handle_set_tap(const char* json, char* out, size_t max_out) {
    char mux_str[16];
    int32_t ch = 0;
    bool has_ch = json_get_int(json, "channel", ch) || json_get_int(json, "ch", ch);
    if (!json_get_str(json, "mux", mux_str, sizeof(mux_str)) || !has_ch) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'mux' or 'channel'/'ch'");
        return true;
    }
    if (ch < 0 || ch > 7) {
        format_error(out, max_out, ERR_BAD_PARAM, "Channel index must be 0..7");
        return true;
    }

    if (!Modes.set_tap(mux_str, static_cast<uint8_t>(ch))) {
        format_error(out, max_out, ERR_UNSAFE_COMBO, "Tap selection rejected by safety validator");
        return true;
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"mux\":\"%s\",\"channel\":%ld}", mux_str, static_cast<long>(ch));
    return true;
}

bool ProtocolDispatcher::handle_set_gain(const char* json, char* out, size_t max_out) {
    float gain = 0.0f;
    if (!json_get_float(json, "gain", gain)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'gain' float value");
        return true;
    }

    GainSearchResult res;
    if (!Modes.apply_gain(gain, res)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Gain search unavailable for current mode or target unreachable");
        return true;
    }

    snprintf(out, max_out,
        "{\"status\":\"ok\",\"target\":%.2f,\"actual\":%.2f,\"error_pct\":%.1f,\"lvl\":%u,\"fb\":%u,\"sat\":%s}",
        res.target_gain, res.actual_gain, res.error_percent, res.lvl_tap, res.fb_tap, res.will_saturate ? "true" : "false");
    return true;
}

bool ProtocolDispatcher::handle_set_custom(const char* json, char* out, size_t max_out) {
    char pin_str[8];
    char mode_str[16];
    int32_t val = 0;

    if (!json_get_str(json, "pin", pin_str, sizeof(pin_str)) ||
        !json_get_str(json, "mode", mode_str, sizeof(mode_str)) ||
        !json_get_int(json, "value", val)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'pin', 'mode', or 'value'");
        return true;
    }

    char pin = toupper(static_cast<unsigned char>(pin_str[0]));
    if (pin == 'A') {
        if (strcmp(mode_str, "pwm") == 0) {
            format_error(out, max_out, ERR_NO_PWM_ON_PIN, "Custom A (D17) does not support PWM (digital only)");
            return true;
        }
        _custom_a_val = (val != 0) ? 1 : 0;
#if defined(ARDUINO)
        digitalWrite(PIN_CUSTOM_SIG_A, _custom_a_val ? HIGH : LOW);
#endif
    } else if (pin == 'B') {
        if (strcmp(mode_str, "pwm") == 0) {
            _custom_b_is_pwm = true;
            _custom_b_val = (val < 0) ? 0 : ((val > 255) ? 255 : static_cast<uint8_t>(val));
#if defined(ARDUINO)
            analogWrite(PIN_CUSTOM_SIG_B, _custom_b_val);
#endif
        } else {
            _custom_b_is_pwm = false;
            _custom_b_val = (val != 0) ? 1 : 0;
#if defined(ARDUINO)
            digitalWrite(PIN_CUSTOM_SIG_B, _custom_b_val ? HIGH : LOW);
#endif
        }
    } else {
        format_error(out, max_out, ERR_BAD_PARAM, "Pin must be 'A' or 'B'");
        return true;
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"pin\":\"%c\",\"mode\":\"%s\",\"val\":%ld}", pin, mode_str, static_cast<long>(val));
    return true;
}

bool ProtocolDispatcher::handle_set_ads(const char* json, char* out, size_t max_out) {
    char pga_str[16];
    int32_t sps = 0;

    if (json_get_str(json, "pga", pga_str, sizeof(pga_str))) {
        if (strcmp(pga_str, "6.144V") == 0) AdcEngine.set_pga(AdsPga::FS_6_144V);
        else if (strcmp(pga_str, "4.096V") == 0) AdcEngine.set_pga(AdsPga::FS_4_096V);
        else if (strcmp(pga_str, "2.048V") == 0) AdcEngine.set_pga(AdsPga::FS_2_048V);
        else if (strcmp(pga_str, "1.024V") == 0) AdcEngine.set_pga(AdsPga::FS_1_024V);
        else if (strcmp(pga_str, "0.512V") == 0) AdcEngine.set_pga(AdsPga::FS_0_512V);
        else if (strcmp(pga_str, "0.256V") == 0) AdcEngine.set_pga(AdsPga::FS_0_256V);
    }

    if (json_get_int(json, "sps", sps)) {
        if (sps == 8) AdcEngine.set_data_rate(AdsDataRate::SPS_8);
        else if (sps == 16) AdcEngine.set_data_rate(AdsDataRate::SPS_16);
        else if (sps == 32) AdcEngine.set_data_rate(AdsDataRate::SPS_32);
        else if (sps == 64) AdcEngine.set_data_rate(AdsDataRate::SPS_64);
        else if (sps == 128) AdcEngine.set_data_rate(AdsDataRate::SPS_128);
        else if (sps == 250) AdcEngine.set_data_rate(AdsDataRate::SPS_250);
        else if (sps == 475) AdcEngine.set_data_rate(AdsDataRate::SPS_475);
        else if (sps == 860) AdcEngine.set_data_rate(AdsDataRate::SPS_860);
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"pga\":\"configured\",\"sps\":%ld}", static_cast<long>(sps));
    return true;
}

bool ProtocolDispatcher::handle_stream(const char* json, char* out, size_t max_out) {
    bool en = false;
    if (!json_get_bool(json, "enabled", en)) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'enabled' boolean");
        return true;
    }

    int32_t rate_hz = 5;
    json_get_int(json, "rate_hz", rate_hz);

    set_streaming(en, static_cast<uint8_t>(rate_hz));
    snprintf(out, max_out, "{\"status\":\"ok\",\"streaming\":%s,\"rate_hz\":%ld}", en ? "true" : "false", static_cast<long>(rate_hz));
    return true;
}

bool ProtocolDispatcher::handle_sweep(const char* json, char* out, size_t max_out) {
    int32_t start_lvl = 0;
    int32_t end_lvl = 7;
    int32_t step_ms = 50;

    json_get_int(json, "start_lvl", start_lvl);
    json_get_int(json, "end_lvl", end_lvl);
    json_get_int(json, "step_ms", step_ms);

    if (start_lvl < 0) start_lvl = 0;
    if (end_lvl > 7) end_lvl = 7;
    if (step_ms < 10) step_ms = 10;

    CircuitParameters params = get_default_circuit_parameters();
    uint8_t points_sent = 0;

    CircuitMode cur_mode = Modes.get_mode();
    bool sweep_channel_a = (cur_mode == CircuitMode::NON_INVERTING || cur_mode == CircuitMode::FOLLOWER);

    for (int lvl = start_lvl; lvl <= end_lvl; ++lvl) {
        if (sweep_channel_a) {
            Modes.set_source('A', Modes.get_codes().srcA, static_cast<uint8_t>(lvl));
        } else {
            Modes.set_source('B', Modes.get_codes().srcB, static_cast<uint8_t>(lvl));
        }

#if defined(ARDUINO)
        delay(step_ms);
#endif

        AdcSampleResult r0 = AdcEngine.read_channel(0, 4);
        AdcSampleResult r1 = AdcEngine.read_channel(1, 4);
        AdcSampleResult r2 = AdcEngine.read_channel(2, 4);

        float vin = sweep_channel_a ? r1.voltage : r2.voltage;
        const MuxCodes& c = Modes.get_codes();
        float r_out = PROGMEM_OUT_MEAS_TAPS[c.outMeas & 0x07] + MUX_RON_OHMS_DEFAULT;
        float vout = r0.voltage * (r_out + GROUND_RESISTOR_OHMS) / GROUND_RESISTOR_OHMS;

        ModelOutput model_res = solve_circuit(c, r1.voltage, r2.voltage, params);

        char pt_buf[MAX_LINE_BUFFER];
        format_sweep_pt(pt_buf, sizeof(pt_buf), static_cast<uint8_t>(lvl), vin, vout, model_res.vout, model_res.saturated);
        send_line(pt_buf);
        points_sent++;
    }

    snprintf(out, max_out, "{\"status\":\"ok\",\"points\":%u}", points_sent);
    return true;
}

bool ProtocolDispatcher::handle_safe(char* out, size_t max_out) {
    Safety.trigger_safe_state("USER_REQUEST");
    snprintf(out, max_out, "{\"status\":\"ok\",\"safe\":true}");
    return true;
}

bool ProtocolDispatcher::handle_calib(const char* json, char* out, size_t max_out) {
    char action[16];
    if (!json_get_str(json, "action", action, sizeof(action))) {
        format_error(out, max_out, ERR_BAD_PARAM, "Missing 'action' ('read', 'save', 'reset')");
        return true;
    }

    if (strcmp(action, "read") == 0) {
        snprintf(out, max_out,
            "{\"status\":\"ok\",\"valid\":%s,\"g0\":%.4f,\"g1\":%.4f,\"g2\":%.4f,\"g3\":%.4f,"
            "\"o0\":%.4f,\"o1\":%.4f,\"o2\":%.4f,\"o3\":%.4f}",
            CalibEngine.is_valid() ? "true" : "false",
            CalibEngine.record.payload.ain_gain[0],
            CalibEngine.record.payload.ain_gain[1],
            CalibEngine.record.payload.ain_gain[2],
            CalibEngine.record.payload.ain_gain[3],
            CalibEngine.record.payload.ain_offset_v[0],
            CalibEngine.record.payload.ain_offset_v[1],
            CalibEngine.record.payload.ain_offset_v[2],
            CalibEngine.record.payload.ain_offset_v[3]);
        return true;
    } else if (strcmp(action, "save") == 0) {
        bool ok = CalibEngine.save();
        snprintf(out, max_out, "{\"status\":\"ok\",\"saved\":%s}", ok ? "true" : "false");
        return true;
    } else if (strcmp(action, "reset") == 0) {
        CalibEngine.reset_to_defaults();
        snprintf(out, max_out, "{\"status\":\"ok\",\"reset\":true}");
        return true;
    }

    format_error(out, max_out, ERR_BAD_PARAM, "Unknown calibration action");
    return true;
}

bool ProtocolDispatcher::handle_ping(char* out, size_t max_out) {
    Safety.feed_watchdog();
    snprintf(out, max_out, "{\"status\":\"ok\",\"pong\":true}");
    return true;
}

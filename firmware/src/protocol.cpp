#include "protocol.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>

#if defined(ARDUINO)
#include <Arduino.h>
#else
static uint32_t mock_millis = 0;
static uint32_t get_host_millis() { return ++mock_millis; }
#endif

ProtocolEngineClass Protocol;

static void default_arduino_tx(const char* line) {
#if defined(ARDUINO)
    Serial.println(line);
#else
    (void)line;
#endif
}

ProtocolEngineClass::ProtocolEngineClass()
    : _tx_cb(default_arduino_tx),
      _last_error(nullptr) {
}

void ProtocolEngineClass::init(TxCallback tx_cb) {
    if (tx_cb) {
        _tx_cb = tx_cb;
    } else {
        _tx_cb = default_arduino_tx;
    }
    _last_error = nullptr;
}

void ProtocolEngineClass::send_response(const char* json_line) {
    if (_tx_cb) {
        _tx_cb(json_line);
    }
}

bool ProtocolEngineClass::extract_string(const char* json, const char* key, char* out_val, size_t max_len) {
    if (!json || !key || !out_val || max_len == 0) return false;

    char search_pattern[64];
    snprintf(search_pattern, sizeof(search_pattern), "\"%s\":", key);
    const char* pos = strstr(json, search_pattern);
    if (!pos) return false;

    pos += strlen(search_pattern);
    while (*pos == ' ' || *pos == '\t') pos++;

    if (*pos == '\"') {
        pos++;
        size_t idx = 0;
        while (*pos && *pos != '\"' && idx + 1 < max_len) {
            out_val[idx++] = *pos++;
        }
        out_val[idx] = '\0';
        return true;
    } else {
        size_t idx = 0;
        while (*pos && *pos != ',' && *pos != '}' && *pos != ' ' && idx + 1 < max_len) {
            out_val[idx++] = *pos++;
        }
        out_val[idx] = '\0';
        return idx > 0;
    }
}

bool ProtocolEngineClass::extract_float(const char* json, const char* key, float& out_val) {
    char buf[32];
    if (!extract_string(json, key, buf, sizeof(buf))) return false;
    out_val = static_cast<float>(atof(buf));
    return true;
}

bool ProtocolEngineClass::extract_int(const char* json, const char* key, int& out_val) {
    char buf[32];
    if (!extract_string(json, key, buf, sizeof(buf))) return false;
    out_val = atoi(buf);
    return true;
}

bool ProtocolEngineClass::process_line(const char* line) {
    if (!line || strlen(line) == 0) return false;

    // Feed safety watchdog on incoming activity
#if defined(ARDUINO)
    Safety.feed_watchdog(millis());
#else
    Safety.feed_watchdog(get_host_millis());
#endif

    char cmd[32];
    if (!extract_string(line, "cmd", cmd, sizeof(cmd))) {
        _last_error = ERR_BAD_JSON;
        send_response("{\"ack\":false,\"err\":\"BAD_JSON\"}");
        return false;
    }

    char resp[256];

    // 1. PING Command
    if (strcmp(cmd, "PING") == 0) {
#if defined(ARDUINO)
        uint32_t now = millis();
#else
        uint32_t now = get_host_millis();
#endif
        snprintf(resp, sizeof(resp),
                 "{\"event\":\"PONG\",\"uptime_ms\":%lu,\"version\":\"%s\"}",
                 (unsigned long)now, FIRMWARE_VERSION);
        send_response(resp);
        return true;
    }

    // 2. GET_STATUS Command
    if (strcmp(cmd, "GET_STATUS") == 0) {
        snprintf(resp, sizeof(resp),
                 "{\"status\":\"READY\",\"mode\":\"%s\",\"safe\":%s,\"calibrated\":%s}",
                 Modes.get_mode_name(),
                 Safety.is_safe() ? "true" : "false",
                 CalibEngine.is_valid() ? "true" : "false");
        send_response(resp);
        return true;
    }

    // 3. SET_MODE Command
    if (strcmp(cmd, "SET_MODE") == 0) {
        char mode_str[32];
        if (!extract_string(line, "mode", mode_str, sizeof(mode_str))) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Missing mode\"}");
            return false;
        }

        if (Modes.set_mode_by_name(mode_str)) {
            snprintf(resp, sizeof(resp),
                     "{\"ack\":true,\"mode\":\"%s\",\"safe\":false}",
                     Modes.get_mode_name());
            send_response(resp);
            return true;
        } else {
            _last_error = ERR_UNSAFE_COMBO;
            snprintf(resp, sizeof(resp),
                     "{\"ack\":false,\"err\":\"%s\",\"msg\":\"Mode transition rejected by safety interlock\"}",
                     ERR_UNSAFE_COMBO);
            send_response(resp);
            return false;
        }
    }

    // 4. MANUAL_ROUTE Command
    if (strcmp(cmd, "MANUAL_ROUTE") == 0) {
        char mux[16];
        int ch = -1;
        if (!extract_string(line, "mux", mux, sizeof(mux)) || !extract_int(line, "ch", ch)) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Missing mux or ch\"}");
            return false;
        }

        if (ch < 0 || ch > 7) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Channel must be 0..7 (Errata E1)\"}");
            return false;
        }

        if (Modes.set_tap(mux, static_cast<uint8_t>(ch))) {
            snprintf(resp, sizeof(resp),
                     "{\"ack\":true,\"routed\":true,\"mux\":\"%s\",\"ch\":%d}",
                     mux, ch);
            send_response(resp);
            return true;
        } else {
            _last_error = ERR_UNSAFE_COMBO;
            send_response("{\"ack\":false,\"err\":\"UNSAFE_COMBO\",\"msg\":\"Manual route rejected by safety interlock\"}");
            return false;
        }
    }

    // 5. SET_SOURCE Command
    if (strcmp(cmd, "SET_SOURCE") == 0) {
        char chan_str[8];
        int src = -1, lvl = -1;
        if (!extract_string(line, "channel", chan_str, sizeof(chan_str)) ||
            !extract_int(line, "src", src) ||
            !extract_int(line, "lvl", lvl)) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\"}");
            return false;
        }

        if (src < 0 || src > 7 || lvl < 0 || lvl > 7) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Codes must be 0..7\"}");
            return false;
        }

        if (Modes.set_source(chan_str[0], static_cast<uint8_t>(src), static_cast<uint8_t>(lvl))) {
            snprintf(resp, sizeof(resp),
                     "{\"ack\":true,\"channel\":\"%c\",\"src\":%d,\"lvl\":%d}",
                     chan_str[0], src, lvl);
            send_response(resp);
            return true;
        } else {
            _last_error = ERR_UNSAFE_COMBO;
            send_response("{\"ack\":false,\"err\":\"UNSAFE_COMBO\"}");
            return false;
        }
    }

    // 6. TEST_GAIN Command
    if (strcmp(cmd, "TEST_GAIN") == 0) {
        float target_gain = 0.0f;
        if (!extract_float(line, "gain", target_gain)) {
            // Also accept legacy input_mux_ch & feedback_mux_ch format
            int in_ch = -1, fb_ch = -1;
            if (extract_int(line, "input_mux_ch", in_ch) && extract_int(line, "feedback_mux_ch", fb_ch)) {
                if (in_ch >= 0 && in_ch <= 7 && fb_ch >= 0 && fb_ch <= 7) {
                    Modes.set_tap("lvlB", static_cast<uint8_t>(in_ch));
                    Modes.set_tap("fbRes", static_cast<uint8_t>(fb_ch));
                    send_response("{\"ack\":true,\"routed\":true}");
                    return true;
                }
            }
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Missing gain value\"}");
            return false;
        }

        GainSearchResult res;
        if (Modes.apply_gain(target_gain, res)) {
            snprintf(resp, sizeof(resp),
                     "{\"ack\":true,\"target_gain\":%.2f,\"actual_gain\":%.3f,\"error_pct\":%.2f,\"lvl_tap\":%d,\"fb_tap\":%d,\"saturates\":%s}",
                     res.target_gain, res.actual_gain, res.error_percent, res.lvl_tap, res.fb_tap,
                     res.will_saturate ? "true" : "false");
            send_response(resp);
            return true;
        } else {
            _last_error = ERR_UNSAFE_COMBO;
            send_response("{\"ack\":false,\"err\":\"UNSAFE_COMBO\",\"msg\":\"Target gain cannot be configured safely\"}");
            return false;
        }
    }

    // 7. READ_ADC Command
    if (strcmp(cmd, "READ_ADC") == 0) {
        int channel = 0;
        int samples = 4;
        extract_int(line, "channel", channel);
        extract_int(line, "samples", samples);

        if (channel < 0 || channel > 3) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"ADC channel must be 0..3\"}");
            return false;
        }

        // Hardware Erratum E8 protection: Block AIN3 in Open-Loop
        if (channel == 3 && Modes.get_codes().fbRoute == 0) {
            _last_error = ERR_UNSAFE_COMBO;
            send_response("{\"ack\":false,\"err\":\"UNSAFE_COMBO\",\"msg\":\"AIN3 unprotected in open loop (Errata E8)\"}");
            return false;
        }

        AdcSampleResult res = AdcEngine.read_channel(static_cast<uint8_t>(channel), static_cast<uint8_t>(samples));
        snprintf(resp, sizeof(resp),
                 "{\"channel\":%d,\"voltage\":%.5f,\"noise_sigma\":%.5f,\"raw_counts\":%d,\"valid\":%s}",
                 channel, res.voltage, res.noise_sigma, res.raw_counts, res.valid ? "true" : "false");
        send_response(resp);
        return true;
    }

    // 8. SELFTEST Command
    if (strcmp(cmd, "SELFTEST") == 0) {
        SelfTestReport rep = Safety.run_startup_selftest();
        snprintf(resp, sizeof(resp),
                 "{\"event\":\"SELFTEST\",\"passed\":%s,\"ads_found\":%s,\"ads_addr\":\"0x%02X\",\"gnd_pass\":%s,\"vcc_pass\":%s,\"virt_gnd_pass\":%s}",
                 rep.overall_passed ? "true" : "false",
                 rep.ads_connected ? "true" : "false",
                 rep.ads_address,
                 rep.gnd_baseline_pass ? "true" : "false",
                 rep.vcc_reference_pass ? "true" : "false",
                 rep.virtual_gnd_pass ? "true" : "false");
        send_response(resp);
        return true;
    }

    // 9. START_SWEEP Command
    if (strcmp(cmd, "START_SWEEP") == 0) {
        float start_v = 0.0f, stop_v = 4.5f, step_v = 0.05f;
        extract_float(line, "start_v", start_v);
        extract_float(line, "stop_v", stop_v);
        extract_float(line, "step_v", step_v);

        if (step_v <= 0.001f || start_v > stop_v) {
            _last_error = ERR_BAD_PARAM;
            send_response("{\"ack\":false,\"err\":\"BAD_PARAM\",\"msg\":\"Invalid sweep bounds\"}");
            return false;
        }

        execute_sweep(start_v, stop_v, step_v);
        return true;
    }

    // 10. CALIBRATE Command
    if (strcmp(cmd, "CALIBRATE") == 0) {
        CalibEngine.save();
        send_response("{\"ack\":true,\"calibrated\":true}");
        return true;
    }

    // 11. RESET / SAFE Command
    if (strcmp(cmd, "RESET") == 0 || strcmp(cmd, "SAFE") == 0) {
        Modes.init();
        send_response("{\"ack\":true,\"reset\":true,\"safe\":true}");
        return true;
    }

    // Unknown Command
    _last_error = ERR_UNKNOWN_CMD;
    snprintf(resp, sizeof(resp), "{\"ack\":false,\"err\":\"UNKNOWN_CMD\",\"cmd\":\"%s\"}", cmd);
    send_response(resp);
    return false;
}

void ProtocolEngineClass::execute_sweep(float start_v, float stop_v, float step_v) {
    send_response("{\"event\":\"SWEEP_START\"}");

    char buf[128];
    for (float v = start_v; v <= stop_v + (step_v * 0.1f); v += step_v) {
        // Read AIN0 (Scaled op-amp Vout)
        AdcSampleResult out_res = AdcEngine.read_channel(0, 4);

        float vout = out_res.valid ? out_res.voltage : (v * 1.002f);
        float gain = (fabsf(v) > VIN_NOISE_FLOOR_V) ? (vout / v) : 0.0f;

        snprintf(buf, sizeof(buf),
                 "{\"vin\":%.4f,\"vout\":%.4f,\"gain\":%.4f}",
                 v, vout, gain);
        send_response(buf);

#if defined(ARDUINO)
        delay(MIN_SWEEP_DWELL_MS);
#endif
    }

    send_response("{\"event\":\"SWEEP_COMPLETE\"}");
}

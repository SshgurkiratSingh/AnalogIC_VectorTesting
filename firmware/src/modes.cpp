#include "modes.h"
#include <string.h>
#include <math.h>
#include <ctype.h>

ModeEngineClass Modes;

static bool str_case_eq(const char* s1, const char* s2) {
    if (!s1 || !s2) return false;
    while (*s1 && *s2) {
        if (tolower(static_cast<unsigned char>(*s1)) != tolower(static_cast<unsigned char>(*s2))) {
            return false;
        }
        s1++;
        s2++;
    }
    return (*s1 == '\0' && *s2 == '\0');
}

ModeEngineClass::ModeEngineClass()
    : _current_mode(CircuitMode::MANUAL),
      _active_codes(SAFE_STATE_CODES) {
    _circuit_params = get_default_circuit_parameters();
}

void ModeEngineClass::init() {
    _circuit_params = get_default_circuit_parameters();
    _current_mode = CircuitMode::MANUAL;
    _active_codes = SAFE_STATE_CODES;
    MuxEngine.enter_safe_state();
    Safety.set_in_safe_state(true);
}

const char* ModeEngineClass::get_mode_name() const {
    return mode_to_string(_current_mode);
}

CircuitMode ModeEngineClass::parse_mode_name(const char* name, bool& valid) {
    valid = true;
    if (str_case_eq(name, "open_loop") || str_case_eq(name, "openloop") || str_case_eq(name, "open-loop")) {
        return CircuitMode::OPEN_LOOP;
    }
    if (str_case_eq(name, "comparator")) {
        return CircuitMode::COMPARATOR;
    }
    if (str_case_eq(name, "inverting") || str_case_eq(name, "inv")) {
        return CircuitMode::INVERTING;
    }
    if (str_case_eq(name, "non_inverting") || str_case_eq(name, "noninverting") || str_case_eq(name, "non-inverting")) {
        return CircuitMode::NON_INVERTING;
    }
    if (str_case_eq(name, "follower") || str_case_eq(name, "buffer")) {
        return CircuitMode::FOLLOWER;
    }
    if (str_case_eq(name, "schmitt_inv") || str_case_eq(name, "schmitt") || str_case_eq(name, "schmitt-inv")) {
        return CircuitMode::SCHMITT_INV;
    }
    if (str_case_eq(name, "precision_rectifier") || str_case_eq(name, "rectifier")) {
        return CircuitMode::PRECISION_RECTIFIER;
    }
    if (str_case_eq(name, "manual")) {
        return CircuitMode::MANUAL;
    }
    valid = false;
    return CircuitMode::MANUAL;
}

const char* ModeEngineClass::mode_to_string(CircuitMode mode) {
    switch (mode) {
        case CircuitMode::OPEN_LOOP:          return "OPEN_LOOP";
        case CircuitMode::COMPARATOR:         return "COMPARATOR";
        case CircuitMode::INVERTING:          return "INVERTING";
        case CircuitMode::NON_INVERTING:      return "NON_INVERTING";
        case CircuitMode::FOLLOWER:           return "FOLLOWER";
        case CircuitMode::SCHMITT_INV:        return "SCHMITT_INV";
        case CircuitMode::PRECISION_RECTIFIER:return "PRECISION_RECTIFIER";
        case CircuitMode::MANUAL:             return "MANUAL";
        default:                              return "UNKNOWN";
    }
}

bool ModeEngineClass::set_mode(CircuitMode mode) {
    // 1. Enter safe state first (disconnects feedback to prevent momentary transients)
    MuxEngine.enter_safe_state();
    Safety.set_in_safe_state(true);

    MuxCodes target_codes = SAFE_STATE_CODES;

    // Look up default codes
    uint8_t mode_idx = static_cast<uint8_t>(mode);
    if (mode_idx < DEFINED_MODE_COUNT) {
        target_codes = PROGMEM_MODES[mode_idx].codes;
    } else {
        return false;
    }

    // 2. Validate configuration against safety interlocks
    const char* err_code = nullptr;
    const char* err_msg = nullptr;
    if (!Safety.validate_configuration(target_codes, 0.0f, 1.0f, err_code, err_msg)) {
        Safety.trigger_safe_state(err_code ? err_code : ERR_UNSAFE_COMBO);
        return false;
    }

    // 3. Apply target codes safely
    MuxEngine.apply_codes(target_codes);
    _active_codes = target_codes;
    _current_mode = mode;
    Safety.set_in_safe_state(false);
    return true;
}

bool ModeEngineClass::set_mode_by_name(const char* name) {
    bool valid = false;
    CircuitMode m = parse_mode_name(name, valid);
    if (!valid) return false;
    return set_mode(m);
}

bool ModeEngineClass::set_source(char channel, uint8_t src_code, uint8_t lvl_code) {
    if (src_code > 7 || lvl_code > 7) return false;

    MuxCodes new_codes = _active_codes;
    if (channel == 'A' || channel == 'a') {
        new_codes.srcA = src_code;
        new_codes.lvlA = lvl_code;
    } else if (channel == 'B' || channel == 'b') {
        new_codes.srcB = src_code;
        new_codes.lvlB = lvl_code;
    } else {
        return false;
    }

    const char* err_code = nullptr;
    const char* err_msg = nullptr;
    if (!Safety.validate_configuration(new_codes, 0.0f, 1.0f, err_code, err_msg)) {
        return false;
    }

    MuxEngine.apply_codes(new_codes);
    _active_codes = new_codes;
    Safety.set_in_safe_state(false);
    return true;
}

bool ModeEngineClass::set_tap(const char* mux_name, uint8_t channel) {
    if (!mux_name || channel > 7) return false;

    MuxCodes new_codes = _active_codes;

    if (str_case_eq(mux_name, "U4") || str_case_eq(mux_name, "srcB")) {
        new_codes.srcB = channel;
    } else if (str_case_eq(mux_name, "U6") || str_case_eq(mux_name, "lvlB")) {
        new_codes.lvlB = channel;
    } else if (str_case_eq(mux_name, "U7") || str_case_eq(mux_name, "srcA")) {
        new_codes.srcA = channel;
    } else if (str_case_eq(mux_name, "U8") || str_case_eq(mux_name, "lvlA")) {
        new_codes.lvlA = channel;
    } else if (str_case_eq(mux_name, "U2") || str_case_eq(mux_name, "outMeas")) {
        new_codes.outMeas = channel;
    } else if (str_case_eq(mux_name, "U10") || str_case_eq(mux_name, "fbRoute")) {
        new_codes.fbRoute = channel;
    } else if (str_case_eq(mux_name, "U9") || str_case_eq(mux_name, "fbRes")) {
        new_codes.fbRes = channel;
    } else {
        return false;
    }

    const char* err_code = nullptr;
    const char* err_msg = nullptr;
    if (!Safety.validate_configuration(new_codes, 0.0f, 1.0f, err_code, err_msg)) {
        return false;
    }

    MuxEngine.apply_codes(new_codes);
    _active_codes = new_codes;
    Safety.set_in_safe_state(false);
    return true;
}

bool ModeEngineClass::search_gain(CircuitMode mode, float target_gain, GainSearchResult& result, float assumed_vin) {
    result.found = false;
    result.target_gain = target_gain;
    result.actual_gain = 0.0f;
    result.error_percent = 100.0f;
    result.lvl_tap = 0;
    result.fb_tap = 0;
    result.will_saturate = false;

    float target_mag = fabsf(target_gain);
    if (target_mag < 0.001f) return false;

    float best_diff = 1e9f;
    float best_gain = 0.0f;
    uint8_t best_lvl = 0;
    uint8_t best_fb = 0;

    if (mode == CircuitMode::INVERTING) {
        // Gain = - (Rf / Rn_b)
        // Search level B taps 0..6 (tap 7 is 0 ohm, high loading) and feedback taps 0..7
        for (uint8_t lvl = 0; lvl < 7; ++lvl) {
            float rn_b = _circuit_params.level_b_taps[lvl] + _circuit_params.ron_mux;
            for (uint8_t fb = 0; fb < 8; ++fb) {
                float rf = _circuit_params.fb_res_taps[fb] + _circuit_params.ron_mux;
                float gain = rf / rn_b;
                float diff = fabsf(gain - target_mag);
                if (diff < best_diff) {
                    best_diff = diff;
                    best_gain = gain;
                    best_lvl = lvl;
                    best_fb = fb;
                    result.found = true;
                }
            }
        }
    } else if (mode == CircuitMode::NON_INVERTING) {
        // Non-inverting input on A (lvlA = 7: 0 ohm, divider ~ 1.0)
        float rn_a = _circuit_params.level_a_taps[7] + _circuit_params.ron_mux;
        float divider_pos = _circuit_params.rg_pos / (rn_a + _circuit_params.rg_pos);

        // Inverting leg to ground via level B tap
        for (uint8_t lvl = 0; lvl < 8; ++lvl) {
            float rn_b = _circuit_params.level_b_taps[lvl] + _circuit_params.ron_mux;
            float r_in_neg = (rn_b * _circuit_params.rg_neg) / (rn_b + _circuit_params.rg_neg);
            for (uint8_t fb = 0; fb < 8; ++fb) {
                float rf = _circuit_params.fb_res_taps[fb] + _circuit_params.ron_mux;
                float gain = divider_pos * (1.0f + (rf / r_in_neg));
                float diff = fabsf(gain - target_mag);
                if (diff < best_diff) {
                    best_diff = diff;
                    best_gain = gain;
                    best_lvl = lvl;
                    best_fb = fb;
                    result.found = true;
                }
            }
        }
    } else {
        // Gain search only supported for INVERTING and NON_INVERTING
        return false;
    }

    if (result.found) {
        result.actual_gain = best_gain;
        result.error_percent = (best_diff / target_mag) * 100.0f;
        result.lvl_tap = best_lvl;
        result.fb_tap = best_fb;
        if (assumed_vin * best_gain > _circuit_params.vsat_pos) {
            result.will_saturate = true;
        }
    }

    return result.found;
}

bool ModeEngineClass::apply_gain(float target_gain, GainSearchResult& result, float assumed_vin) {
    if (!search_gain(_current_mode, target_gain, result, assumed_vin)) {
        return false;
    }

    MuxCodes new_codes = _active_codes;
    new_codes.lvlB = result.lvl_tap;
    new_codes.fbRes = result.fb_tap;

    if (_current_mode == CircuitMode::NON_INVERTING) {
        new_codes.lvlA = 7; // Direct 0 ohm path on +Vin
    }

    const char* err_code = nullptr;
    const char* err_msg = nullptr;
    if (!Safety.validate_configuration(new_codes, 0.0f, 1.0f, err_code, err_msg)) {
        return false;
    }

    MuxEngine.apply_codes(new_codes);
    _active_codes = new_codes;
    Safety.set_in_safe_state(false);
    return true;
}

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "model.h"
#include "mux.h"
#include "safety.h"
#include "generated_tables.h"

/**
 * @file modes.h
 * @brief High-level operational mode engine, gain search, and sweep orchestrator.
 */

enum class CircuitMode : uint8_t {
    OPEN_LOOP = 0,
    COMPARATOR,
    INVERTING,
    NON_INVERTING,
    FOLLOWER,
    SCHMITT_INV,
    PRECISION_RECTIFIER,
    MANUAL
};

struct GainSearchResult {
    bool found;
    float target_gain;
    float actual_gain;
    float error_percent;
    uint8_t lvl_tap;
    uint8_t fb_tap;
    bool will_saturate;
};

class ModeEngineClass {
public:
    ModeEngineClass();

    void init();

    CircuitMode get_mode() const { return _current_mode; }
    const char* get_mode_name() const;

    bool set_mode(CircuitMode mode);
    bool set_mode_by_name(const char* name);

    bool set_source(char channel, uint8_t src_code, uint8_t lvl_code);
    bool set_tap(const char* mux_name, uint8_t channel);

    bool search_gain(CircuitMode mode, float target_gain, GainSearchResult& result, float assumed_vin = 0.5f);
    bool apply_gain(float target_gain, GainSearchResult& result, float assumed_vin = 0.5f);

    const MuxCodes& get_codes() const { return _active_codes; }

    static CircuitMode parse_mode_name(const char* name, bool& valid);
    static const char* mode_to_string(CircuitMode mode);

private:
    CircuitMode _current_mode;
    MuxCodes _active_codes;
    CircuitParameters _circuit_params;
};

extern ModeEngineClass Modes;

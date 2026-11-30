#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"

/**
 * @file model.h
 * @brief Host-testable pure C++ nodal circuit solver for LM741 bench kit.
 */

struct CircuitParameters {
    float vsat_pos;
    float vsat_neg;
    float a_ol;
    float diode_drop_a;
    float diode_drop_b;
    float diode_drop_fb;
    float rg_pos;
    float rg_neg;
    float rg_out_meas;
    float ron_mux;

    // Resistor tap values in ohms
    float level_a_taps[8];
    float level_b_taps[8];
    float fb_res_taps[8];
    float out_meas_taps[8];

    // Source voltages for predefined channels
    float v_5v;
    float v_inter1;
    float v_inter2;
};

struct ModelOutput {
    float vp;                 // Non-inverting node voltage (+Vin)
    float vn;                 // Inverting node voltage (-Vin)
    float vout;               // Op-amp output voltage (Vout)
    float vout_atten1;        // Voltage on VoutAtten1 node (ADS1115 AIN3)
    float vout_meas_scaled;   // Scaled output at ADS1115 AIN0
    bool saturated;           // True if Vout hits +Vsat or -Vsat
    bool negative_unmeasurable; // True if Vout is negative (< 0)
    bool ain3_safe;           // True if safe to sample ADS1115 AIN3
    float gain_ideal;         // Theoretical mode gain
};

struct SchmittThresholds {
    float v_utp;              // Upper Trigger Point (V)
    float v_ltp;              // Lower Trigger Point (V)
    float v_hysteresis;       // Width: V_utp - V_ltp (V)
};

/**
 * @brief Initialize default circuit parameters using nominal hardware.json values.
 */
CircuitParameters get_default_circuit_parameters();

/**
 * @brief Returns open-circuit source voltage before diode for a given source code.
 */
float get_source_voltage(MuxId mux, uint8_t src_code, float custom_mv, const CircuitParameters& params);

/**
 * @brief Computes effective post-diode voltage (clamped at 0V).
 */
float apply_source_diode(float vs_raw, float diode_drop, uint8_t src_code);

/**
 * @brief Computes Schmitt trigger upper and lower switching thresholds.
 */
SchmittThresholds compute_schmitt_thresholds(
    uint8_t lvl_a_tap,
    uint8_t fb_tap,
    float vs_a_eff,
    const CircuitParameters& params
);

/**
 * @brief Core nodal equation solver for all operational amplifier modes.
 *
 * @param codes Multiplexer channel selections.
 * @param vs_a_raw Source A voltage before diode (V).
 * @param vs_b_raw Source B voltage before diode (V).
 * @param params Circuit parameters and resistor tables.
 * @param current_vout Prior output voltage (used for Schmitt trigger hysteresis memory).
 * @return ModelOutput Complete nodal voltages, scaled ADC expectations, and safety flags.
 */
ModelOutput solve_circuit(
    const MuxCodes& codes,
    float vs_a_raw,
    float vs_b_raw,
    const CircuitParameters& params,
    float current_vout = 0.0f
);

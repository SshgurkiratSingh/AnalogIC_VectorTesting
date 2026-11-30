#include "model.h"
#include <math.h>

CircuitParameters get_default_circuit_parameters() {
    CircuitParameters p;
    p.vsat_pos = OPAMP_VSAT_POS_DEFAULT;
    p.vsat_neg = OPAMP_VSAT_NEG_DEFAULT;
    p.a_ol = OPAMP_A_OL_DEFAULT;
    p.diode_drop_a = DIODE_SCHOTTKY_DROP_V;
    p.diode_drop_b = DIODE_SCHOTTKY_DROP_V;
    p.diode_drop_fb = DIODE_SILICON_DROP_V;
    p.rg_pos = GROUND_RESISTOR_OHMS;
    p.rg_neg = GROUND_RESISTOR_OHMS;
    p.rg_out_meas = GROUND_RESISTOR_OHMS;
    p.ron_mux = MUX_RON_OHMS_DEFAULT;

    // Confirmed resistor values from hardware.json
    // Level B (U6): Taps 0..6: 100k, 330k, 1M, 220k, 3.3k, 470k, 10k; Tap 7: 0 ohm (direct trace)
    p.level_b_taps[0] = 100000.0f;
    p.level_b_taps[1] = 330000.0f;
    p.level_b_taps[2] = 1000000.0f;
    p.level_b_taps[3] = 220000.0f;
    p.level_b_taps[4] = 3300.0f;
    p.level_b_taps[5] = 470000.0f;
    p.level_b_taps[6] = 10000.0f;
    p.level_b_taps[7] = 0.0f;

    // Level A (U8): Taps 0..6: 100k, 330k, 1M, 220k, 3.3k, 470k, 10k; Tap 7: 0 ohm
    p.level_a_taps[0] = 100000.0f;
    p.level_a_taps[1] = 330000.0f;
    p.level_a_taps[2] = 1000000.0f;
    p.level_a_taps[3] = 220000.0f;
    p.level_a_taps[4] = 3300.0f;
    p.level_a_taps[5] = 470000.0f;
    p.level_a_taps[6] = 10000.0f;
    p.level_a_taps[7] = 0.0f;

    // Feedback Resistor (U9): Taps 0..6: 100k, 330k, 1M, 220k, 3.3k, 470k, 10k; Tap 7: 0 ohm
    p.fb_res_taps[0] = 100000.0f;
    p.fb_res_taps[1] = 330000.0f;
    p.fb_res_taps[2] = 1000000.0f;
    p.fb_res_taps[3] = 220000.0f;
    p.fb_res_taps[4] = 3300.0f;
    p.fb_res_taps[5] = 470000.0f;
    p.fb_res_taps[6] = 10000.0f;
    p.fb_res_taps[7] = 0.0f;

    // Output Measurement (U2): Taps 0..7: 100k, 330k, 1M, 220k, 3.3k, 470k, 10k, 1k
    p.out_meas_taps[0] = 100000.0f;
    p.out_meas_taps[1] = 330000.0f;
    p.out_meas_taps[2] = 1000000.0f;
    p.out_meas_taps[3] = 220000.0f;
    p.out_meas_taps[4] = 3300.0f;
    p.out_meas_taps[5] = 470000.0f;
    p.out_meas_taps[6] = 10000.0f;
    p.out_meas_taps[7] = 1000.0f;

    p.v_5v = 5.0f;
    p.v_inter1 = 3.3f;
    p.v_inter2 = 2.5f;

    return p;
}

float get_source_voltage(MuxId mux, uint8_t src_code, float custom_mv, const CircuitParameters& params) {
    (void)mux;
    switch (src_code) {
        case 0: return 0.0f; // CustomInputExternal (0V default unless supplied)
        case 1: return 0.0f; // IntentionallyNC
        case 2: return custom_mv * 0.001f; // ArduinoCustomSignal (convert mV to V)
        case 3: return params.v_5v;       // +5V Rail
        case 4: return 0.0f;              // GND
        case 5: return 0.0f;              // FunctionGenerator (DC proxy default)
        case 6: return params.v_inter1;   // IntermediateVOl1 (3.3V)
        case 7: return params.v_inter2;   // IntermediateVOl3 (2.5V)
        default: return 0.0f;
    }
}

float apply_source_diode(float vs_raw, float diode_drop, uint8_t src_code) {
    if (src_code == 1 || src_code == 4) {
        // NC or GND: no diode forward bias
        return 0.0f;
    }
    float v_eff = vs_raw - diode_drop;
    return (v_eff > 0.0f) ? v_eff : 0.0f;
}

SchmittThresholds compute_schmitt_thresholds(
    uint8_t lvl_a_tap,
    uint8_t fb_tap,
    float vs_a_eff,
    const CircuitParameters& params
) {
    SchmittThresholds st;
    float rn_a = params.level_a_taps[lvl_a_tap & 0x07] + params.ron_mux;
    float rf   = params.fb_res_taps[fb_tap & 0x07] + params.ron_mux;

    float gs_p = 1.0f / rn_a;
    float g0_p = 1.0f / params.rg_pos;
    float gf   = 1.0f / rf;
    float g_sum = gs_p + g0_p + gf;

    st.v_utp = (gs_p * vs_a_eff + gf * params.vsat_pos) / g_sum;
    st.v_ltp = (gs_p * vs_a_eff + gf * params.vsat_neg) / g_sum;
    st.v_hysteresis = st.v_utp - st.v_ltp;
    return st;
}

ModelOutput solve_circuit(
    const MuxCodes& codes,
    float vs_a_raw,
    float vs_b_raw,
    const CircuitParameters& params,
    float current_vout
) {
    ModelOutput out;
    out.vp = 0.0f;
    out.vn = 0.0f;
    out.vout = 0.0f;
    out.vout_atten1 = 0.0f;
    out.vout_meas_scaled = 0.0f;
    out.saturated = false;
    out.negative_unmeasurable = false;
    out.ain3_safe = false;
    out.gain_ideal = 0.0f;

    // 1. Effective source voltages after diodes
    float vs_a = apply_source_diode(vs_a_raw, params.diode_drop_a, codes.srcA);
    float vs_b = apply_source_diode(vs_b_raw, params.diode_drop_b, codes.srcB);

    // 2. Tap resistances including multiplexer Ron
    float rn_a = params.level_a_taps[codes.lvlA & 0x07] + params.ron_mux;
    float rn_b = params.level_b_taps[codes.lvlB & 0x07] + params.ron_mux;
    float rf   = params.fb_res_taps[codes.fbRes & 0x07] + params.ron_mux;
    float r_out = params.out_meas_taps[codes.outMeas & 0x07] + params.ron_mux;

    // 3. Node Conductances
    float gs_p = (codes.srcA == 1) ? 0.0f : (1.0f / rn_a);
    float g0_p = 1.0f / params.rg_pos;

    float gs_n = (codes.srcB == 1) ? 0.0f : (1.0f / rn_b);
    float g0_n = 1.0f / params.rg_neg;

    float gf   = 1.0f / rf;

    // Non-inverting input potential without feedback
    out.vp = (gs_p * vs_a) / (gs_p + g0_p);

    // 4. Branch by feedback route selection (U10)
    switch (codes.fbRoute) {
        case 0: {
            // OPEN LOOP / COMPARATOR (U10 = NC)
            out.vn = (gs_n * vs_b) / (gs_n + g0_n);
            if (out.vp > out.vn) {
                out.vout = params.vsat_pos;
            } else {
                out.vout = params.vsat_neg;
            }
            out.vout_atten1 = out.vout; // Node follows Vout directly through Rf
            out.saturated = true;
            out.ain3_safe = false; // MUST NOT read AIN3 in open-loop
            out.gain_ideal = 0.0f;
            break;
        }

        case 1: {
            // NEGATIVE FEEDBACK (U10 -> -Vin)
            // Under ideal negative feedback: V_N = V_P
            out.vn = out.vp;
            out.ain3_safe = true; // Safe: VoutAtten1 is at virtual ground / input potential (0..5V)

            // Nodal equation at -Vin: Gs_N*(Vs_B - Vn) + Gf*(Vout - Vn) = G0_N*Vn
            // Gf*Vout = Vn*(Gs_N + G0_N + Gf) - Gs_N*Vs_B
            float vout_calc = (out.vp * (gs_n + g0_n + gf) - gs_n * vs_b) / gf;

            // Calculate ideal gain
            if (codes.srcA == 4 && vs_b > VIN_NOISE_FLOOR_V) {
                // Inverting Amplifier mode
                out.gain_ideal = -(rf / rn_b);
            } else if (codes.srcB == 4 && out.vp > VIN_NOISE_FLOOR_V) {
                // Non-Inverting Amplifier mode
                float r_in_neg = (rn_b * params.rg_neg) / (rn_b + params.rg_neg);
                float divider_pos = params.rg_pos / (rn_a + params.rg_pos);
                out.gain_ideal = divider_pos * (1.0f + (rf / r_in_neg));
            } else if (codes.lvlA == 7 && codes.fbRes == 7) {
                // Follower mode
                out.gain_ideal = 1.0f;
            }

            // Clamping to power supply output saturation limits
            if (vout_calc > params.vsat_pos) {
                out.vout = params.vsat_pos;
                out.saturated = true;
                // Saturated: op-amp cannot enforce Vn = Vp; Vn drifts
                out.vn = (gs_n * vs_b + gf * params.vsat_pos) / (gs_n + g0_n + gf);
            } else if (vout_calc < params.vsat_neg) {
                out.vout = params.vsat_neg;
                out.saturated = true;
                out.vn = (gs_n * vs_b + gf * params.vsat_neg) / (gs_n + g0_n + gf);
            } else {
                out.vout = vout_calc;
                out.saturated = false;
            }
            out.vout_atten1 = out.vn;
            break;
        }

        case 2: {
            // POSITIVE FEEDBACK (U10 -> +Vin, Inverting Schmitt Trigger)
            out.vn = (gs_n * vs_b) / (gs_n + g0_n);
            out.ain3_safe = false; // Unsafe: node +Vin can swing to saturation
            out.saturated = true;
            out.gain_ideal = 0.0f;

            SchmittThresholds st = compute_schmitt_thresholds(codes.lvlA, codes.fbRes, vs_a, params);

            // Hysteresis decision
            if (current_vout >= 0.0f) {
                // Currently in HIGH state (+Vsat)
                if (out.vn > st.v_utp) {
                    out.vout = params.vsat_neg; // Transition to LOW
                } else {
                    out.vout = params.vsat_pos; // Retain HIGH
                }
            } else {
                // Currently in LOW state (-Vsat)
                if (out.vn < st.v_ltp) {
                    out.vout = params.vsat_pos; // Transition to HIGH
                } else {
                    out.vout = params.vsat_neg; // Retain LOW
                }
            }
            out.vp = (gs_p * vs_a + gf * out.vout) / (gs_p + g0_p + gf);
            out.vout_atten1 = out.vp;
            break;
        }

        case 3: {
            // DIODE D4 NEGATIVE FEEDBACK (Precision Half-Wave Rectifier)
            out.vn = (gs_n * vs_b) / (gs_n + g0_n);
            float vout_forward = out.vp + params.diode_drop_fb + (out.vp * (gs_n + g0_n) - gs_n * vs_b) / gf;

            if (vout_forward > out.vp + params.diode_drop_fb) {
                // Diode conducts
                out.vn = out.vp;
                out.vout = (vout_forward > params.vsat_pos) ? params.vsat_pos : vout_forward;
                out.saturated = (vout_forward > params.vsat_pos);
                out.ain3_safe = true;
                out.gain_ideal = -(rf / rn_b);
            } else {
                // Diode reverse-biased: open loop negative saturation
                out.vout = params.vsat_neg;
                out.saturated = true;
                out.ain3_safe = false;
                out.gain_ideal = 0.0f;
            }
            out.vout_atten1 = out.vn;
            break;
        }

        case 4: {
            // DIODE D5 POSITIVE FEEDBACK
            out.vn = (gs_n * vs_b) / (gs_n + g0_n);
            if (out.vout > out.vp + params.diode_drop_fb) {
                out.vp = (gs_p * vs_a + gf * (out.vout - params.diode_drop_fb)) / (gs_p + g0_p + gf);
            }
            out.vout = (out.vp > out.vn) ? params.vsat_pos : params.vsat_neg;
            out.saturated = true;
            out.ain3_safe = false;
            out.vout_atten1 = out.vp;
            out.gain_ideal = 0.0f;
            break;
        }

        default: {
            // Unrouted / illegal channel
            out.vout = 0.0f;
            out.saturated = true;
            out.ain3_safe = false;
            out.gain_ideal = 0.0f;
            break;
        }
    }

    // 5. Output measurement divider & clamping at AIN0
    float k_out = params.rg_out_meas / (r_out + params.rg_out_meas);

    if (out.vout < 0.0f) {
        // Negative output is clamped by D1 forward conduction at ~ -0.7V
        // Violates ADS1115 -0.3V rating and is unmeasurable
        out.vout_meas_scaled = -0.7f;
        out.negative_unmeasurable = true;
    } else {
        out.negative_unmeasurable = false;
        float v_scaled = out.vout * k_out;
        if (v_scaled > ZENER_D1_VOLTAGE) {
            out.vout_meas_scaled = ZENER_D1_VOLTAGE; // Clamped by Zener breakdown
        } else {
            out.vout_meas_scaled = v_scaled;
        }
    }

    return out;
}

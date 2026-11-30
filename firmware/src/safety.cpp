#include "safety.h"
#include "mux.h"
#include "ads.h"
#include <math.h>

SafetySystem::SafetySystem()
    : _in_safe_state(true),
      _fault_active(false),
      _last_fault_code(nullptr),
      _last_fault_msg(nullptr),
      _last_heartbeat_ms(0) {
    _last_selftest = {false, 0, false, 0.0f, false, 0.0f, false, false};
}

void SafetySystem::init() {
    _in_safe_state = true;
    _fault_active = false;
    _last_fault_code = nullptr;
    _last_fault_msg = nullptr;
    _last_heartbeat_ms = 0;
}

void SafetySystem::feed_watchdog(uint32_t current_time_ms) {
    if (current_time_ms == 0) {
#if defined(ARDUINO)
        current_time_ms = millis();
#else
        current_time_ms = 1;
#endif
    }
    _last_heartbeat_ms = current_time_ms;
}

void SafetySystem::poll_watchdog(uint32_t current_time_ms) {
    if (_last_heartbeat_ms != 0 && (current_time_ms - _last_heartbeat_ms > WATCHDOG_TIMEOUT_MS)) {
        trigger_safe_state(ERR_WATCHDOG);
        _fault_active = true;
        _last_fault_code = ERR_WATCHDOG;
        _last_fault_msg = "Safety watchdog expired: no communication for 5s";
    }
}

void SafetySystem::trigger_safe_state(const char* reason) {
    MuxEngine.enter_safe_state();
    _in_safe_state = true;
    if (reason) {
        _fault_active = true;
        _last_fault_code = reason;
        _last_fault_msg = "Transitioned to safe state";
    }
}

bool SafetySystem::validate_configuration(
    const MuxCodes& target,
    float vs_a_raw,
    float vs_b_raw,
    const char*& err_code,
    const char*& err_msg
) {
    // Check 1: 3-bit channel limit on all 7 multiplexers (Errata E1 mitigation)
    if (target.srcA > 7 || target.lvlA > 7 || target.srcB > 7 || target.lvlB > 7 ||
        target.outMeas > 7 || target.fbRoute > 7 || target.fbRes > 7) {
        err_code = ERR_BAD_PARAM;
        err_msg = "Channel index exceeds hardware limit (max 7)";
        return false;
    }

    // Check 2: Combination Rule 10.3 - Feedback without an active signal source
    if (target.fbRoute != 0) {
        if (target.srcA == 1 && target.srcB == 1) { // Both inputs NC
            err_code = ERR_UNSAFE_COMBO;
            err_msg = "Feedback routing requested with both input sources disconnected (NC)";
            return false;
        }
    }

    // Check 3: Nodal Model Prediction & Voltage Limit Enforcement
    CircuitParameters params = get_default_circuit_parameters();
    ModelOutput predicted = solve_circuit(target, vs_a_raw, vs_b_raw, params);

    // Verify non-inverting node +Vin voltage bounds (0.0V to 5.0V)
    if (predicted.vp < -0.1f || predicted.vp > (MUX_SAFE_MAX_V + 0.1f)) {
        err_code = ERR_UNSAFE_COMBO;
        err_msg = "Predicted non-inverting node voltage (+Vin) violates 0..5V limits";
        return false;
    }

    // Verify inverting node -Vin voltage bounds (0.0V to 5.0V)
    if (predicted.vn < -0.1f || predicted.vn > (MUX_SAFE_MAX_V + 0.1f)) {
        err_code = ERR_UNSAFE_COMBO;
        err_msg = "Predicted inverting node voltage (-Vin) violates 0..5V limits";
        return false;
    }

    // Check 4: Errata E8 - AIN3 Protection
    // In open loop (fbRoute == 0), node VoutAtten1 follows Vout directly up to +/-12.5V
    if (target.fbRoute == 0 && target.fbRes == 7) {
        // Direct tap 7 (0 ohm) in open-loop presents severe overvoltage risk
        err_code = ERR_UNSAFE_COMBO;
        err_msg = "Direct feedback tap (0 ohm) forbidden in open-loop mode";
        return false;
    }

    return true;
}

SelfTestReport SafetySystem::run_startup_selftest() {
    SelfTestReport report;
    report.ads_connected = false;
    report.ads_address = 0;
    report.gnd_baseline_pass = false;
    report.gnd_voltage = 0.0f;
    report.vcc_reference_pass = false;
    report.vcc_voltage = 0.0f;
    report.virtual_gnd_pass = false;
    report.overall_passed = false;

    // Step 1: Discover ADS1115 ADC on I2C bus
    report.ads_address = AdcEngine.scan_bus();
    if (report.ads_address == 0 || !AdcEngine.init(report.ads_address)) {
        report.ads_connected = false;
        _last_selftest = report;
        trigger_safe_state(ERR_ADS_MISSING);
        return report;
    }
    report.ads_connected = true;

    // Step 2: Test Ground Baseline on Channel B (Inverting Side, AIN2)
    // Route SrcB = 4 (GND), LvlB = 7 (0 ohm), fbRoute = 0 (NC)
    MuxCodes gnd_test_codes = {1, 0, 4, 7, 0, 0, 0};
    MuxEngine.apply_codes(gnd_test_codes);

#if defined(HOST_TEST)
    AdcEngine.mock_set_channel_voltage(2, 0.002f); // 2 mV mock ground baseline
#endif

    AdcSampleResult gnd_res = AdcEngine.read_channel(2, 4); // 4-sample median
    if (gnd_res.valid && fabsf(gnd_res.voltage) < 0.050f) { // Within 50 mV of 0V
        report.gnd_baseline_pass = true;
        report.gnd_voltage = gnd_res.voltage;
    }

    // Step 3: Test +5V Reference on Channel A (Non-Inverting Side, AIN1)
    // Route SrcA = 3 (+5V), LvlA = 7 (0 ohm), fbRoute = 0 (NC)
    MuxCodes vcc_test_codes = {3, 7, 1, 0, 0, 0, 0};
    MuxEngine.apply_codes(vcc_test_codes);

#if defined(HOST_TEST)
    AdcEngine.mock_set_channel_voltage(1, 4.68f); // 5.0V minus ~0.32V diode drop
#endif

    AdcEngine.set_pga(AdsPga::FS_6_144V); // Expand full-scale to 6.144V to measure 5V rail
    AdcSampleResult vcc_res = AdcEngine.read_channel(1, 4);
    AdcEngine.set_pga(AdsPga::FS_4_096V); // Restore default precision 4.096V PGA

    // Expect ~4.7V (5V minus Schottky drop ~0.3V)
    if (vcc_res.valid && vcc_res.voltage > 4.20f && vcc_res.voltage < 5.05f) {
        report.vcc_reference_pass = true;
        report.vcc_voltage = vcc_res.voltage;
    }

    // Step 4: Test Virtual Ground Stability under Inverting Closed-Loop
    // SrcA = 4 (GND), SrcB = 4 (GND), LvlB = 7 (0 ohm), fbRoute = 1 (-Vin), fbRes = 0 (100k)
    MuxCodes virt_gnd_codes = {4, 7, 4, 7, 0, 1, 0};
    MuxEngine.apply_codes(virt_gnd_codes);

#if defined(HOST_TEST)
    AdcEngine.mock_set_channel_voltage(2, 0.001f); // 1 mV mock virtual ground
#endif

    AdcSampleResult virt_res = AdcEngine.read_channel(2, 4);
    if (virt_res.valid && fabsf(virt_res.voltage) < 0.030f) { // Within 30 mV of 0V
        report.virtual_gnd_pass = true;
    }

    // Return to safe state immediately
    MuxEngine.enter_safe_state();
    _in_safe_state = true;

    report.overall_passed = report.ads_connected &&
                            report.gnd_baseline_pass &&
                            report.vcc_reference_pass &&
                            report.virtual_gnd_pass;

    _last_selftest = report;
    if (!report.overall_passed) {
        trigger_safe_state("SELFTEST_FAILED");
    }

    return report;
}

SafetySystem Safety;

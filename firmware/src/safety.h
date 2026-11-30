#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"
#include "model.h"

/**
 * @file safety.h
 * @brief Safety interlocks, hardware limits validator, watchdog timer, and boot self-test.
 */

struct SelfTestReport {
    bool ads_connected;
    uint8_t ads_address;
    bool gnd_baseline_pass;
    float gnd_voltage;
    bool vcc_reference_pass;
    float vcc_voltage;
    bool virtual_gnd_pass;
    bool overall_passed;
};

class SafetySystem {
public:
    SafetySystem();

    void init();

    /**
     * @brief Feed / refresh the safety watchdog timer (resets 5000ms counter).
     */
    void feed_watchdog(uint32_t current_time_ms = 0);

    /**
     * @brief Polls watchdog and trips to safe state if timed out.
     */
    void poll_watchdog(uint32_t current_time_ms);

    /**
     * @brief Forcibly transitions the bench to the safe state.
     */
    void trigger_safe_state(const char* reason = nullptr);

    /**
     * @brief Pre-execution nodal validator enforcing Section 10 safety rules.
     *
     * @param target Requested multiplexer channel configuration.
     * @param vs_a_raw Source A voltage before diode (V).
     * @param vs_b_raw Source B voltage before diode (V).
     * @param err_code Output error code if rejected (e.g. UNSAFE_COMBO, HW_UNKNOWN).
     * @param err_msg Output human-readable diagnostic explanation.
     * @return true if configuration is mathematically and physically safe.
     */
    bool validate_configuration(
        const MuxCodes& target,
        float vs_a_raw,
        float vs_b_raw,
        const char*& err_code,
        const char*& err_msg
    );

    /**
     * @brief Executes hardware start-up self-test routine (Section 10.4).
     */
    SelfTestReport run_startup_selftest();

    bool is_safe() const { return _in_safe_state; }
    void set_in_safe_state(bool safe) { _in_safe_state = safe; }
    bool has_fault() const { return _fault_active; }
    const char* get_fault_code() const { return _last_fault_code; }
    const char* get_fault_message() const { return _last_fault_msg; }
    const SelfTestReport& get_selftest_report() const { return _last_selftest; }

    void clear_fault() {
        _fault_active = false;
        _last_fault_code = nullptr;
        _last_fault_msg = nullptr;
    }

private:
    bool _in_safe_state;
    bool _fault_active;
    const char* _last_fault_code;
    const char* _last_fault_msg;
    uint32_t _last_heartbeat_ms;
    SelfTestReport _last_selftest;
};

extern SafetySystem Safety;

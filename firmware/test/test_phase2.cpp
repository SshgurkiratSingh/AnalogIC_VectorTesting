#include "unity.h"
#include <string.h>
#include "../include/pins.h"
#include "../include/config.h"
#include "../src/model.h"
#include "../src/mux.h"
#include "../src/ads.h"
#include "../src/calib.h"
#include "../src/safety.h"

void setUp(void) {
    MuxEngine.init();
    AdcEngine.init(0x48);
    CalibEngine.reset_to_defaults();
    Safety.init();
}

void tearDown(void) {
}

// ----------------------------------------------------------------------------
// Test 1: ADS1115 Driver, PGA/DR & Median Filter
// ----------------------------------------------------------------------------
void test_ads1115_driver(void) {
    TEST_ASSERT_TRUE(AdcEngine.is_connected());
    TEST_ASSERT_EQUAL_UINT8(0x48, AdcEngine.get_address());

    // Test PGA LSB scaling
    AdcEngine.set_pga(AdsPga::FS_4_096V);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(AdsPga::FS_4_096V), static_cast<uint8_t>(AdcEngine.get_pga()));

    // Test injected voltage sampling on Channel 1
    AdcEngine.mock_set_channel_voltage(1, 2.500f);
    AdcSampleResult res = AdcEngine.read_channel(1, 5); // 5-sample median

    TEST_ASSERT_TRUE(res.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.005f, 2.500f, res.voltage);

    // Test Calibration Offset and Gain Correction
    AdcEngine.channel_offset_v[1] = 0.050f; // 50 mV offset
    AdcEngine.channel_gain[1] = 1.020f;    // 2% gain slope
    res = AdcEngine.read_channel(1, 5);

    // Corrected V = (2.500 - 0.050) * 1.020 = 2.499V
    TEST_ASSERT_FLOAT_WITHIN(0.005f, 2.499f, res.voltage);

    // Channel out of bounds (> 3)
    res = AdcEngine.read_channel(4, 1);
    TEST_ASSERT_FALSE(res.valid);
}

// ----------------------------------------------------------------------------
// Test 2: EEPROM Calibration Serialization & CRC Failure Injection
// ----------------------------------------------------------------------------
void test_calibration_eeprom(void) {
    // 1. Modify calibration values
    CalibEngine.record.payload.ain_gain[0] = 1.015f;
    CalibEngine.record.payload.ain_offset_v[0] = -0.002f;
    CalibEngine.record.payload.rg_inverting = 10025.0f;

    // 2. Save to EEPROM
    bool saved = CalibEngine.save();
    TEST_ASSERT_TRUE(saved);
    TEST_ASSERT_TRUE(CalibEngine.is_valid());

    // 3. Clear RAM and reload from EEPROM
    CalibEngine.reset_to_defaults();
    TEST_ASSERT_FALSE(CalibEngine.is_valid());

    bool loaded = CalibEngine.load();
    TEST_ASSERT_TRUE(loaded);
    TEST_ASSERT_TRUE(CalibEngine.is_valid());
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.015f, CalibEngine.record.payload.ain_gain[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -0.002f, CalibEngine.record.payload.ain_offset_v[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 10025.0f, CalibEngine.record.payload.rg_inverting);

    // 4. CRC Failure Injection Test
    CalibEngine.mock_corrupt_crc();
    bool corrupt_load = CalibEngine.load();
    TEST_ASSERT_FALSE(corrupt_load); // CRC mismatch MUST be rejected!
    TEST_ASSERT_FALSE(CalibEngine.is_valid());

    // 5. Magic Identifier Corruption Test
    CalibEngine.save(); // restore good save
    CalibEngine.mock_corrupt_magic();
    bool magic_fail = CalibEngine.load();
    TEST_ASSERT_FALSE(magic_fail);
}

// ----------------------------------------------------------------------------
// Test 3: Safety Configuration Validator
// ----------------------------------------------------------------------------
void test_safety_validator(void) {
    const char* err_code = nullptr;
    const char* err_msg = nullptr;

    // Case A: Valid Inverting Mode -> PASS
    MuxCodes valid_inverting = {4, 7, 2, 6, 0, 1, 0};
    bool ok = Safety.validate_configuration(valid_inverting, 0.0f, 1.0f, err_code, err_msg);
    TEST_ASSERT_TRUE(ok);

    // Case B: Channel Out of Range (Code 8) -> REJECT
    MuxCodes invalid_ch = valid_inverting;
    invalid_ch.srcA = 8;
    ok = Safety.validate_configuration(invalid_ch, 0.0f, 1.0f, err_code, err_msg);
    TEST_ASSERT_FALSE(ok);
    TEST_ASSERT_EQUAL_INT(0, strcmp(ERR_BAD_PARAM, err_code));

    // Case C: Feedback route active with both inputs disconnected (NC) -> REJECT
    MuxCodes floating_fb = valid_inverting;
    floating_fb.srcA = 1; // NC
    floating_fb.srcB = 1; // NC
    ok = Safety.validate_configuration(floating_fb, 0.0f, 0.0f, err_code, err_msg);
    TEST_ASSERT_FALSE(ok);
    TEST_ASSERT_EQUAL_INT(0, strcmp(ERR_UNSAFE_COMBO, err_code));

    // Case D: Direct tap 7 (0 ohm) in Open-Loop (Errata E8 hazard) -> REJECT
    MuxCodes open_loop_hazard = {6, 7, 7, 7, 0, 0, 7}; // fbRoute=0 (NC), fbRes=7 (0 ohm)
    ok = Safety.validate_configuration(open_loop_hazard, 3.3f, 2.5f, err_code, err_msg);
    TEST_ASSERT_FALSE(ok);
    TEST_ASSERT_EQUAL_INT(0, strcmp(ERR_UNSAFE_COMBO, err_code));
}

// ----------------------------------------------------------------------------
// Test 4: Safety Watchdog Timer & Auto-Safe Trip
// ----------------------------------------------------------------------------
void test_safety_watchdog(void) {
    Safety.init();
    Safety.feed_watchdog(1000); // Heartbeat at 1000 ms

    // Apply active non-inverting mode
    MuxCodes active_mode = {2, 7, 4, 6, 0, 1, 6};
    MuxEngine.apply_codes(active_mode);
    Safety.set_in_safe_state(false);
    TEST_ASSERT_EQUAL_UINT8(1, MuxEngine.fbRoute().current());

    // Advance time by 3000 ms (elapsed 3000 ms < 5000 ms limit) -> No trip
    Safety.poll_watchdog(4000);
    TEST_ASSERT_FALSE(Safety.has_fault());

    // Advance time past 5000 ms timeout without heartbeat (elapsed 6000 ms) -> Trip!
    Safety.poll_watchdog(7001);
    TEST_ASSERT_TRUE(Safety.has_fault());
    TEST_ASSERT_TRUE(Safety.is_safe());
    TEST_ASSERT_EQUAL_INT(0, strcmp(ERR_WATCHDOG, Safety.get_fault_code()));
    TEST_ASSERT_EQUAL_UINT8(0, MuxEngine.fbRoute().current()); // Disconnected!
}

// ----------------------------------------------------------------------------
// Test 5: Start-up Hardware Self-Test Sequence
// ----------------------------------------------------------------------------
void test_startup_selftest(void) {
    SelfTestReport report = Safety.run_startup_selftest();

    TEST_ASSERT_TRUE(report.ads_connected);
    TEST_ASSERT_EQUAL_UINT8(0x48, report.ads_address);
    TEST_ASSERT_TRUE(report.gnd_baseline_pass);
    TEST_ASSERT_TRUE(report.vcc_reference_pass);
    TEST_ASSERT_TRUE(report.virtual_gnd_pass);
    TEST_ASSERT_TRUE(report.overall_passed);

    // Self-test must leave the bench in the safe state
    TEST_ASSERT_TRUE(Safety.is_safe());
    TEST_ASSERT_EQUAL_UINT8(0, MuxEngine.fbRoute().current());
}

// ----------------------------------------------------------------------------
// Main Test Runner
// ----------------------------------------------------------------------------
int main(void) {
    UnityBegin("test_phase2.cpp");

    RUN_TEST(test_ads1115_driver);
    RUN_TEST(test_calibration_eeprom);
    RUN_TEST(test_safety_validator);
    RUN_TEST(test_safety_watchdog);
    RUN_TEST(test_startup_selftest);

    return UnityEnd();
}

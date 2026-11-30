#include "unity.h"
#include <string.h>
#include <stdio.h>
#include "../include/pins.h"
#include "../include/config.h"
#include "../src/model.h"
#include "../src/mux.h"
#include "../src/ads.h"
#include "../src/calib.h"
#include "../src/safety.h"
#include "../src/modes.h"
#include "../src/proto.h"

static char g_last_tx[MAX_LINE_BUFFER];
static int g_tx_count = 0;

static void mock_tx_callback(const char* line) {
    strncpy(g_last_tx, line, sizeof(g_last_tx) - 1);
    g_last_tx[sizeof(g_last_tx) - 1] = '\0';
    g_tx_count++;
}

void setUp(void) {
    MuxEngine.init();
    AdcEngine.init(0x48);
    CalibEngine.reset_to_defaults();
    Safety.init();
    Modes.init();
    Proto.init(mock_tx_callback);
    g_last_tx[0] = '\0';
    g_tx_count = 0;
}

void tearDown(void) {
}

// ----------------------------------------------------------------------------
// Test 1: Parser Valid Commands (hello, ping, safe)
// ----------------------------------------------------------------------------
void test_proto_basic_commands(void) {
    char out[MAX_LINE_BUFFER];

    // 1. hello
    bool ok = Proto.process_line("{\"cmd\":\"hello\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"firmware\":\"2.0.0-mega\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"ads_addr\":72") != nullptr);

    // 2. ping
    ok = Proto.process_line("{\"cmd\":\"ping\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"pong\":true") != nullptr);

    // 3. safe
    ok = Proto.process_line("{\"cmd\":\"safe\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"safe\":true") != nullptr);
    TEST_ASSERT_TRUE(Safety.is_safe());
}

// ----------------------------------------------------------------------------
// Test 2: Parser Error Handling (Malformed JSON, Missing cmd, Unknown cmd, Bad param)
// ----------------------------------------------------------------------------
void test_proto_error_handling(void) {
    char out[MAX_LINE_BUFFER];

    // 1. Malformed JSON (not starting with '{')
    bool ok = Proto.process_line("hello world", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"error\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, ERR_BAD_JSON) != nullptr);

    // 2. Missing 'cmd' field
    ok = Proto.process_line("{\"foo\":\"bar\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"error\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, ERR_BAD_PARAM) != nullptr);

    // 3. Unknown command
    ok = Proto.process_line("{\"cmd\":\"destroy_hw\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"error\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, ERR_UNKNOWN_CMD) != nullptr);

    // 4. Source channel out of bounds (> 7)
    ok = Proto.process_line("{\"cmd\":\"set_source\",\"channel\":\"A\",\"source\":9,\"level\":0}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"error\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, ERR_BAD_PARAM) != nullptr);

    // 5. Custom A (D17) PWM Request (Pin A is digital-only!)
    ok = Proto.process_line("{\"cmd\":\"set_custom\",\"pin\":\"A\",\"mode\":\"pwm\",\"value\":128}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"error\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, ERR_NO_PWM_ON_PIN) != nullptr);

    // 6. Custom B (D10) PWM Request (Permitted)
    ok = Proto.process_line("{\"cmd\":\"set_custom\",\"pin\":\"B\",\"mode\":\"pwm\",\"value\":128}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
}

// ----------------------------------------------------------------------------
// Test 3: Mode Transitions & Safety Verification
// ----------------------------------------------------------------------------
void test_mode_transitions(void) {
    char out[MAX_LINE_BUFFER];

    // 1. Switch to INVERTING mode
    bool ok = Proto.process_line("{\"cmd\":\"set_mode\",\"mode\":\"inverting\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"mode\":\"INVERTING\"") != nullptr);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(CircuitMode::INVERTING), static_cast<uint8_t>(Modes.get_mode()));
    TEST_ASSERT_EQUAL_UINT8(1, MuxEngine.fbRoute().current()); // -Vin route active
    TEST_ASSERT_FALSE(Safety.is_safe());

    // 2. In Inverting mode, get_status should report numerical AIN3
    ok = Proto.process_line("{\"cmd\":\"get_status\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"a3\":") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"a3\":null") == nullptr);

    // 3. Switch to OPEN_LOOP mode
    ok = Proto.process_line("{\"cmd\":\"set_mode\",\"mode\":\"open_loop\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"mode\":\"OPEN_LOOP\"") != nullptr);
    TEST_ASSERT_EQUAL_UINT8(0, MuxEngine.fbRoute().current()); // NC route

    // 4. In Open-Loop mode, get_status MUST report "a3":null to protect ADC!
    ok = Proto.process_line("{\"cmd\":\"get_status\"}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"a3\":null") != nullptr);
}

// ----------------------------------------------------------------------------
// Test 4: Automated Gain Search & Saturation Prediction
// ----------------------------------------------------------------------------
void test_gain_search(void) {
    char out[MAX_LINE_BUFFER];

    // 1. Set mode to Inverting
    Modes.set_mode(CircuitMode::INVERTING);

    // 2. Request Target Gain = 10.0x
    bool ok = Proto.process_line("{\"cmd\":\"set_gain\",\"gain\":10.0}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"target\":10.00") != nullptr);
    // Level tap 0 is 100k, Feedback tap 2 is 1M -> (1M+70)/(100k+70) = 9.994x (minimal error against Ron)
    TEST_ASSERT_TRUE(strstr(out, "\"lvl\":0") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"fb\":2") != nullptr);

    // 3. Request Target Gain = 100.0x
    ok = Proto.process_line("{\"cmd\":\"set_gain\",\"gain\":100.0}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    // Level tap 6 is 10k, Feedback tap 2 is 1M -> 1M/10k = 100.0x
    TEST_ASSERT_TRUE(strstr(out, "\"lvl\":6") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"fb\":2") != nullptr);

    // 4. Set mode to Non-Inverting
    Modes.set_mode(CircuitMode::NON_INVERTING);

    // 5. Request Target Gain = 11.0x (1 + 100k/10k = 11.0x)
    ok = Proto.process_line("{\"cmd\":\"set_gain\",\"gain\":11.0}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"actual\":11.") != nullptr);
}

// ----------------------------------------------------------------------------
// Test 5: DC Transfer Sweep Execution
// ----------------------------------------------------------------------------
void test_sweep_execution(void) {
    char out[MAX_LINE_BUFFER];

    Modes.set_mode(CircuitMode::INVERTING);

    // Run sweep from tap 0 to tap 3 with step_ms = 10
    bool ok = Proto.process_line("{\"cmd\":\"sweep\",\"start_lvl\":0,\"end_lvl\":3,\"step_ms\":10}", out, sizeof(out));
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE(strstr(out, "\"status\":\"ok\"") != nullptr);
    TEST_ASSERT_TRUE(strstr(out, "\"points\":4") != nullptr);

    // Check that 4 sweep_pt events were transmitted via callback
    TEST_ASSERT_EQUAL_INT(4, g_tx_count);
    TEST_ASSERT_TRUE(strstr(g_last_tx, "\"event\":\"sweep_pt\"") != nullptr);
}

// ----------------------------------------------------------------------------
// Main Test Runner
// ----------------------------------------------------------------------------
int main(void) {
    UnityBegin("test_phase3.cpp");

    RUN_TEST(test_proto_basic_commands);
    RUN_TEST(test_proto_error_handling);
    RUN_TEST(test_mode_transitions);
    RUN_TEST(test_gain_search);
    RUN_TEST(test_sweep_execution);

    return UnityEnd();
}

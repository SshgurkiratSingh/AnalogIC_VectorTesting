#include "unity.h"
#include "../include/pins.h"
#include "../include/config.h"
#include "../include/generated_tables.h"
#include "../src/model.h"
#include "../src/mux.h"

static CircuitParameters test_params;

void setUp(void) {
    test_params = get_default_circuit_parameters();
}

void tearDown(void) {
}

// ----------------------------------------------------------------------------
// Test 1: Compile-Time Pin Validation and Mapping
// ----------------------------------------------------------------------------
void test_pins_validation(void) {
    // Assert compile-time uniqueness check passes
    TEST_ASSERT_TRUE(pin_validation::are_all_pins_unique());
    TEST_ASSERT_TRUE(pin_validation::no_spi_pins_used());

    // Verify key non-SPI pin assignments for U6
    TEST_ASSERT_EQUAL_UINT8(56, PIN_U6_S0); // A2 (D56)
    TEST_ASSERT_EQUAL_UINT8(57, PIN_U6_S1); // A3 (D57)
    TEST_ASSERT_EQUAL_UINT8(16, PIN_U6_S2); // D16

    // Verify UART3 and I2C pins
    TEST_ASSERT_EQUAL_UINT8(14, PIN_UART3_TX);
    TEST_ASSERT_EQUAL_UINT8(15, PIN_UART3_RX);
    TEST_ASSERT_EQUAL_UINT8(20, PIN_I2C_SDA);
    TEST_ASSERT_EQUAL_UINT8(21, PIN_I2C_SCL);

    // Verify Custom Signals
    TEST_ASSERT_EQUAL_UINT8(10, PIN_CUSTOM_B);
    TEST_ASSERT_EQUAL_UINT8(17, PIN_CUSTOM_A);
}

// ----------------------------------------------------------------------------
// Test 2: Mux Driver, Safe State & Transition Interlocks
// ----------------------------------------------------------------------------
void test_mux_safe_state_and_routing(void) {
    MuxEngine.init();
    MuxCodes initial = MuxEngine.current_codes();

    // Verify all multiplexers boot in the predefined safe state
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.srcA, initial.srcA);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.lvlA, initial.lvlA);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.srcB, initial.srcB);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.lvlB, initial.lvlB);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.outMeas, initial.outMeas);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.fbRoute, initial.fbRoute);
    TEST_ASSERT_EQUAL_UINT8(SAFE_STATE_CODES.fbRes, initial.fbRes);

    // Verify transition to active mode: Inverting
    MuxCodes inverting_target = {4, 7, 2, 6, 0, 1, 0};
    bool ok = MuxEngine.apply_codes(inverting_target);
    TEST_ASSERT_TRUE(ok);

    MuxCodes applied = MuxEngine.current_codes();
    TEST_ASSERT_EQUAL_UINT8(4, applied.srcA);
    TEST_ASSERT_EQUAL_UINT8(1, applied.fbRoute);

    // Verify rejection of invalid / floating channels (>= 8)
    MuxCodes illegal_code = inverting_target;
    illegal_code.srcB = 8;
    TEST_ASSERT_FALSE(MuxEngine.apply_codes(illegal_code));

    // Re-enter safe state
    MuxEngine.enter_safe_state();
    TEST_ASSERT_EQUAL_UINT8(0, MuxEngine.fbRoute().current());
}

// ----------------------------------------------------------------------------
// Test 3: Nodal Model - Open-Loop & Comparator Saturation
// ----------------------------------------------------------------------------
void test_nodal_model_open_loop(void) {
    MuxCodes codes = {6, 7, 7, 7, 0, 0, 0}; // Route 0 = NC
    // Source A = 3.3V (Inter1), Source B = 2.5V (Inter2)
    // V_P > V_N -> Expected +Vsat (+12.5V)
    ModelOutput out = solve_circuit(codes, 3.3f, 2.5f, test_params);

    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.5f, out.vout);
    TEST_ASSERT_TRUE(out.saturated);
    TEST_ASSERT_FALSE(out.ain3_safe); // Unsafe to sample AIN3 in open-loop

    // Invert inputs: Source A = 2.5V, Source B = 3.3V
    // V_P < V_N -> Expected -Vsat (-12.5V)
    out = solve_circuit(codes, 2.5f, 3.3f, test_params);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.5f, out.vout);
    TEST_ASSERT_TRUE(out.saturated);
    TEST_ASSERT_TRUE(out.negative_unmeasurable);
}

// ----------------------------------------------------------------------------
// Test 4: Nodal Model - Inverting Amplifier & Virtual Ground
// ----------------------------------------------------------------------------
void test_nodal_model_inverting(void) {
    // Mode: Inverting (SrcA=GND(4), SrcB=Custom(2), LvlB=Tap 6 (10k), FB_Res=Tap 0 (100k), FB_Route=1 (-Vin))
    MuxCodes codes = {4, 7, 2, 6, 0, 1, 0};

    // Input: 0.8V raw on custom signal -> effective after 0.3V diode: 0.5V
    float vs_b_raw = 0.8f;
    ModelOutput out = solve_circuit(codes, 0.0f, vs_b_raw, test_params);

    // Rn_B = 10k + 70 = 10070 ohm
    // Rf   = 100k + 70 = 100070 ohm
    // Ideal gain Av = -Rf / Rn_B = -100070 / 10070 = -9.9374
    // Expected Vout = -9.9374 * 0.5V = -4.9687V
    TEST_ASSERT_FLOAT_WITHIN(0.05f, -4.97f, out.vout);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, out.vn); // Virtual ground check
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, out.vp);
    TEST_ASSERT_FALSE(out.saturated);
    TEST_ASSERT_TRUE(out.ain3_safe); // Safe to read AIN3 (at virtual ground)
    TEST_ASSERT_TRUE(out.negative_unmeasurable); // Output is negative

    // Large input: 2.3V raw -> 2.0V effective -> Expected -19.87V -> Hits -Vsat (-12.5V)
    out = solve_circuit(codes, 0.0f, 2.3f, test_params);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.5f, out.vout);
    TEST_ASSERT_TRUE(out.saturated);
}

// ----------------------------------------------------------------------------
// Test 5: Nodal Model - Non-Inverting Amplifier & Gain Calculation
// ----------------------------------------------------------------------------
void test_nodal_model_non_inverting(void) {
    // Mode: Non-Inverting (SrcA=Custom(2), LvlA=Tap 7(0 ohm), SrcB=GND(4), LvlB=Tap 6(10k), FB_Res=Tap 6(10k), FB_Route=1)
    MuxCodes codes = {2, 7, 4, 6, 0, 1, 6};

    // Input: 0.8V raw -> 0.5V effective after 0.3V diode
    float vs_a_raw = 0.8f;
    ModelOutput out = solve_circuit(codes, vs_a_raw, 0.0f, test_params);

    // Rn_A = 70 ohm (tap 7)
    // V+ = 0.5V * (10000 / 10070) = 0.4965V
    // Rn_B = 10k + 70 = 10070 ohm
    // Inverting ground leg R_in_neg = 10070 || 10000 = 5017.4 ohm
    // Rf = 10k + 70 = 10070 ohm
    // Closed-loop gain = 1 + Rf / R_in_neg = 1 + 10070 / 5017.4 = 3.007
    // Expected Vout = 0.4965V * 3.007 = 1.493V
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.49f, out.vout);
    TEST_ASSERT_FALSE(out.saturated);
    TEST_ASSERT_FALSE(out.negative_unmeasurable);
    TEST_ASSERT_TRUE(out.ain3_safe);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, out.vp, out.vn); // Negative feedback tracking
}

// ----------------------------------------------------------------------------
// Test 6: Nodal Model - Voltage Follower (Buffer)
// ----------------------------------------------------------------------------
void test_nodal_model_follower(void) {
    // Mode: Follower (SrcA=Custom(2), LvlA=Tap 7(0 ohm), SrcB=NC(1), LvlB=Tap 7, FB_Res=Tap 7(0 ohm), FB_Route=1)
    MuxCodes codes = {2, 7, 1, 7, 0, 1, 7};

    float vs_a_raw = 1.8f; // effective: 1.5V
    ModelOutput out = solve_circuit(codes, vs_a_raw, 0.0f, test_params);

    // Follower output tracks V+ almost exactly
    TEST_ASSERT_FLOAT_WITHIN(0.02f, 1.49f, out.vout);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, out.vp, out.vn);
    TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.0f, out.gain_ideal);
    TEST_ASSERT_FALSE(out.saturated);
    TEST_ASSERT_TRUE(out.ain3_safe);
}

// ----------------------------------------------------------------------------
// Test 7: Schmitt Trigger Hysteresis & Thresholds
// ----------------------------------------------------------------------------
void test_schmitt_hysteresis(void) {
    // Mode: Schmitt Inverting (SrcA=Inter1(3.3V), LvlA=Tap 7(0 ohm), SrcB=Custom(2), LvlB=Tap 7, FB_Res=Tap 0(100k), FB_Route=2 (+Vin))
    MuxCodes codes = {6, 7, 2, 7, 0, 2, 0};

    // Calculate thresholds for 3.3V reference
    float vs_a_eff = 3.3f - 0.3f; // 3.0V
    SchmittThresholds st = compute_schmitt_thresholds(7, 0, vs_a_eff, test_params);

    TEST_ASSERT_TRUE(st.v_utp > st.v_ltp);
    TEST_ASSERT_TRUE(st.v_hysteresis > 0.0f);

    // Initial state: Vout is HIGH (+12.5V)
    // Test input below V_utp -> output remains HIGH (+12.5V)
    ModelOutput out = solve_circuit(codes, 3.3f, st.v_utp - 0.1f + 0.3f, test_params, 12.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.5f, out.vout);

    // Input rises above V_utp -> output flips to LOW (-12.5V)
    out = solve_circuit(codes, 3.3f, st.v_utp + 0.1f + 0.3f, test_params, 12.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.5f, out.vout);

    // State is now LOW (-12.5V)
    // Input falls below V_utp but stays above V_ltp -> output remains LOW (-12.5V)
    out = solve_circuit(codes, 3.3f, st.v_ltp + 0.1f + 0.3f, test_params, -12.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -12.5f, out.vout);

    // Input falls below V_ltp -> output flips back to HIGH (+12.5V)
    out = solve_circuit(codes, 3.3f, st.v_ltp - 0.1f + 0.3f, test_params, -12.5f);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 12.5f, out.vout);
}

// ----------------------------------------------------------------------------
// Test 8: Generated Mode Table Validation
// ----------------------------------------------------------------------------
void test_generated_mode_table(void) {
    TEST_ASSERT_EQUAL_UINT8(8, DEFINED_MODE_COUNT);

    for (uint8_t i = 0; i < DEFINED_MODE_COUNT; ++i) {
        ProgmemModeDef m = PROGMEM_MODES[i];
        TEST_ASSERT_TRUE(m.codes.srcA < 8);
        TEST_ASSERT_TRUE(m.codes.lvlA < 8);
        TEST_ASSERT_TRUE(m.codes.srcB < 8);
        TEST_ASSERT_TRUE(m.codes.lvlB < 8);
        TEST_ASSERT_TRUE(m.codes.outMeas < 8);
        TEST_ASSERT_TRUE(m.codes.fbRoute < 8);
        TEST_ASSERT_TRUE(m.codes.fbRes < 8);

        // Verification of safety flag consistency
        if (m.closed_loop) {
            TEST_ASSERT_TRUE(m.safe_ain3);
        } else {
            TEST_ASSERT_FALSE(m.safe_ain3);
        }
    }
}

// ----------------------------------------------------------------------------
// Test Runner Main
// ----------------------------------------------------------------------------
int main(void) {
    UnityBegin("test_phase1.cpp");

    RUN_TEST(test_pins_validation);
    RUN_TEST(test_mux_safe_state_and_routing);
    RUN_TEST(test_nodal_model_open_loop);
    RUN_TEST(test_nodal_model_inverting);
    RUN_TEST(test_nodal_model_non_inverting);
    RUN_TEST(test_nodal_model_follower);
    RUN_TEST(test_schmitt_hysteresis);
    RUN_TEST(test_generated_mode_table);

    return UnityEnd();
}

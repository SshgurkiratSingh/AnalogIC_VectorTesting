#pragma once
#include <stdint.h>
#include <stddef.h>

/**
 * @file config.h
 * @brief System constants, electrical safety thresholds, default timings, and error codes.
 */

// ============================================================================
// Protocol & Firmware Metadata
// ============================================================================
constexpr uint8_t PROTOCOL_VERSION      = 1;
constexpr const char* FIRMWARE_VERSION  = "2.0.0-mega";
constexpr uint32_t SERIAL_BAUD_RATE     = 115200;
constexpr size_t MAX_LINE_BUFFER        = 256;

// ============================================================================
// Timing Parameters
// ============================================================================
constexpr uint32_t DEFAULT_SETTLE_US    = 1000;   // Settling delay after select change (1 ms)
constexpr uint32_t WATCHDOG_TIMEOUT_MS  = 5000;   // 5.0 seconds safety watchdog
constexpr uint32_t MAX_SWEEP_STEPS      = 100;
constexpr uint32_t MIN_SWEEP_DWELL_MS   = 20;

// ============================================================================
// Electrical Safety Limits & Thresholds
// ============================================================================
constexpr float MUX_SAFE_MAX_V          = 5.0f;   // CD74HC4067 VCC limit
constexpr float MUX_SAFE_MIN_V          = 0.0f;   // CD74HC4067 GND limit

constexpr float ADC_SAFE_MAX_V          = 5.0f;   // ADS1115 analog input max
constexpr float ADC_SAFE_MIN_V          = 0.0f;   // ADS1115 single-ended min

constexpr float OPAMP_VCC_POS           = 15.0f;  // +15V rail
constexpr float OPAMP_VCC_NEG           = -15.0f; // -15V rail
constexpr float OPAMP_VSAT_POS_DEFAULT  = 12.5f;  // Estimated positive saturation
constexpr float OPAMP_VSAT_NEG_DEFAULT  = -12.5f; // Estimated negative saturation
constexpr float OPAMP_A_OL_DEFAULT      = 200000.0f; // Open-loop DC gain

constexpr float GROUND_RESISTOR_OHMS    = 10000.0f; // 10k fixed ground legs (R1, R17, R25)
constexpr float MUX_RON_OHMS_DEFAULT    = 70.0f;    // CD74HC4067 typical on-resistance

constexpr float DIODE_SCHOTTKY_DROP_V   = 0.30f;  // D2, D3 forward drop
constexpr float DIODE_SILICON_DROP_V    = 0.65f;  // D4, D5 forward drop
constexpr float ZENER_D1_VOLTAGE        = 4.7f;   // D1 clamp breakdown voltage

// Noise floor threshold for valid gain calculation (avoid 0/0 division on noise)
constexpr float VIN_NOISE_FLOOR_V       = 0.020f; // 20 mV

// ============================================================================
// Error Codes (Canonical String Literals for Protocol)
// ============================================================================
#define ERR_BAD_JSON        "BAD_JSON"
#define ERR_UNKNOWN_CMD     "UNKNOWN_CMD"
#define ERR_BAD_PARAM       "BAD_PARAM"
#define ERR_UNSAFE_COMBO    "UNSAFE_COMBO"
#define ERR_NOT_CALIBRATED  "NOT_CALIBRATED"
#define ERR_HW_UNKNOWN      "HW_UNKNOWN"
#define ERR_ADS_MISSING     "ADS_MISSING"
#define ERR_NO_PWM_ON_PIN   "NO_PWM_ON_PIN"
#define ERR_BUSY            "BUSY"
#define ERR_WATCHDOG        "WATCHDOG"

// ============================================================================
// Core Enumerations & Data Structures
// ============================================================================
enum class MuxId : uint8_t {
    SRC_B    = 0,  // U4 (Source B)
    LVL_B    = 1,  // U6 (Level B)
    SRC_A    = 2,  // U7 (Source A)
    LVL_A    = 3,  // U8 (Level A)
    OUT_MEAS = 4,  // U2 (Output Measurement)
    FB_ROUTE = 5,  // U10 (Feedback Route)
    FB_RES   = 6   // U9 (Feedback Resistor)
};

constexpr uint8_t TOTAL_MUX_COUNT = 7;

struct MuxCodes {
    uint8_t srcA;
    uint8_t lvlA;
    uint8_t srcB;
    uint8_t lvlB;
    uint8_t outMeas;
    uint8_t fbRoute;
    uint8_t fbRes;
};

// Default Safe State Codes
// Route NC (0), Sources GND (4) or NC (1), Resistors largest tap (0)
constexpr MuxCodes SAFE_STATE_CODES = {
    4, // srcA: GND
    0, // lvlA: 100k
    4, // srcB: GND
    0, // lvlB: 100k
    0, // outMeas: 100k
    0, // fbRoute: NC
    0  // fbRes: 100k
};

// Telemetry Frame Status Flags
namespace FrameFlags {
    constexpr uint8_t SATURATED             = 1 << 0; // Output saturated (+Vsat or -Vsat)
    constexpr uint8_t NEG_UNMEASURABLE      = 1 << 1; // Negative Vout cannot be converted
    constexpr uint8_t CLIPPED_BY_CLAMP      = 1 << 2; // Signal clamped by D1 or ESD
    constexpr uint8_t AIN3_SUPPRESSED       = 1 << 3; // AIN3 skipped for electrical safety
    constexpr uint8_t VIRTUAL_GND_FAIL      = 1 << 4; // Inverting node V- drifted from 0V
    constexpr uint8_t FAULT_ACTIVE          = 1 << 5; // System fault active
}

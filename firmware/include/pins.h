#pragma once
#include <stdint.h>
#include <stddef.h>

/**
 * @file pins.h
 * @brief Complete pin assignments and compile-time duplicate pin validation for Arduino Mega 2560.
 */

// ============================================================================
// Communication Buses
// ============================================================================
constexpr uint8_t PIN_UART0_RX   = 0;   // USB Serial RX
constexpr uint8_t PIN_UART0_TX   = 1;   // USB Serial TX

constexpr uint8_t PIN_UART3_TX   = 14;  // Serial3 TX3 (D14) to ESP32 RX (via level shift/divider)
constexpr uint8_t PIN_UART3_RX   = 15;  // Serial3 RX3 (D15) from ESP32 TX

constexpr uint8_t PIN_I2C_SDA    = 20;  // Wire SDA (D20) to ADS1115 Pin 9
constexpr uint8_t PIN_I2C_SCL    = 21;  // Wire SCL (D21) to ADS1115 Pin 10

// ============================================================================
// Analog Generator & Custom Signal Outputs
// ============================================================================
constexpr uint8_t PIN_CUSTOM_B   = 10;  // Custom Signal B: Timer 2 (OC2A) 8-bit PWM
constexpr uint8_t PIN_CUSTOM_A   = 17;  // Custom Signal A: Digital GPIO (No HW PWM, PH0)

// ============================================================================
// Multiplexer Address Lines (S0=LSB, S1, S2)
// S3 is assumed tied to GND; all multiplexer ~E lines are tied to GND.
// ============================================================================
// Source Mux B (U4, page 2)
constexpr uint8_t PIN_U4_S0      = 11;
constexpr uint8_t PIN_U4_S1      = 12;
constexpr uint8_t PIN_U4_S2      = 13;

// Level Mux B (U6, page 2) - Non-SPI pins (A2/D56, A3/D57)
constexpr uint8_t PIN_U6_S0      = 56;  // Mega Pin A2 (digital pin 56)
constexpr uint8_t PIN_U6_S1      = 57;  // Mega Pin A3 (digital pin 57)
constexpr uint8_t PIN_U6_S2      = 16;  // D16

// Source Mux A (U7, page 4)
constexpr uint8_t PIN_U7_S0      = 18;  // D18
constexpr uint8_t PIN_U7_S1      = 19;  // D19
constexpr uint8_t PIN_U7_S2      = 54;  // Mega Pin A0 (digital pin 54)

// Level Mux A (U8, page 4)
constexpr uint8_t PIN_U8_S0      = 55;  // Mega Pin A1 (digital pin 55)
constexpr uint8_t PIN_U8_S1      = 22;  // D22
constexpr uint8_t PIN_U8_S2      = 23;  // D23

// Output Measurement Mux (U2, page 5 "L")
constexpr uint8_t PIN_U2_S0      = 24;  // D24
constexpr uint8_t PIN_U2_S1      = 25;  // D25
constexpr uint8_t PIN_U2_S2      = 26;  // D26

// Feedback Route Mux (U10, page 5 "M")
constexpr uint8_t PIN_U10_S0     = 27;  // D27
constexpr uint8_t PIN_U10_S1     = 28;  // D28
constexpr uint8_t PIN_U10_S2     = 29;  // D29

// Feedback Resistor Mux (U9, page 5 "R")
constexpr uint8_t PIN_U9_S0      = 30;  // D30
constexpr uint8_t PIN_U9_S1      = 31;  // D31
constexpr uint8_t PIN_U9_S2      = 32;  // D32

// ============================================================================
// Compile-Time Duplicate Pin Verification (C++11 Strict Constexpr)
// ============================================================================
namespace pin_validation {

constexpr uint8_t ALL_ASSIGNED_PINS[] = {
    PIN_UART0_RX, PIN_UART0_TX,
    PIN_UART3_TX, PIN_UART3_RX,
    PIN_I2C_SDA, PIN_I2C_SCL,
    PIN_CUSTOM_B, PIN_CUSTOM_A,
    PIN_U4_S0, PIN_U4_S1, PIN_U4_S2,
    PIN_U6_S0, PIN_U6_S1, PIN_U6_S2,
    PIN_U7_S0, PIN_U7_S1, PIN_U7_S2,
    PIN_U8_S0, PIN_U8_S1, PIN_U8_S2,
    PIN_U2_S0, PIN_U2_S1, PIN_U2_S2,
    PIN_U10_S0, PIN_U10_S1, PIN_U10_S2,
    PIN_U9_S0, PIN_U9_S1, PIN_U9_S2
};

constexpr int NUM_PINS = sizeof(ALL_ASSIGNED_PINS) / sizeof(ALL_ASSIGNED_PINS[0]);

constexpr bool check_no_dup(const uint8_t* arr, int i, int j, int n) {
    return (i >= n) ? true :
           (j >= n) ? check_no_dup(arr, i + 1, i + 2, n) :
           (arr[i] == arr[j]) ? false :
           check_no_dup(arr, i, j + 1, n);
}

constexpr bool check_no_spi(const uint8_t* arr, int i, int n) {
    return (i >= n) ? true :
           (arr[i] >= 50 && arr[i] <= 53) ? false :
           check_no_spi(arr, i + 1, n);
}

constexpr bool are_all_pins_unique() {
    return check_no_dup(ALL_ASSIGNED_PINS, 0, 1, NUM_PINS);
}

constexpr bool no_spi_pins_used() {
    return check_no_spi(ALL_ASSIGNED_PINS, 0, NUM_PINS);
}

static_assert(check_no_dup(ALL_ASSIGNED_PINS, 0, 1, NUM_PINS),
              "CRITICAL PIN ERROR: Duplicate pin assignment detected in pins.h!");
static_assert(check_no_spi(ALL_ASSIGNED_PINS, 0, NUM_PINS),
              "CRITICAL PIN ERROR: SPI pin (D50-D53) allocated in violation of user constraint!");

} // namespace pin_validation


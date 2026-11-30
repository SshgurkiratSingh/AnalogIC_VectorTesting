#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/**
 * @file calib.h
 * @brief EEPROM-persisted calibration structure with CRC32 protection and calibration management.
 */

constexpr uint32_t CALIBRATION_MAGIC   = 0x414E414C; // "ANAL"
constexpr uint16_t CALIBRATION_VERSION = 1;
constexpr uint16_t EEPROM_CALIB_START  = 0;

struct CalibrationPayload {
    uint32_t magic;
    uint16_t version;

    // ADC per-channel calibration
    float ain_gain[4];
    float ain_offset_v[4];

    // Measured Resistor Tables (Ohms)
    float level_b_taps[8];
    float level_a_taps[8];
    float fb_res_taps[8];
    float out_meas_taps[8];

    // Measured Ground Legs (Ohms)
    float rg_inverting;
    float rg_non_inverting;
    float rg_out_meas;

    // Measured Diode Characteristics
    float diode_drop_a;
    float diode_drop_b;

    // Custom Signal DAC Calibration
    float dac_gain;
    float dac_offset_mv;
};

struct CalibrationRecord {
    CalibrationPayload payload;
    uint32_t crc32;
};

class CalibrationManager {
public:
    CalibrationManager();

    /**
     * @brief Loads calibration data from EEPROM and validates CRC32 and version.
     */
    bool load();

    /**
     * @brief Computes CRC32 and persists current calibration to EEPROM.
     */
    bool save();

    /**
     * @brief Resets current calibration to nominal factory defaults.
     */
    void reset_to_defaults();

    /**
     * @brief Returns true if active calibration is verified valid.
     */
    bool is_valid() const { return _is_valid; }

    CalibrationRecord record;

    static uint32_t compute_crc32(const uint8_t* data, size_t length);

#if defined(HOST_TEST)
    void mock_corrupt_crc() {
        CalibrationRecord* rec = reinterpret_cast<CalibrationRecord*>(_mock_eeprom + EEPROM_CALIB_START);
        rec->crc32 ^= 0xFFFFFFFF;
    }
    void mock_corrupt_magic() {
        CalibrationRecord* rec = reinterpret_cast<CalibrationRecord*>(_mock_eeprom + EEPROM_CALIB_START);
        rec->payload.magic = 0xDEADBEEF;
    }
    uint8_t* get_mock_eeprom() { return _mock_eeprom; }
#endif

private:
    bool _is_valid;

#if defined(HOST_TEST)
    uint8_t _mock_eeprom[1024];
#endif
};

extern CalibrationManager CalibEngine;

#include "calib.h"
#include "ads.h"
#include "model.h"
#include <string.h>

#if defined(ARDUINO)
#include <EEPROM.h>
#endif

// Standard IEEE 802.3 CRC32 implementation
uint32_t CalibrationManager::compute_crc32(const uint8_t* data, size_t length) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; ++i) {
        uint8_t byte = data[i];
        crc ^= byte;
        for (uint8_t j = 0; j < 8; ++j) {
            uint32_t mask = -(crc & 1);
            crc = (crc >> 1) ^ (0xEDB88320 & mask);
        }
    }
    return ~crc;
}

CalibrationManager::CalibrationManager() : _is_valid(false) {
#if defined(HOST_TEST)
    memset(_mock_eeprom, 0xFF, sizeof(_mock_eeprom));
#endif
    reset_to_defaults();
}

void CalibrationManager::reset_to_defaults() {
    CircuitParameters def = get_default_circuit_parameters();

    record.payload.magic = CALIBRATION_MAGIC;
    record.payload.version = CALIBRATION_VERSION;

    for (int i = 0; i < 4; ++i) {
        record.payload.ain_gain[i] = 1.0f;
        record.payload.ain_offset_v[i] = 0.0f;
    }

    for (int i = 0; i < 8; ++i) {
        record.payload.level_b_taps[i] = def.level_b_taps[i];
        record.payload.level_a_taps[i] = def.level_a_taps[i];
        record.payload.fb_res_taps[i] = def.fb_res_taps[i];
        record.payload.out_meas_taps[i] = def.out_meas_taps[i];
    }

    record.payload.rg_inverting = def.rg_neg;
    record.payload.rg_non_inverting = def.rg_pos;
    record.payload.rg_out_meas = def.rg_out_meas;

    record.payload.diode_drop_a = def.diode_drop_a;
    record.payload.diode_drop_b = def.diode_drop_b;

    record.payload.dac_gain = 1.0f;
    record.payload.dac_offset_mv = 0.0f;

    record.crc32 = compute_crc32(reinterpret_cast<const uint8_t*>(&record.payload), sizeof(CalibrationPayload));
    _is_valid = false; // Fresh defaults are uncalibrated until saved/verified
}

bool CalibrationManager::load() {
#if defined(HOST_TEST)
    memcpy(&record, _mock_eeprom + EEPROM_CALIB_START, sizeof(CalibrationRecord));
#else
    EEPROM.get(EEPROM_CALIB_START, record);
#endif

    // Validate Magic Identifier
    if (record.payload.magic != CALIBRATION_MAGIC) {
        _is_valid = false;
        return false;
    }

    // Validate Version
    if (record.payload.version != CALIBRATION_VERSION) {
        _is_valid = false;
        return false;
    }

    // Validate CRC32
    uint32_t expected_crc = compute_crc32(
        reinterpret_cast<const uint8_t*>(&record.payload),
        sizeof(CalibrationPayload)
    );

    if (record.crc32 != expected_crc) {
        _is_valid = false;
        return false;
    }

    // Apply ADC channel calibration factors
    for (int i = 0; i < 4; ++i) {
        AdcEngine.channel_gain[i] = record.payload.ain_gain[i];
        AdcEngine.channel_offset_v[i] = record.payload.ain_offset_v[i];
    }

    _is_valid = true;
    return true;
}

bool CalibrationManager::save() {
    record.payload.magic = CALIBRATION_MAGIC;
    record.payload.version = CALIBRATION_VERSION;

    record.crc32 = compute_crc32(
        reinterpret_cast<const uint8_t*>(&record.payload),
        sizeof(CalibrationPayload)
    );

#if defined(HOST_TEST)
    memcpy(_mock_eeprom + EEPROM_CALIB_START, &record, sizeof(CalibrationRecord));
#else
    EEPROM.put(EEPROM_CALIB_START, record);
#endif

    _is_valid = true;
    return true;
}

CalibrationManager CalibEngine;

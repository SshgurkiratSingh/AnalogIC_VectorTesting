#include "ads.h"
#include <math.h>

#if defined(ARDUINO)
#include <Wire.h>
#else
#include <string.h>
#endif

// ADS1115 Register Pointers
constexpr uint8_t ADS_REG_CONVERT = 0x00;
constexpr uint8_t ADS_REG_CONFIG  = 0x01;

Ads1115Driver::Ads1115Driver()
    : _address(0x48),
      _connected(false),
      _pga(AdsPga::FS_4_096V),
      _data_rate(AdsDataRate::SPS_128),
      _lsb_volts(0.000125f) {
    for (int i = 0; i < 4; ++i) {
        channel_gain[i] = 1.0f;
        channel_offset_v[i] = 0.0f;
#if defined(HOST_TEST)
        _mock_voltages[i] = 0.0f;
#endif
    }
}

float Ads1115Driver::pga_to_lsb(AdsPga pga) const {
    switch (pga) {
        case AdsPga::FS_6_144V: return 0.0001875f;
        case AdsPga::FS_4_096V: return 0.0001250f;
        case AdsPga::FS_2_048V: return 0.0000625f;
        case AdsPga::FS_1_024V: return 0.00003125f;
        case AdsPga::FS_0_512V: return 0.000015625f;
        case AdsPga::FS_0_256V: return 0.0000078125f;
        default: return 0.0001250f;
    }
}

uint8_t Ads1115Driver::scan_bus() {
#if defined(HOST_TEST)
    if (_connected) return _address;
    _connected = true;
    _address = 0x48;
    return _address;
#else
    // Scan addresses 0x48, 0x49, 0x4A, 0x4B
    for (uint8_t addr = 0x48; addr <= 0x4B; ++addr) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            _address = addr;
            _connected = true;
            return addr;
        }
    }
    _connected = false;
    return 0;
#endif
}

bool Ads1115Driver::init(uint8_t i2c_addr) {
#if defined(ARDUINO)
    Wire.begin();
    Wire.setClock(400000); // 400 kHz Fast-Mode
#endif

    if (i2c_addr != 0) {
        _address = i2c_addr;
    } else {
        if (scan_bus() == 0) {
            _connected = false;
            return false;
        }
    }

    _pga = AdsPga::FS_6_144V;
    _data_rate = AdsDataRate::SPS_128;
    for (int i = 0; i < 4; ++i) {
        channel_gain[i] = 1.0f;
        channel_offset_v[i] = 0.0f;
    }
    _lsb_volts = pga_to_lsb(_pga);

#if defined(HOST_TEST)
    _connected = true;
    return true;
#else
    // Test read of config register
    uint16_t cfg = 0;
    if (read_register(ADS_REG_CONFIG, cfg)) {
        _connected = true;
        return true;
    }
    _connected = false;
    return false;
#endif
}

void Ads1115Driver::set_pga(AdsPga pga) {
    _pga = pga;
    _lsb_volts = pga_to_lsb(pga);
}

void Ads1115Driver::set_data_rate(AdsDataRate dr) {
    _data_rate = dr;
}

uint16_t Ads1115Driver::build_config_register(uint8_t channel) const {
    // OS[15] = 1 (start conversion)
    // MUX[14:12] = 100 (AIN0), 101 (AIN1), 110 (AIN2), 111 (AIN3)
    // PGA[11:9] = pga
    // MODE[8] = 1 (single-shot)
    // DR[7:5] = data_rate
    // COMP_MODE[4] = 0
    // COMP_POL[3] = 0
    // COMP_LAT[2] = 0
    // COMP_QUE[1:0] = 11 (disable comparator)
    uint16_t mux_bits = (0x04 | (channel & 0x03)) << 12;
    uint16_t pga_bits = (static_cast<uint8_t>(_pga) & 0x07) << 9;
    uint16_t dr_bits  = (static_cast<uint8_t>(_data_rate) & 0x07) << 5;

    return 0x8000 | mux_bits | pga_bits | 0x0100 | dr_bits | 0x0003;
}

bool Ads1115Driver::write_register(uint8_t reg, uint16_t value) {
#if defined(HOST_TEST)
    (void)reg; (void)value;
    return _connected;
#else
    Wire.beginTransmission(_address);
    Wire.write(reg);
    Wire.write(static_cast<uint8_t>(value >> 8));
    Wire.write(static_cast<uint8_t>(value & 0xFF));
    return (Wire.endTransmission() == 0);
#endif
}

bool Ads1115Driver::read_register(uint8_t reg, uint16_t& value) {
#if defined(HOST_TEST)
    (void)reg; (void)value;
    return _connected;
#else
    Wire.beginTransmission(_address);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return false;

    if (Wire.requestFrom(static_cast<int>(_address), 2) != 2) return false;
    uint8_t msb = Wire.read();
    uint8_t lsb = Wire.read();
    value = (static_cast<uint16_t>(msb) << 8) | lsb;
    return true;
#endif
}

AdcSampleResult Ads1115Driver::read_channel(uint8_t channel, uint8_t num_samples) {
    AdcSampleResult res;
    res.voltage = 0.0f;
    res.noise_sigma = 0.0f;
    res.raw_counts = 0;
    res.valid = false;

    if (channel > 3 || !_connected) {
        return res;
    }

    if (num_samples < 1) num_samples = 1;
    if (num_samples > 16) num_samples = 16;

    float samples[16];
    int16_t counts[16];

    for (uint8_t i = 0; i < num_samples; ++i) {
#if defined(HOST_TEST)
        // In host test mode, return injected mock voltage with nominal conversion and clamp to 16-bit range
        float v_injected = _mock_voltages[channel];
        float counts_f = v_injected / _lsb_volts;
        if (counts_f > 32767.0f) counts_f = 32767.0f;
        if (counts_f < -32768.0f) counts_f = -32768.0f;
        int16_t raw = static_cast<int16_t>(counts_f);
        counts[i] = raw;
        samples[i] = raw * _lsb_volts;
#else
        // 1. Initiate single-shot conversion
        uint16_t config = build_config_register(channel);
        if (!write_register(ADS_REG_CONFIG, config)) {
            return res;
        }

        // 2. Poll for conversion completion (OS bit 15 becomes 1)
        uint16_t poll_val = 0;
        uint32_t t0 = millis();
        bool ready = false;
        while (millis() - t0 < 30) {
            if (read_register(ADS_REG_CONFIG, poll_val)) {
                if (poll_val & 0x8000) {
                    ready = true;
                    break;
                }
            }
            delayMicroseconds(500);
        }

        if (!ready) {
            return res; // Conversion timeout
        }

        // 3. Read 16-bit conversion result
        uint16_t raw_unsigned = 0;
        if (!read_register(ADS_REG_CONVERT, raw_unsigned)) {
            return res;
        }

        int16_t raw = static_cast<int16_t>(raw_unsigned);
        counts[i] = raw;
        samples[i] = raw * _lsb_volts;
#endif
    }

    // Sort samples for median selection (insertion sort)
    for (uint8_t i = 1; i < num_samples; ++i) {
        float key = samples[i];
        int16_t count_key = counts[i];
        int j = i - 1;
        while (j >= 0 && samples[j] > key) {
            samples[j + 1] = samples[j];
            counts[j + 1] = counts[j];
            j--;
        }
        samples[j + 1] = key;
        counts[j + 1] = count_key;
    }

    // Median result
    float median_v = samples[num_samples / 2];
    res.raw_counts = counts[num_samples / 2];

    // Compute standard deviation (noise)
    if (num_samples > 1) {
        float sum = 0.0f;
        for (uint8_t i = 0; i < num_samples; ++i) sum += samples[i];
        float mean = sum / num_samples;
        float var_sum = 0.0f;
        for (uint8_t i = 0; i < num_samples; ++i) {
            float d = samples[i] - mean;
            var_sum += d * d;
        }
        res.noise_sigma = sqrtf(var_sum / (num_samples - 1));
    } else {
        res.noise_sigma = 0.0f;
    }

    // Apply calibration gain and offset
    res.voltage = (median_v - channel_offset_v[channel]) * channel_gain[channel];
    res.valid = true;
    return res;
}

Ads1115Driver AdcEngine;

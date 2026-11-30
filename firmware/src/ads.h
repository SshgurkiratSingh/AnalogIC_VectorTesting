#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"

/**
 * @file ads.h
 * @brief ADS1115 16-Bit I2C ADC driver with single-shot sampling, median filter, and auto-detect.
 */

enum class AdsPga : uint8_t {
    FS_6_144V = 0x00, // +/-6.144V (187.5 uV/LSB)
    FS_4_096V = 0x01, // +/-4.096V (125.0 uV/LSB) - Default for 5V rail
    FS_2_048V = 0x02, // +/-2.048V (62.5 uV/LSB)
    FS_1_024V = 0x03, // +/-1.024V (31.25 uV/LSB)
    FS_0_512V = 0x04, // +/-0.512V (15.625 uV/LSB)
    FS_0_256V = 0x05  // +/-0.256V (7.8125 uV/LSB)
};

enum class AdsDataRate : uint8_t {
    SPS_8   = 0x00,
    SPS_16  = 0x01,
    SPS_32  = 0x02,
    SPS_64  = 0x03,
    SPS_128 = 0x04, // Default (7.81 ms conversion)
    SPS_250 = 0x05,
    SPS_475 = 0x06,
    SPS_860 = 0x07
};

struct AdcSampleResult {
    float voltage;     // Filtered voltage (V)
    float noise_sigma; // Noise standard deviation (V)
    int16_t raw_counts;// Median raw 16-bit count
    bool valid;        // True if conversion succeeded
};

class Ads1115Driver {
public:
    Ads1115Driver();

    /**
     * @brief Scans I2C bus across 0x48..0x4B and returns detected address, or 0 if missing.
     */
    uint8_t scan_bus();

    /**
     * @brief Initialize ADC hardware interface on detected or specified address.
     */
    bool init(uint8_t i2c_addr = 0);

    /**
     * @brief Configure Programmable Gain Amplifier.
     */
    void set_pga(AdsPga pga);

    /**
     * @brief Configure ADC data rate.
     */
    void set_data_rate(AdsDataRate dr);

    /**
     * @brief Sample a single-ended ADC channel (0..3) with optional multi-sample median filtering.
     *
     * @param channel AIN0..AIN3 (0..3).
     * @param num_samples Number of samples for averaging/median (default 1, max 16).
     * @return AdcSampleResult Filtered voltage, noise sigma, and validity flag.
     */
    AdcSampleResult read_channel(uint8_t channel, uint8_t num_samples = 1);

    /**
     * @brief Returns true if ADS1115 hardware is connected and responding.
     */
    bool is_connected() const { return _connected; }

    uint8_t get_address() const { return _address; }
    AdsPga get_pga() const { return _pga; }
    AdsDataRate get_data_rate() const { return _data_rate; }

    // Calibration correction factors
    float channel_gain[4];
    float channel_offset_v[4];

#if defined(HOST_TEST)
    // Host mock injection
    void mock_set_connected(bool conn) { _connected = conn; }
    void mock_set_channel_voltage(uint8_t ch, float v) {
        if (ch < 4) _mock_voltages[ch] = v;
    }
#endif

private:
    uint8_t _address;
    bool _connected;
    AdsPga _pga;
    AdsDataRate _data_rate;
    float _lsb_volts;

    float pga_to_lsb(AdsPga pga) const;
    uint16_t build_config_register(uint8_t channel) const;
    bool write_register(uint8_t reg, uint16_t value);
    bool read_register(uint8_t reg, uint16_t& value);

#if defined(HOST_TEST)
    float _mock_voltages[4];
#endif
};

extern Ads1115Driver AdcEngine;

#if defined(ARDUINO)
#include <Arduino.h>
#include "config.h"
#include "pins.h"
#include "mux.h"
#include "ads.h"
#include "calib.h"
#include "safety.h"
#include "modes.h"
#include "proto.h"

static char g_serial0_buf[MAX_LINE_BUFFER];
static size_t g_serial0_idx = 0;

static char g_serial3_buf[MAX_LINE_BUFFER];
static size_t g_serial3_idx = 0;

static char g_resp_buf[MAX_LINE_BUFFER];

void send_dual_serial(const char* line) {
    Serial.println(line);
    Serial3.println(line);
}

void setup() {
    // 1. Initialize Serial communication
    // Serial0: USB CDC (Direct host connection & WebSerial API)
    Serial.begin(SERIAL_BAUD_RATE);
    // Serial3: Hardware UART connected to ESP32 bridge (TX3 D14, RX3 D15)
    Serial3.begin(SERIAL_BAUD_RATE);

    // 2. Initialize low-level multiplexer hardware interface (asserts safe state immediately)
    MuxEngine.init();

    // 3. Initialize ADC driver on I2C bus
    AdcEngine.init(0x48);

    // 4. Load EEPROM calibration records (validates CRC32)
    CalibEngine.init();

    // 5. Initialize safety interlock system & watchdog
    Safety.init();

    // 6. Initialize circuit mode engine
    Modes.init();

    // 7. Initialize protocol dispatcher and register serial output callback
    Proto.init(send_dual_serial);

    // 8. Run non-destructive power-on self-test
    SelfTestReport report = Safety.run_startup_selftest();

    // Emit initial hello message
    Proto.process_line("{\"cmd\":\"hello\"}", g_resp_buf, sizeof(g_resp_buf));
    send_dual_serial(g_resp_buf);

    if (!report.overall_passed) {
        char fault_msg[MAX_LINE_BUFFER];
        Proto.format_fault(fault_msg, sizeof(fault_msg), "SELFTEST_FAIL", "Power-on hardware self-test failed");
        send_dual_serial(fault_msg);
    }
}

void loop() {
    uint32_t now = millis();

    // Read and buffer characters from USB Serial (WebSerial)
    while (Serial.available()) {
        char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (g_serial0_idx > 0) {
                g_serial0_buf[g_serial0_idx] = '\0';
                if (Proto.process_line(g_serial0_buf, g_resp_buf, sizeof(g_resp_buf))) {
                    Serial.println(g_resp_buf);
                }
                g_serial0_idx = 0;
            }
        } else if (g_serial0_idx < sizeof(g_serial0_buf) - 1) {
            g_serial0_buf[g_serial0_idx++] = c;
        }
    }

    // Read and buffer characters from ESP32 Bridge UART (Serial3)
    while (Serial3.available()) {
        char c = static_cast<char>(Serial3.read());
        if (c == '\n' || c == '\r') {
            if (g_serial3_idx > 0) {
                g_serial3_buf[g_serial3_idx] = '\0';
                if (Proto.process_line(g_serial3_buf, g_resp_buf, sizeof(g_resp_buf))) {
                    Serial3.println(g_resp_buf);
                }
                g_serial3_idx = 0;
            }
        } else if (g_serial3_idx < sizeof(g_serial3_buf) - 1) {
            g_serial3_buf[g_serial3_idx++] = c;
        }
    }

    // Service real-time telemetry streaming and safety watchdog timer
    Proto.poll(now);
}
#endif

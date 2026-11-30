#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "config.h"
#include "model.h"
#include "modes.h"
#include "ads.h"
#include "calib.h"
#include "safety.h"

/**
 * @file proto.h
 * @brief Zero-allocation newline-delimited JSON-RPC protocol parser, dispatcher, and event serializer.
 */

typedef void (*TxCallback)(const char* line);

class ProtocolDispatcher {
public:
    ProtocolDispatcher();

    void init(TxCallback tx_cb = nullptr);
    void set_tx_callback(TxCallback cb) { _tx_callback = cb; }

    /**
     * @brief Process an incoming JSON line and write response into output buffer.
     * @return true if response was generated, false on empty or non-command line.
     */
    bool process_line(const char* input_line, char* out_buf, size_t max_out);

    /**
     * @brief Periodic polling hook (handles streaming telemetry and watchdog).
     */
    void poll(uint32_t now_ms);

    // Serialization Helpers
    static size_t format_error(char* buf, size_t max_len, const char* code, const char* msg);
    static size_t format_frame(char* buf, size_t max_len, uint32_t timestamp_ms);
    static size_t format_fault(char* buf, size_t max_len, const char* code, const char* msg);
    static size_t format_sweep_pt(char* buf, size_t max_len, uint8_t step, float vin, float vout, float pred_vout, bool saturated);

    // Streaming state
    bool is_streaming() const { return _streaming_enabled; }
    void set_streaming(bool enable, uint8_t rate_hz = 5);

    // Custom Signal State
    uint8_t get_custom_a_val() const { return _custom_a_val; }
    uint8_t get_custom_b_val() const { return _custom_b_val; }

private:
    TxCallback _tx_callback;
    bool _streaming_enabled;
    uint32_t _stream_interval_ms;
    uint32_t _last_stream_ms;

    uint8_t _custom_a_val;
    uint8_t _custom_b_val;
    bool _custom_b_is_pwm;

    void send_line(const char* line);

    // Command Handlers
    bool handle_hello(char* out, size_t max_out);
    bool handle_get_status(char* out, size_t max_out);
    bool handle_set_mode(const char* json, char* out, size_t max_out);
    bool handle_set_source(const char* json, char* out, size_t max_out);
    bool handle_set_tap(const char* json, char* out, size_t max_out);
    bool handle_set_gain(const char* json, char* out, size_t max_out);
    bool handle_set_custom(const char* json, char* out, size_t max_out);
    bool handle_set_ads(const char* json, char* out, size_t max_out);
    bool handle_stream(const char* json, char* out, size_t max_out);
    bool handle_sweep(const char* json, char* out, size_t max_out);
    bool handle_safe(char* out, size_t max_out);
    bool handle_calib(const char* json, char* out, size_t max_out);
    bool handle_ping(char* out, size_t max_out);
};

extern ProtocolDispatcher Proto;

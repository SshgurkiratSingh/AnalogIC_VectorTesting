#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "config.h"
#include "modes.h"
#include "ads.h"
#include "safety.h"
#include "calib.h"

/**
 * @file protocol.h
 * @brief JSON-RPC protocol processor, command dispatcher, and telemetry serializer.
 */

typedef void (*TxCallback)(const char* json_line);

class ProtocolEngineClass {
public:
    ProtocolEngineClass();

    void init(TxCallback tx_cb = nullptr);
    void set_tx_callback(TxCallback tx_cb) { _tx_cb = tx_cb; }

    /**
     * @brief Parses an inbound newline-delimited command string and dispatches action.
     * @param line Null-terminated JSON string.
     * @return true if command was recognized and executed, false otherwise.
     */
    bool process_line(const char* line);

    /**
     * @brief Executes a transfer sweep between start_v and stop_v with step_v increments.
     */
    void execute_sweep(float start_v, float stop_v, float step_v);

    /**
     * @brief Emits a JSON-formatted line to the configured transmitter.
     */
    void send_response(const char* json_line);

    // Last processed command status
    const char* get_last_error() const { return _last_error; }

private:
    TxCallback _tx_cb;
    const char* _last_error;

    // Internal lightweight JSON helper methods
    static bool extract_string(const char* json, const char* key, char* out_val, size_t max_len);
    static bool extract_float(const char* json, const char* key, float& out_val);
    static bool extract_int(const char* json, const char* key, int& out_val);
};

extern ProtocolEngineClass Protocol;

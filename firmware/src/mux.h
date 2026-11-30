#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "pins.h"
#include "config.h"

#if defined(ARDUINO)
#include <Arduino.h>
#else
// Host testing mocks
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef HIGH
#define HIGH 1
#endif
#ifndef LOW
#define LOW 0
#endif
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t val);
void delayMicroseconds(uint32_t us);
#endif

/**
 * @file mux.h
 * @brief CD74HC4067 multiplexer driver and safety transition sequencer.
 */

class Mux {
public:
    Mux(MuxId id, uint8_t pin_s0, uint8_t pin_s1, uint8_t pin_s2, uint8_t safe_channel);

    void init();
    bool select(uint8_t channel);
    uint8_t current() const { return _current_channel; }
    MuxId id() const { return _id; }
    void enter_safe();

private:
    MuxId _id;
    uint8_t _pin_s0;
    uint8_t _pin_s1;
    uint8_t _pin_s2;
    uint8_t _safe_channel;
    uint8_t _current_channel;
};

class MuxMatrix {
public:
    MuxMatrix();

    void init();
    void enter_safe_state();
    bool apply_codes(const MuxCodes& target);
    MuxCodes current_codes() const;

    // Direct accessors
    Mux& srcA()    { return _mux_src_a; }
    Mux& lvlA()    { return _mux_lvl_a; }
    Mux& srcB()    { return _mux_src_b; }
    Mux& lvlB()    { return _mux_lvl_b; }
    Mux& outMeas() { return _mux_out_meas; }
    Mux& fbRoute() { return _mux_fb_route; }
    Mux& fbRes()   { return _mux_fb_res; }

    uint32_t settle_delay_us;

private:
    Mux _mux_src_a;
    Mux _mux_lvl_a;
    Mux _mux_src_b;
    Mux _mux_lvl_b;
    Mux _mux_out_meas;
    Mux _mux_fb_route;
    Mux _mux_fb_res;
};

extern MuxMatrix MuxEngine;

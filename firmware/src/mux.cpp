#include "mux.h"

#if !defined(ARDUINO)
// Host stub implementations for GPIO
static uint8_t host_gpio_state[70] = {0};
void pinMode(uint8_t pin, uint8_t mode) {
    (void)pin; (void)mode;
}
void digitalWrite(uint8_t pin, uint8_t val) {
    if (pin < sizeof(host_gpio_state)) {
        host_gpio_state[pin] = val;
    }
}
void delayMicroseconds(uint32_t us) {
    (void)us;
}
#endif

Mux::Mux(MuxId id, uint8_t pin_s0, uint8_t pin_s1, uint8_t pin_s2, uint8_t safe_channel)
    : _id(id),
      _pin_s0(pin_s0),
      _pin_s1(pin_s1),
      _pin_s2(pin_s2),
      _safe_channel(safe_channel),
      _current_channel(safe_channel) {}

void Mux::init() {
    pinMode(_pin_s0, OUTPUT);
    pinMode(_pin_s1, OUTPUT);
    pinMode(_pin_s2, OUTPUT);
    select(_safe_channel);
}

bool Mux::select(uint8_t channel) {
    // S3 is tied to GND; hardware only supports 8 channels (0..7)
    if (channel > 7) {
        return false;
    }
    digitalWrite(_pin_s0, (channel & 0x01) ? HIGH : LOW);
    digitalWrite(_pin_s1, (channel & 0x02) ? HIGH : LOW);
    digitalWrite(_pin_s2, (channel & 0x04) ? HIGH : LOW);
    _current_channel = channel;
    return true;
}

void Mux::enter_safe() {
    select(_safe_channel);
}

MuxMatrix::MuxMatrix()
    : settle_delay_us(DEFAULT_SETTLE_US),
      _mux_src_a(MuxId::SRC_A, PIN_U7_S0, PIN_U7_S1, PIN_U7_S2, SAFE_STATE_CODES.srcA),
      _mux_lvl_a(MuxId::LVL_A, PIN_U8_S0, PIN_U8_S1, PIN_U8_S2, SAFE_STATE_CODES.lvlA),
      _mux_src_b(MuxId::SRC_B, PIN_U4_S0, PIN_U4_S1, PIN_U4_S2, SAFE_STATE_CODES.srcB),
      _mux_lvl_b(MuxId::LVL_B, PIN_U6_S0, PIN_U6_S1, PIN_U6_S2, SAFE_STATE_CODES.lvlB),
      _mux_out_meas(MuxId::OUT_MEAS, PIN_U2_S0, PIN_U2_S1, PIN_U2_S2, SAFE_STATE_CODES.outMeas),
      _mux_fb_route(MuxId::FB_ROUTE, PIN_U10_S0, PIN_U10_S1, PIN_U10_S2, SAFE_STATE_CODES.fbRoute),
      _mux_fb_res(MuxId::FB_RES, PIN_U9_S0, PIN_U9_S1, PIN_U9_S2, SAFE_STATE_CODES.fbRes) {}

void MuxMatrix::init() {
    _mux_src_a.init();
    _mux_lvl_a.init();
    _mux_src_b.init();
    _mux_lvl_b.init();
    _mux_out_meas.init();
    _mux_fb_route.init();
    _mux_fb_res.init();
    enter_safe_state();
}

void MuxMatrix::enter_safe_state() {
    // Stage 1: Disconnect feedback loop immediately
    _mux_fb_route.select(SAFE_STATE_CODES.fbRoute); // NC (Channel 0)
    delayMicroseconds(settle_delay_us);

    // Stage 2: Ground or isolate sources
    _mux_src_a.select(SAFE_STATE_CODES.srcA); // GND
    _mux_src_b.select(SAFE_STATE_CODES.srcB); // GND

    // Stage 3: Set highest resistance taps
    _mux_lvl_a.select(SAFE_STATE_CODES.lvlA); // 100k
    _mux_lvl_b.select(SAFE_STATE_CODES.lvlB); // 100k
    _mux_fb_res.select(SAFE_STATE_CODES.fbRes); // 100k
    _mux_out_meas.select(SAFE_STATE_CODES.outMeas); // 100k

    delayMicroseconds(settle_delay_us);
}

bool MuxMatrix::apply_codes(const MuxCodes& target) {
    // Hard limit validation: reject any channel >= 8
    if (target.srcA > 7 || target.lvlA > 7 || target.srcB > 7 || target.lvlB > 7 ||
        target.outMeas > 7 || target.fbRoute > 7 || target.fbRes > 7) {
        return false;
    }

    // Transition Rule: If feedback route or either source is changing,
    // isolate feedback loop first through the safe state (Route NC = 0)
    bool feedback_or_source_change =
        (_mux_fb_route.current() != target.fbRoute) ||
        (_mux_src_a.current() != target.srcA) ||
        (_mux_src_b.current() != target.srcB);

    if (feedback_or_source_change && _mux_fb_route.current() != 0) {
        _mux_fb_route.select(0); // Force NC
        delayMicroseconds(settle_delay_us);
    }

    // Step 2: Configure source multiplexers
    _mux_src_a.select(target.srcA);
    _mux_src_b.select(target.srcB);

    // Step 3: Configure level attenuators
    _mux_lvl_a.select(target.lvlA);
    _mux_lvl_b.select(target.lvlB);

    // Step 4: Configure output measurement & feedback resistor tap
    _mux_out_meas.select(target.outMeas);
    _mux_fb_res.select(target.fbRes);

    delayMicroseconds(settle_delay_us);

    // Step 5: If target feedback route is active, engage it last
    if (target.fbRoute != 0) {
        _mux_fb_route.select(target.fbRoute);
        delayMicroseconds(settle_delay_us);
    }

    return true;
}

MuxCodes MuxMatrix::current_codes() const {
    MuxCodes c;
    c.srcA = _mux_src_a.current();
    c.lvlA = _mux_lvl_a.current();
    c.srcB = _mux_src_b.current();
    c.lvlB = _mux_lvl_b.current();
    c.outMeas = _mux_out_meas.current();
    c.fbRoute = _mux_fb_route.current();
    c.fbRes = _mux_fb_res.current();
    return c;
}

MuxMatrix MuxEngine;

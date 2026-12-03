// Tides 2, Mutable Instruments' tidal modulator (third_party/eurorack/tides2, MIT licence).
#include "nm_mi.h"

#include <algorithm>

#include "tides2/poly_slope_generator.h"

namespace nm::mi {

struct Tides::Impl {
    tides::PolySlopeGenerator gen;
};

Tides::Tides() : d_(std::make_unique<Impl>()) { d_->gen.Init(); }
Tides::~Tides() = default;

void Tides::render(TidesRamp ramp, float frequency, float pw, float shape, float smoothness,
                   bool gateHigh, bool rising, bool falling, float* out, int n) {
    const tides::RampMode mode = ramp == TidesRamp::AD ? tides::RAMP_MODE_AD
                                 : ramp == TidesRamp::AR ? tides::RAMP_MODE_AR : tides::RAMP_MODE_LOOPING;
    stmlib::GateFlags flags[32];
    tides::PolySlopeGenerator::OutputSample o[32];
    bool firstBlock = true;
    while (n > 0) {
        const int m = std::min(n, 32);
        for (int i = 0; i < m; ++i) {
            stmlib::GateFlags f = gateHigh ? stmlib::GATE_FLAG_HIGH : stmlib::GATE_FLAG_LOW;
            if (firstBlock && i == 0 && rising) f |= stmlib::GATE_FLAG_RISING;
            if (firstBlock && i == 0 && falling) f |= stmlib::GATE_FLAG_FALLING;
            flags[i] = f;
        }
        d_->gen.Render(mode, tides::OUTPUT_MODE_GATES, tides::RANGE_CONTROL, frequency, pw, shape, smoothness, 0.f,
                       flags, nullptr, o, size_t(m));
        for (int i = 0; i < m; ++i) out[i] = o[i].channel[0];
        firstBlock = false;
        out += m;
        n -= m;
    }
}

}  // namespace nm::mi

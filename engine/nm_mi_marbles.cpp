// Marbles, Mutable Instruments' random sampler (third_party/eurorack/marbles, MIT licence).
#include "nm_mi.h"

#include <algorithm>

#include "marbles/random/random_generator.h"
#include "marbles/random/random_stream.h"
#include "marbles/random/t_generator.h"
#include "marbles/random/x_y_generator.h"
#include "nm_scales.h"

namespace nm::mi {

struct Marbles::Impl {
    marbles::RandomGenerator rng;
    marbles::RandomStream stream;
    marbles::TGenerator t;
    marbles::XYGenerator xy;
    float master[1] = {}, external[1] = {}, slave[2][1] = {};
};

Marbles::Marbles(float controlRate) : d_(std::make_unique<Impl>()) {
    d_->rng.Init(0x4E4D4C44u);
    d_->stream.Init(&d_->rng);
    d_->t.Init(&d_->stream, controlRate);
    d_->xy.Init(&d_->stream, controlRate);
    for (int i = 0; i < 6; ++i) d_->xy.LoadScale(i, nm::kMarblesScales[i]);
}
Marbles::~Marbles() = default;

void Marbles::step(const MarblesControls& c, bool& t1, bool& t3, bool& clock, float& x) {
    Impl& d = *d_;
    d.t.set_model(marbles::T_GENERATOR_MODEL_COMPLEMENTARY_BERNOULLI);
    d.t.set_range(marbles::T_GENERATOR_RANGE_1X);
    d.t.set_rate(c.rate);
    d.t.set_bias(c.tBias);
    d.t.set_jitter(0.f);
    d.t.set_deja_vu(c.dejaVu);
    d.t.set_length(c.length);
    d.t.set_pulse_width_mean(0.f);
    d.t.set_pulse_width_std(0.f);
    marbles::Ramps ramps;
    ramps.master = d.master;
    ramps.external = d.external;
    ramps.slave[0] = d.slave[0];
    ramps.slave[1] = d.slave[1];
    stmlib::GateFlags ext[1] = {stmlib::GATE_FLAG_LOW};
    bool gates[2] = {};
    d.t.Process(false, ext, ramps, gates, 1);

    marbles::GroupSettings xs;
    xs.control_mode = marbles::CONTROL_MODE_IDENTICAL;
    xs.voltage_range = marbles::VOLTAGE_RANGE_NARROW;
    xs.register_mode = false;
    xs.register_value = 0.f;
    xs.spread = c.xSpread;
    xs.bias = c.xBias;
    xs.steps = c.xSteps;
    xs.deja_vu = c.dejaVu;
    xs.length = c.length;
    xs.ratio.p = 1;
    xs.ratio.q = 1;
    xs.scale_index = std::clamp(c.scale, 0, 5);
    marbles::GroupSettings ys = xs;
    ys.deja_vu = 0.f;
    ys.length = 1;
    float v[4] = {};
    d.xy.Process(marbles::CLOCK_SOURCE_INTERNAL_T1, xs, ys, ext, ramps, v, 1);
    t1 = gates[0];
    t3 = gates[1];
    clock = d.master[0] < 0.5f;
    x = v[0];
}

}  // namespace nm::mi

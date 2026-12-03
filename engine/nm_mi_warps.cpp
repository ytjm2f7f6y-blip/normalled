// Warps, Mutable Instruments' meta-modulator (third_party/eurorack/warps, MIT licence).
#include "nm_mi.h"

#include <algorithm>

#include "warps/dsp/modulator.h"

namespace nm::mi {

struct Warps::Impl {
    warps::Modulator modulator;
};

Warps::Warps() : d_(std::make_unique<Impl>()) { d_->modulator.Init(96000.f); }
Warps::~Warps() = default;

void Warps::process(const WarpsControls& c, const float* modulator, const float* carrier, float* out, int n) {
    warps::Parameters* p = d_->modulator.mutable_parameters();
    p->channel_drive[0] = c.level1;
    p->channel_drive[1] = c.level2;
    p->modulation_algorithm = c.algorithm;
    p->modulation_parameter = c.timbre;
    p->frequency_shift_pot = 0.f;
    p->frequency_shift_cv = 0.f;
    p->phase_shift = c.algorithm;
    p->note = c.note;
    p->carrier_shape = c.carrierShape;
    warps::ShortFrame in[warps::kMaxBlockSize], o[warps::kMaxBlockSize];
    while (n > 0) {
        const int m = std::min(n, int(warps::kMaxBlockSize));
        for (int i = 0; i < m; ++i) {
            in[i].l = short(std::clamp(modulator[i], -1.f, 1.f) * 32767.f);
            in[i].r = short(std::clamp(carrier[i], -1.f, 1.f) * 32767.f);
        }
        d_->modulator.Process(in, o, size_t(m));
        for (int i = 0; i < m; ++i) out[i] = float(o[i].l) / 32768.f;
        modulator += m;
        carrier += m;
        out += m;
        n -= m;
    }
}

}  // namespace nm::mi

// Rings, Mutable Instruments' resonator (third_party/eurorack/rings, MIT licence).
#include "nm_mi.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "rings/dsp/part.h"
#include "rings/dsp/patch.h"
#include "rings/dsp/performance_state.h"

namespace nm::mi {

struct Rings::Impl {
    rings::Part part;
    uint16_t reverb[32768];    // the buffer Rings' firmware gives its reverb
};

Rings::Rings() : d_(std::make_unique<Impl>()) {
    std::memset(d_->reverb, 0, sizeof(d_->reverb));
    d_->part.Init(d_->reverb);
    d_->part.set_polyphony(1);
}
Rings::~Rings() = default;

void Rings::process(const RingsControls& c, const float* in, float* out, float* aux, int n) {
    static const rings::ResonatorModel kModels[6] = {
        rings::RESONATOR_MODEL_MODAL, rings::RESONATOR_MODEL_SYMPATHETIC_STRING, rings::RESONATOR_MODEL_STRING,
        rings::RESONATOR_MODEL_FM_VOICE, rings::RESONATOR_MODEL_SYMPATHETIC_STRING_QUANTIZED,
        rings::RESONATOR_MODEL_STRING_AND_REVERB};
    d_->part.set_model(kModels[std::clamp(c.model, 0, 5)]);
    rings::Patch patch;
    patch.structure = c.structure;
    patch.brightness = c.brightness;
    patch.damping = c.damping;
    patch.position = c.position;
    rings::PerformanceState ps;
    ps.strum = c.strum;
    ps.internal_exciter = c.internalExciter;
    ps.internal_strum = false;
    ps.internal_note = false;
    ps.tonic = 0.f;
    ps.note = c.note;
    ps.fm = 0.f;
    ps.chord = int(std::lround(c.structure * float(rings::kNumChords - 1)));
    float inBuf[rings::kMaxBlockSize];
    bool first = true;
    while (n > 0) {
        const int m = std::min(n, int(rings::kMaxBlockSize));
        std::memcpy(inBuf, in, size_t(m) * sizeof(float));     // Rings writes into its input
        ps.strum = first && c.strum;
        d_->part.Process(ps, patch, inBuf, out, aux, size_t(m));
        first = false;
        in += m;
        out += m;
        aux += m;
        n -= m;
    }
}

}  // namespace nm::mi

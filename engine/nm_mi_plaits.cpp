// Plaits, Mutable Instruments' macro oscillator (third_party/eurorack/plaits, MIT licence).
#include "nm_mi.h"

#include <cstring>

#include "plaits/dsp/voice.h"
#include "stmlib/utils/buffer_allocator.h"

namespace nm::mi {

struct Plaits::Impl {
    plaits::Voice voice;
    char memory[16384];        // the size Plaits' firmware gives its engines
};

Plaits::Plaits() : d_(std::make_unique<Impl>()) {
    std::memset(d_->memory, 0, sizeof(d_->memory));
    stmlib::BufferAllocator allocator(d_->memory, sizeof(d_->memory));
    d_->voice.Init(&allocator);
}
Plaits::~Plaits() = default;

void Plaits::render(const PlaitsControls& c, float* out, float* aux, int n) {
    plaits::Patch patch;
    patch.note = c.note;
    patch.harmonics = c.harmonics;
    patch.timbre = c.timbre;
    patch.morph = c.morph;
    patch.frequency_modulation_amount = 0.f;
    patch.timbre_modulation_amount = 0.f;
    patch.morph_modulation_amount = 0.f;
    patch.engine = c.engine;
    patch.decay = c.decay;
    patch.lpg_colour = c.colour;
    plaits::Modulations mod;
    std::memset(&mod, 0, sizeof(mod));
    mod.trigger_patched = c.triggerPatched;
    mod.trigger = c.trigger;
    plaits::Voice::Frame frames[plaits::kMaxBlockSize];
    while (n > 0) {
        const int m = n < int(plaits::kMaxBlockSize) ? n : int(plaits::kMaxBlockSize);
        d_->voice.Render(patch, mod, frames, size_t(m));
        for (int i = 0; i < m; ++i) {
            out[i] = float(frames[i].out) / 32768.f;
            aux[i] = float(frames[i].aux) / 32768.f;
        }
        out += m;
        aux += m;
        n -= m;
    }
}

}  // namespace nm::mi

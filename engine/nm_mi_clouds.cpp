// Clouds, Mutable Instruments' texture synthesizer (third_party/eurorack/clouds, MIT licence).
#include "nm_mi.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "clouds/dsp/granular_processor.h"

namespace nm::mi {

struct Clouds::Impl {
    clouds::GranularProcessor processor;
    std::vector<uint8_t> mem, ccm;
    void init() {
        mem.assign(118784, 0);          // the two buffers of Clouds' firmware
        ccm.assign(65536 - 128, 0);
        std::memset(static_cast<void*>(&processor), 0, sizeof(processor));
        processor.Init(mem.data(), mem.size(), ccm.data(), ccm.size());
    }
};

Clouds::Clouds() : d_(std::make_unique<Impl>()) { d_->init(); }
Clouds::~Clouds() = default;

void Clouds::reset() { d_->init(); }
void Clouds::setBypass(bool b) { d_->processor.set_bypass(b); }

void Clouds::process(const CloudsControls& c, const short* inLR, short* outLR, int n) {
    clouds::GranularProcessor& p = d_->processor;
    p.set_playback_mode(clouds::PlaybackMode(std::clamp(c.mode, 0, 3)));
    p.set_quality(0);                 // stereo, full fidelity
    clouds::Parameters* cp = p.mutable_parameters();
    cp->position = c.position;
    cp->size = c.size;
    cp->pitch = c.pitch;
    cp->density = c.density;
    cp->texture = c.texture;
    cp->dry_wet = c.dryWet;
    cp->stereo_spread = c.spread;
    cp->feedback = c.feedback;
    cp->reverb = c.reverb;
    cp->freeze = c.freeze;
    cp->trigger = false;
    cp->gate = false;
    clouds::ShortFrame in[clouds::kMaxBlockSize], out[clouds::kMaxBlockSize];
    while (n > 0) {
        const int m = std::min(n, int(clouds::kMaxBlockSize));
        for (int i = 0; i < m; ++i) { in[i].l = inLR[2 * i]; in[i].r = inLR[2 * i + 1]; }
        p.Prepare();
        p.Process(in, out, size_t(m));
        for (int i = 0; i < m; ++i) { outLR[2 * i] = out[i].l; outLR[2 * i + 1] = out[i].r; }
        inLR += 2 * m;
        outLR += 2 * m;
        n -= m;
    }
}

}  // namespace nm::mi

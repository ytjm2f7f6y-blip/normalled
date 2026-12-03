// Normalled's engine: Mutable Instruments' modules (third_party/eurorack, through nm_mi.h),
// patched together the way the routes say.
#include "nm_engine.h"

#include <array>
#include <cmath>
#include <cstring>
#include <vector>

#include "nm_dsp.h"
#include "nm_mi.h"

namespace nm {

namespace {

constexpr int kBlock = 24;                    // Plaits' and Rings' largest block
constexpr float kRate = 48000.f;
constexpr int kCloudsBlock = 32;
constexpr double kCloudsRate = 32000.0;
constexpr int kControlRate = 2000;            // Marbles runs once per engine block
constexpr int kKeyGenerated = 1000;           // note ids at and above this are the generator's
constexpr float kTidesToUnit = -1.f / 8.f;    // Tides' unipolar outputs swing 0..-8 V (its output stage inverts)

float knobTime(float v, float lo, float hi) {  // 0..1 to seconds, exponentially
    return lo * std::pow(hi / lo, clampf(v, 0.f, 1.f));
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// One voice: the whole chain, every block of it; a route decides which blocks it runs.
struct Voice {
    mi::Plaits plaits;
    mi::Warps warps;
    mi::Rings rings;
    mi::Tides env;
    RipplesFilter filt[2];
    OnePoleHP hp[2];

    int key = -1;            // the note (or generator id) it plays
    float note = 60.f;       // where the glide is
    float target = 60.f;
    float velocity = 0.8f;
    bool gate = false;
    bool active = false;
    bool rising = false;     // the next block starts the note
    bool falling = false;    // the next block releases it
    bool strum = false;      // the next block strums the resonator
    uint32_t age = 0;
    float envOut = 0.f;
    float unisonOffset = 0.f, pan = 0.f;
    float drift = 0.f, driftVel = 0.f, detune = 0.f;
    uint32_t rnd = 1;
    int silentBlocks = 0;

    void init(uint32_t seed) {
        for (auto& f : filt) { f.setRate(kRate); f.reset(); }
        for (auto& h : hp) h.reset();
        // A fixed, small detune per voice (the DETUNE knob scales it).
        rnd = seed * 2654435761u + 12345u;
        detune = float(int(rnd >> 9) % 2001 - 1000) / 1000.f;
        drift = 0.f;
    }
    float random() {           // 0..1
        rnd = rnd * 1664525u + 1013904223u;
        return float(rnd >> 8) / 16777216.f;
    }
};

// ---------------------------------------------------------------------------------------------
struct Engine::Impl {
    EngineView view;
    std::array<float, kNumParams> p{};
    std::vector<std::unique_ptr<Voice>> voices;
    uint32_t ageCounter = 0;

    // Keyboard.
    float bend = 0.f, wheel = 0.f, pressure = 0.f;
    bool sustain = false;
    std::vector<int> held;          // keys down, in order
    std::vector<int> sustained;     // keys released under the pedal
    std::vector<int> pool;          // notes the generator plays from (held, or latched by HOLD)
    std::array<float, 128> keyVelocity{};

    // Tempo.
    double bpm = 120.0;
    bool playing = false;

    // Motion (Tides 2, looping).
    mi::Tides motion;
    float motionValue = 0.f;

    // Generate (Marbles), stepped once per engine block.
    mi::Marbles marbles{float(kControlRate)};
    bool lastT1 = false;
    int genKey = 0;                 // the voice key of the note now playing
    int genNoteOffIn = -1;          // blocks until it ends
    float genPeriod = 500.f;        // blocks between the generator's notes
    int genSince = 0;
    bool genWasRunning = false;
    int genIndex = 0;
    uint32_t rnd = 0x9E3779B9u;

    // Texture (Clouds) at 32 kHz.
    mi::Clouds clouds;
    StereoResampler toClouds, fromClouds;
    Fifo wetL, wetR;                    // 48 kHz FIFO from Clouds
    std::vector<float> dryDelayL, dryDelayR;
    int dryDelay = 0, dryWrite = 0;
    float blendState = 0.f;
    bool cloudsActive = false;
    bool wetPrimed = false;

    // Host.
    double hostRate = 48000.0;
    bool resample = false;
    StereoResampler toHost;
    Fifo outL, outR;                    // host-rate FIFO
    float blockL[kBlock] = {}, blockR[kBlock] = {};
    float peakL = 0.f, peakR = 0.f;

    // Smoothed controls.
    float volume = 0.7f;

    Impl() {
        voices.reserve(kMaxVoices);
        held.reserve(128);
        sustained.reserve(128);
        pool.reserve(128);
        for (int i = 0; i < kMaxVoices; ++i) {
            voices.emplace_back(std::make_unique<Voice>());
            voices.back()->init(uint32_t(i + 1));
        }
        for (int i = 0; i < kNumParams; ++i) p[size_t(i)] = kParams[i].def;
        toClouds.init(kRate, kCloudsRate);
        fromClouds.init(kCloudsRate, kRate);
        wetL.init(4096);
        wetR.init(4096);
        outL.init(16384);
        outR.init(16384);
        measureWetLatency();
    }

    // The wet path's delay, measured once with Clouds passing its input straight through, so
    // the dry sound can be delayed to match it.
    void measureWetLatency() {
        clouds.setBypass(true);
        int found = -1;
        float best = 0.f;
        for (int n = 0; n < 40; ++n) {
            float inL[kBlock] = {}, inR[kBlock] = {};
            if (n == 2) inL[0] = inR[0] = 0.5f;
            float oL[kBlock], oR[kBlock];
            runTexture(inL, inR, oL, oR, true);
            for (int i = 0; i < kBlock; ++i)
                if (std::fabs(oL[i]) > best) { best = std::fabs(oL[i]); found = n * kBlock + i - 2 * kBlock; }
        }
        dryDelay = std::max(0, found);
        clouds.setBypass(false);
        clouds.reset();
        toClouds.reset();
        fromClouds.reset();
        wetL.clear();
        wetR.clear();
        wetPrimed = false;
        dryDelayL.assign(size_t(dryDelay + kBlock + 1), 0.f);
        dryDelayR.assign(size_t(dryDelay + kBlock + 1), 0.f);
        dryWrite = 0;
    }

    float random() {
        rnd = rnd * 1664525u + 1013904223u;
        return float(rnd >> 8) / 16777216.f;
    }

    float P(int i) const { return p[size_t(i)]; }
    int I(int i) const { return int(std::lround(p[size_t(i)])); }

    int maxVoices() const {
        const int v[3] = {4, 8, 16};
        return v[std::min(2, std::max(0, I(kVVoices)))];
    }

    // ---------------------------------------------------------------- notes and voices
    Voice* findVoice(int key) {
        for (auto& v : voices)
            if (v->active && v->key == key && v->gate) return v.get();
        return nullptr;
    }

    Voice* allocate() {
        const int n = maxVoices();
        Voice* best = nullptr;
        // A free voice first, then the oldest released one, then the oldest held one.
        for (int i = 0; i < n; ++i) if (!voices[size_t(i)]->active) return voices[size_t(i)].get();
        for (int i = 0; i < n; ++i) {
            Voice* v = voices[size_t(i)].get();
            if (!v->gate && (!best || v->age < best->age)) best = v;
        }
        if (best) return best;
        for (int i = 0; i < n; ++i) {
            Voice* v = voices[size_t(i)].get();
            if (!best || v->age < best->age) best = v;
        }
        return best;
    }

    void startVoice(Voice* v, int key, float note, float vel, bool legato) {
        const bool wasActive = v->active;
        v->key = key;
        v->target = note;
        if (!wasActive || P(kVGlide) < 0.001f) v->note = note;
        v->velocity = vel;
        v->age = ++ageCounter;
        v->gate = true;
        v->active = true;
        v->silentBlocks = 0;
        if (!legato) {
            v->rising = true;
            v->strum = true;
            v->falling = false;
        }
    }

    void playNote(int key, float note, float vel) {
        const int mode = I(kVMode);
        if (mode == 1) {                                      // mono: one voice, legato
            Voice* v = voices[0].get();
            const bool legato = v->active && v->gate;
            for (size_t i = 1; i < voices.size(); ++i) if (voices[i]->active) releaseVoice(voices[i].get());
            startVoice(v, key, note, vel, legato);
            v->unisonOffset = 0.f;
            v->pan = 0.f;
            return;
        }
        if (mode == 2) {                                      // unison: up to 6 voices on one note
            const int n = std::min(6, maxVoices());
            bool legato = false;
            for (int i = 0; i < n; ++i) legato = legato || (voices[size_t(i)]->active && voices[size_t(i)]->gate);
            for (int i = 0; i < n; ++i) {
                Voice* v = voices[size_t(i)].get();
                startVoice(v, key, note, vel, legato);
                const float t = n > 1 ? float(i) / float(n - 1) * 2.f - 1.f : 0.f;
                v->unisonOffset = t;
                v->pan = t * 0.8f;
            }
            for (size_t i = size_t(n); i < voices.size(); ++i) if (voices[i]->active) releaseVoice(voices[i].get());
            return;
        }
        Voice* v = allocate();
        if (!v) return;
        startVoice(v, key, note, vel, false);
        v->unisonOffset = 0.f;
        v->pan = 0.f;
    }

    void releaseVoice(Voice* v) {
        if (v->gate) { v->gate = false; v->falling = true; }
    }

    void releaseKey(int key) {
        const int mode = I(kVMode);
        if (mode != 0) {
            // Mono and unison: go back to the last key still held, else let go.
            if (key < kKeyGenerated) {
                held.erase(std::remove(held.begin(), held.end(), key), held.end());
                int back = -1;
                for (int k : held) back = k;
                bool playingThis = false;
                for (auto& v : voices) if (v->active && v->gate && v->key == key) playingThis = true;
                if (back >= 0 && playingThis && !genRunning()) {
                    for (auto& v : voices)
                        if (v->active && v->gate) { v->key = back; v->target = float(back); }
                    return;
                }
            }
            for (auto& v : voices) if (v->active && v->key == key) releaseVoice(v.get());
            return;
        }
        for (auto& v : voices) if (v->active && v->key == key && v->gate) releaseVoice(v.get());
    }

    bool genRunning() const { return P(kGRun) > 0.5f; }

    void keyDown(int note, float vel) {
        keyVelocity[size_t(note & 127)] = vel;
        sustained.erase(std::remove(sustained.begin(), sustained.end(), note), sustained.end());
        held.erase(std::remove(held.begin(), held.end(), note), held.end());
        held.push_back(note);
        if (genRunning()) {
            if (P(kGHold) > 0.5f && held.size() == 1) pool.clear();     // a fresh chord replaces the latched one
            if (std::find(pool.begin(), pool.end(), note) == pool.end()) pool.push_back(note);
            return;
        }
        playNote(note, float(note), vel);
    }

    void keyUp(int note) {
        if (genRunning()) {
            held.erase(std::remove(held.begin(), held.end(), note), held.end());
            if (P(kGHold) < 0.5f) pool.erase(std::remove(pool.begin(), pool.end(), note), pool.end());
            return;
        }
        if (sustain) {
            held.erase(std::remove(held.begin(), held.end(), note), held.end());
            sustained.push_back(note);
            return;
        }
        releaseKey(note);
        held.erase(std::remove(held.begin(), held.end(), note), held.end());
    }

    // ---------------------------------------------------------------- generate (Marbles)
    void runGenerator() {
        const bool run = genRunning();
        if (!run) {
            if (genWasRunning) {
                for (auto& v : voices) if (v->active && v->key >= kKeyGenerated) releaseVoice(v.get());
                pool.clear();
                genWasRunning = false;
            }
            view.genClock.store(false);
            return;
        }
        if (!genWasRunning) {
            pool = held;            // keys already down join in
            genWasRunning = true;
            genSince = 0;
        }
        if (P(kGHold) < 0.5f) {     // without HOLD the pool is exactly the keys down
            pool.clear();
            for (int k : held) pool.push_back(k);
        }
        mi::MarblesControls mc;
        mc.rate = -36.f + 84.f * P(kGRate);      // about 0.2 Hz to 12 Hz
        mc.tBias = clampf(1.f - P(kGBias), 0.f, 1.f);
        mc.xSpread = clampf(P(kGSpread) + 0.3f * P(kKDrift), 0.f, 1.f);
        mc.xBias = 0.5f;
        mc.xSteps = 0.75f;
        mc.dejaVu = P(kGRepeat);
        mc.length = I(kGSteps) == 0 ? 8 : 16;
        mc.scale = I(kGScale);
        bool t1 = false, t3 = false, clock = false;
        float x = 0.f;
        marbles.step(mc, t1, t3, clock, x);

        ++genSince;
        view.genClock.store(clock);
        if (genNoteOffIn > 0 && --genNoteOffIn == 0) releaseKey(genKey);
        if (t1 && !lastT1) {
            genPeriod += (float(genSince) - genPeriod) * 0.3f;
            genSince = 0;
            if (!pool.empty()) {
                int root = 127;
                float vel = 0.f;
                for (int k : pool) { root = std::min(root, k); vel = std::max(vel, keyVelocity[size_t(k & 127)]); }
                const int offset = int(std::lround(x * 12.f));
                const int note = std::min(120, std::max(0, root + offset));
                const int gate = I(kGGate);
                if (genNoteOffIn > 0 || gate == 2) releaseKey(genKey);
                genKey = kKeyGenerated + (genIndex++ % 64);
                playNote(genKey, float(note), vel > 0.f ? vel : 0.8f);
                const float frac = gate == 0 ? 0.25f : 0.75f;
                genNoteOffIn = gate == 2 ? -1 : std::max(1, int(genPeriod * frac));
                const int step = view.genStep.load() + 1;
                view.genNotes[size_t(step % 12)].store(note);
                view.genStep.store(step);
            }
        }
        lastT1 = t1;
    }

    // ---------------------------------------------------------------- motion (Tides 2, looping)
    void runMotion() {
        float hz;
        if (P(kMSync) > 0.5f) {
            static const float kBeats[8] = {16.f, 8.f, 4.f, 2.f, 1.f, 0.5f, 0.25f, 0.125f};
            const int i = std::min(7, std::max(0, int(P(kMRate) * 7.999f)));
            hz = float(bpm / 60.0) / kBeats[i];
        } else {
            hz = knobTime(P(kMRate), 0.03f, 20.f);
        }
        float out[kBlock];
        motion.render(mi::TidesRamp::Looping, hz / kRate, 0.5f, P(kMShape), 0.5f, false, false, false, out, kBlock);
        // Tides' bipolar output swings -5..5 V.
        motionValue = clampf(out[kBlock - 1] * 0.2f, -1.f, 1.f);
        view.motion.store(motionValue);
    }

    // ---------------------------------------------------------------- one voice, one block
    void renderVoice(Voice& v, float* outL, float* outR) {
        const int route = std::min(5, std::max(0, I(kRoute)));
        const RouteBlocks rb = routeBlocks(route);
        const float m = motionValue * P(kMDepth);
        const int target = I(kMTarget);
        const float bloom = P(kKBloom), space = P(kKSpace), grit = P(kKGrit), mdrift = P(kKDrift);

        // Pitch: glide, bend, tune, unison spread, detune and drift.
        const float glide = P(kVGlide);
        if (glide > 0.001f) {
            const float t = knobTime(glide, 0.005f, 3.f);
            const float k = 1.f - std::exp(-float(kBlock) / (t * kRate));
            v.note += (v.target - v.note) * k;
        } else {
            v.note = v.target;
        }
        const float bendRange = I(kVBend) == 1 ? 12.f : 2.f;
        const float driftAmt = clampf(P(kWDrift) + mdrift, 0.f, 1.5f);
        v.driftVel += (v.random() - 0.5f) * 0.002f - v.driftVel * 0.01f - v.drift * 0.0005f;
        v.drift = clampf(v.drift + v.driftVel, -1.f, 1.f);
        const float detuneAmt = P(kVDetune);
        const float spread = I(kVMode) == 2 ? v.unisonOffset * detuneAmt * 0.5f : v.detune * detuneAmt * 0.12f;
        const float pitch = v.note + bend * bendRange + P(kVTune) + spread + v.drift * driftAmt * 0.3f;

        // The envelope (Tides 2, attack-release, held while the key is down).
        const float rise = knobTime(P(kARise), 0.001f, 4.f);
        const float fall = knobTime(P(kAFall), 0.01f, 12.f) * (1.f + 3.f * bloom);
        float env[kBlock];
        v.env.render(mi::TidesRamp::AR, 1.f / ((rise + fall) * kRate), rise / (rise + fall), 0.2f + 0.6f * P(kAShape), 0.5f,
                     v.gate, v.rising, v.falling, env, kBlock);
        for (int i = 0; i < kBlock; ++i) env[i] = clampf(env[i] * kTidesToUnit, 0.f, 1.f);
        v.envOut = env[kBlock - 1];
        const bool started = v.rising;
        const bool strum = v.strum;
        v.rising = v.falling = v.strum = false;

        // Each route's level, so that changing the route keeps roughly the same loudness.
        static const float kRouteGain[6] = {1.35f, 1.3f, 1.0f, 2.4f, 1.0f, 1.4f};
        const float velGain = (1.f - P(kAVelocity) + P(kAVelocity) * v.velocity) * kRouteGain[std::min(5, std::max(0, I(kRoute)))];

        float a[kBlock] = {}, b[kBlock] = {};        // the signal, left and right
        bool stereo = false;

        // SOURCE: Plaits.
        float srcOut[kBlock] = {}, srcAux[kBlock] = {};
        if (rb.source) {
            mi::PlaitsControls pc;
            pc.note = pitch + 12.f * float(I(kSrcOctave));
            pc.harmonics = clampf(P(kSrcHarmonics) + (target == 0 ? 0.5f * m : 0.f), 0.f, 1.f);
            pc.timbre = clampf(P(kSrcTimbre) + (target == 1 ? 0.5f * m : 0.f) + P(kWVelocity) * (v.velocity - 0.5f) * 0.6f
                               + 0.2f * grit, 0.f, 1.f);
            pc.morph = clampf(P(kSrcMorph) + (target == 2 ? 0.5f * m : 0.f) + P(kWWheel) * wheel * 0.6f, 0.f, 1.f);
            pc.engine = std::min(23, std::max(0, I(kSrcModel)));
            pc.decay = P(kSrcDecay);
            pc.colour = P(kSrcColour);
            pc.triggerPatched = route == kLpGate || route == kStruck;
            // A clean rising edge: low for the note's first block, then high while it is held.
            pc.trigger = (v.gate && !started) ? 1.f : 0.f;
            v.plaits.render(pc, srcOut, srcAux, kBlock);
            const bool aux = P(kSrcAux) > 0.5f;
            for (int i = 0; i < kBlock; ++i) a[i] = aux ? srcAux[i] : srcOut[i];
        }

        // CROSS: Warps, the source against its internal oscillator (or the source's aux output).
        if (rb.cross) {
            mi::WarpsControls wc;
            const int model = std::min(6, std::max(0, I(kXModel)));
            const float amount = clampf(P(kXAmount) + 0.4f * grit, 0.f, 1.f);
            wc.algorithm = model < 6 ? (float(model) + amount) / 8.f : 0.75f + 0.25f * amount;
            wc.timbre = clampf(P(kXTimbre), 0.f, 1.f);
            wc.level1 = clampf(P(kXLevel), 0.f, 1.f);
            wc.level2 = 0.8f;
            wc.note = pitch + float(I(kXCarrier)) + 12.f;          // Warps' oscillator is tuned for 96 kHz
            wc.carrierShape = P(kXIntOsc) > 0.5f ? std::min(2, std::max(0, I(kXWave))) + 1 : 0;
            float out[kBlock];
            v.warps.process(wc, a, srcAux, out, kBlock);
            std::memcpy(a, out, sizeof(out));
        }

        // RESONATOR: Rings, excited by what came before it (or by its own strum).
        if (rb.resonator) {
            mi::RingsControls rc;
            rc.model = std::min(5, std::max(0, I(kRModel)));
            rc.structure = clampf(P(kRStructure), 0.f, 0.9995f);
            rc.brightness = clampf(P(kRBrightness) + (target == 3 ? 0.5f * m : 0.f) + P(kWPressure) * pressure * 0.5f, 0.f, 1.f);
            rc.damping = clampf(P(kRDamping) + 0.25f * space + 0.15f * bloom, 0.f, 0.9995f);
            rc.position = clampf(P(kRPosition), 0.f, 0.9995f);
            rc.note = pitch + 0.5f * P(kRTune);
            rc.strum = strum;
            rc.internalExciter = route == kStrummed;
            float in[kBlock], out[kBlock], aux[kBlock];
            const float drive = 2.f * P(kRExcite);
            for (int i = 0; i < kBlock; ++i) in[i] = route == kStrummed ? 0.f : a[i] * drive;
            v.rings.process(rc, in, out, aux, kBlock);
            const float sp = P(kRSpread);
            for (int i = 0; i < kBlock; ++i) {
                const float mono = 0.5f * (out[i] + aux[i]);
                a[i] = mono + sp * (out[i] - mono);
                b[i] = mono + sp * (aux[i] - mono);
            }
            stereo = true;
        }
        if (!stereo) std::memcpy(b, a, sizeof(a));

        // FILTER: the Ripples model, with its high-pass ahead of it.
        if (rb.filter) {
            const float keyOct = P(kFKeyTrack) > 0.5f ? (v.note - 60.f) / 12.f : 0.f;
            const float base = 4.322f + 10.f * P(kFCutoff);                       // log2 Hz: 20 Hz .. 20 kHz
            const float mod = keyOct + P(kFVelocity) * (v.velocity - 0.5f) * 3.f + (target == 4 ? 3.f * m : 0.f)
                              + P(kWPressure) * pressure * 2.f;
            const float res = clampf(P(kFResonance), 0.f, 1.f);
            const float drive = clampf(P(kFDrive) + 0.7f * grit, 0.f, 1.f);
            const int fmode = std::min(2, std::max(0, I(kFMode)));
            const float hpHz = knobTime(P(kFHighPass), 15.f, 2000.f);
            v.hp[0].set(hpHz, kRate);
            v.hp[1].set(hpHz, kRate);
            for (int i = 0; i < kBlock; ++i) {
                const float oct = base + mod + 6.f * P(kFEnv) * env[i];
                const float hz = std::exp2(clampf(oct, 3.f, 14.4f));
                a[i] = v.filt[0].process(v.hp[0].process(a[i]), hz, res, drive, fmode);
                b[i] = v.filt[1].process(v.hp[1].process(b[i]), hz, res, drive, fmode);
            }
        }

        // AMP: the envelope into the VCA. (On the low-pass gate route Plaits' own gate shapes the
        // note; the envelope still ends it.)
        const float pl = 0.5f - 0.5f * v.pan, pr = 0.5f + 0.5f * v.pan;
        const float panL = std::sqrt(pl) * 1.41421f, panR = std::sqrt(pr) * 1.41421f;
        float peak = 0.f;
        for (int i = 0; i < kBlock; ++i) {
            const float g = env[i] * velGain;
            const float l = a[i] * g * panL, r = b[i] * g * panR;
            outL[i] += l;
            outR[i] += r;
            peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
        }
        // A voice is done when its envelope has ended and its sound has died away.
        if (!v.gate && v.envOut < 1e-4f && peak < 1e-4f) {
            if (++v.silentBlocks > 8) { v.active = false; v.key = -1; }
        } else {
            v.silentBlocks = 0;
        }
    }

    // ---------------------------------------------------------------- texture (Clouds)
    void runTexture(const float* inL, const float* inR, float* outL, float* outR, bool bypassTest) {
        toClouds.l.push(inL, kBlock);
        toClouds.r.push(inR, kBlock);
        while (toClouds.l.available() >= kCloudsBlock) {
            float l[kCloudsBlock], r[kCloudsBlock];
            toClouds.l.pull(l, kCloudsBlock);
            toClouds.r.pull(r, kCloudsBlock);
            short cin[2 * kCloudsBlock], cout[2 * kCloudsBlock];
            for (int i = 0; i < kCloudsBlock; ++i) {
                cin[2 * i] = short(clampf(softclip(l[i]), -1.f, 1.f) * 32767.f);
                cin[2 * i + 1] = short(clampf(softclip(r[i]), -1.f, 1.f) * 32767.f);
            }
            clouds.process(cloudsControls(bypassTest), cin, cout, kCloudsBlock);
            float ol[kCloudsBlock], orr[kCloudsBlock];
            for (int i = 0; i < kCloudsBlock; ++i) {
                ol[i] = float(cout[2 * i]) / 32768.f;
                orr[i] = float(cout[2 * i + 1]) / 32768.f;
            }
            fromClouds.l.push(ol, kCloudsBlock);
            fromClouds.r.push(orr, kCloudsBlock);
        }
        float tl[256], tr[256];
        for (;;) {
            const int got = fromClouds.l.pull(tl, 256);
            fromClouds.r.pull(tr, got);
            if (got <= 0) break;
            wetL.push(tl, got);
            wetR.push(tr, got);
        }
        // Clouds works in 32-sample blocks at 32 kHz: until the FIFO has filled, it gives silence.
        if (!wetPrimed && wetL.size() >= size_t(2 * kBlock)) wetPrimed = true;
        for (int i = 0; i < kBlock; ++i) {
            if (wetPrimed && wetL.size() > 0) {
                outL[i] = wetL.pop();
                outR[i] = wetR.pop();
            } else {
                outL[i] = outR[i] = 0.f;
            }
        }
    }

    mi::CloudsControls cloudsControls(bool bypassTest) {
        mi::CloudsControls c;
        const float m = motionValue * P(kMDepth);
        const float bloom = P(kKBloom), space = P(kKSpace);
        c.mode = bypassTest ? 0 : std::min(3, std::max(0, I(kTMode)));
        c.position = clampf(P(kTPosition) + 0.15f * P(kKDrift) * motionValue, 0.f, 1.f);
        c.size = clampf(P(kTSize) + 0.5f * bloom + (I(kMTarget) == 5 ? 0.5f * m : 0.f), 0.f, 1.f);
        c.pitch = 0.f;
        c.density = clampf(P(kTDensity), 0.f, 1.f);
        c.texture = clampf(P(kTTexture) + 0.3f * space, 0.f, 1.f);
        c.dryWet = 1.f;                        // wet only: the dry sound stays at 48 kHz
        c.spread = clampf(P(kTSpread), 0.f, 1.f);
        c.feedback = clampf(P(kTFeedback), 0.f, 1.f);
        c.reverb = clampf(P(kTReverb) + 0.6f * space, 0.f, 1.f);
        c.freeze = P(kTFreeze) > 0.5f;
        return c;
    }

    // ---------------------------------------------------------------- one engine block (48 kHz)
    void renderBlock() {
        runMotion();
        runGenerator();

        std::memset(blockL, 0, sizeof(blockL));
        std::memset(blockR, 0, sizeof(blockR));
        int active = 0;
        for (auto& v : voices) {
            if (!v->active) continue;
            ++active;
            renderVoice(*v, blockL, blockR);
        }
        view.activeVoices.store(active);

        // Voices sum hot; keep a little headroom before the texture.
        for (int i = 0; i < kBlock; ++i) { blockL[i] *= 0.5f; blockR[i] *= 0.5f; }

        // TEXTURE: dry at 48 kHz, delayed to meet the wet path; wet through Clouds at 32 kHz.
        const float blend = clampf(P(kTBlend) + 0.4f * P(kKBloom), 0.f, 1.f);
        const bool needWet = blend > 0.001f || P(kTFreeze) > 0.5f;
        if (needWet && !cloudsActive) cloudsActive = true;
        float wl[kBlock] = {}, wr[kBlock] = {};
        if (cloudsActive) {
            runTexture(blockL, blockR, wl, wr, false);
            if (!needWet && blendState < 1e-3f) cloudsActive = false;
        }
        const int dsz = int(dryDelayL.size());
        for (int i = 0; i < kBlock; ++i) {
            blendState += (blend - blendState) * 0.002f;
            dryDelayL[size_t(dryWrite)] = blockL[i];
            dryDelayR[size_t(dryWrite)] = blockR[i];
            int rd = dryWrite - dryDelay;
            if (rd < 0) rd += dsz;
            const float dl = dryDelayL[size_t(rd)], dr = dryDelayR[size_t(rd)];
            dryWrite = (dryWrite + 1) % dsz;
            const float gd = std::cos(blendState * kPi * 0.5f), gw = std::sin(blendState * kPi * 0.5f);
            blockL[i] = dl * gd + wl[i] * gw * 1.6f;
            blockR[i] = dr * gd + wr[i] * gw * 1.6f;
        }

        // OUT: volume and a soft limit.
        const float vol = P(kVVolume);
        const float target = vol * vol * 2.f;
        for (int i = 0; i < kBlock; ++i) {
            volume += (target - volume) * 0.002f;
            blockL[i] = softclip(blockL[i] * volume);
            blockR[i] = softclip(blockR[i] * volume);
            peakL = std::max(peakL * 0.9997f, std::fabs(blockL[i]));
            peakR = std::max(peakR * 0.9997f, std::fabs(blockR[i]));
        }
        view.meterL.store(peakL);
        view.meterR.store(peakR);
    }

    void pumpTo(int n) {
        while (int(outL.size()) < n) {
            renderBlock();
            if (resample) {
                toHost.l.push(blockL, kBlock);
                toHost.r.push(blockR, kBlock);
                float tl[128], tr[128];
                for (;;) {
                    const int got = toHost.l.pull(tl, 128);
                    toHost.r.pull(tr, got);
                    if (got <= 0) break;
                    outL.push(tl, got);
                    outR.push(tr, got);
                }
            } else {
                outL.push(blockL, kBlock);
                outR.push(blockR, kBlock);
            }
        }
    }
};

// ---------------------------------------------------------------------------------------------
Engine::Engine() : d_(std::make_unique<Impl>()) {}
Engine::~Engine() = default;

void Engine::prepare(double hostRate, int maxBlock) {
    d_->hostRate = hostRate;
    d_->resample = std::fabs(hostRate - kEngineRate) > 0.5;
    if (d_->resample) d_->toHost.init(kEngineRate, hostRate);
    d_->outL.init(4096);
    d_->outR.init(4096);
    (void)maxBlock;
}

void Engine::reset() {
    for (auto& v : d_->voices) { v->active = false; v->gate = false; v->key = -1; }
    d_->held.clear();
    d_->sustained.clear();
    d_->pool.clear();
}

void Engine::setParams(const float* values) {
    for (int i = 0; i < kNumParams; ++i) d_->p[size_t(i)] = values[i];
}

void Engine::noteOn(int note, float velocity) { d_->keyDown(note, velocity); }
void Engine::noteOff(int note) { d_->keyUp(note); }
void Engine::allNotesOff() {
    for (auto& v : d_->voices) d_->releaseVoice(v.get());
    d_->held.clear();
    d_->sustained.clear();
    d_->pool.clear();
}
void Engine::setPitchBend(float b) { d_->bend = b; }
void Engine::setModWheel(float v) { d_->wheel = v; }
void Engine::setPressure(float v) { d_->pressure = v; }
void Engine::setSustain(bool down) {
    d_->sustain = down;
    if (!down) {
        auto keys = d_->sustained;
        d_->sustained.clear();
        for (int k : keys) d_->releaseKey(k);
    }
}
void Engine::setTempo(double bpm, bool playing, double) {
    if (bpm > 1.0) d_->bpm = bpm;
    d_->playing = playing;
}

void Engine::process(float* left, float* right, int n) {
    Impl& d = *d_;
    // The output FIFO holds a couple of host blocks; longer requests are served in pieces.
    constexpr int kPiece = 1024;
    while (n > 0) {
        const int m = std::min(n, kPiece);
        d.pumpTo(m);
        for (int i = 0; i < m; ++i) {
            left[i] = d.outL.pop();
            right[i] = d.outR.pop();
        }
        left += m;
        right += m;
        n -= m;
    }
}

EngineView& Engine::view() { return d_->view; }

int Engine::latencySamples() const { return 0; }

}  // namespace nm

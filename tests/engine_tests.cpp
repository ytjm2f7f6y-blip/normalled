// Normalled engine tests: every route makes sound, nothing blows up, and the parts behave.
//   ./engine_tests            (exit code 0 when everything passes)
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "nm_engine.h"
#include "nm_params.h"

using namespace nm;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

struct Rig {
    Engine e;
    std::vector<float> p;
    double rate;
    Rig(double r = 48000.0) : p(kNumParams), rate(r) {
        for (int i = 0; i < kNumParams; ++i) p[size_t(i)] = kParams[i].def;
        e.prepare(r, 512);
        e.setParams(p.data());
    }
    void set(Param id, float v) { p[size_t(id)] = v; e.setParams(p.data()); }
    // Render seconds of audio; returns RMS and peak, counts non-finite samples.
    struct Stats { double rms = 0, peak = 0; long bad = 0; double secondsCpu = 0; };
    Stats run(double seconds) {
        Stats s;
        const int n = int(seconds * rate);
        std::vector<float> l(512), r(512);
        double sum = 0;
        long count = 0;
        auto t0 = std::chrono::steady_clock::now();
        for (int done = 0; done < n; done += 512) {
            const int m = std::min(512, n - done);
            e.process(l.data(), r.data(), m);
            for (int i = 0; i < m; ++i) {
                if (!std::isfinite(l[size_t(i)]) || !std::isfinite(r[size_t(i)])) ++s.bad;
                sum += double(l[size_t(i)]) * l[size_t(i)] + double(r[size_t(i)]) * r[size_t(i)];
                s.peak = std::max(s.peak, double(std::fabs(l[size_t(i)])));
                ++count;
            }
        }
        s.secondsCpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        s.rms = std::sqrt(sum / std::max(1L, 2 * count));
        return s;
    }
};

static void testRoutes() {
    for (int route = 0; route < 6; ++route) {
        Rig rig;
        rig.set(kRoute, float(route));
        rig.e.noteOn(60, 0.9f);
        rig.e.noteOn(64, 0.8f);
        rig.e.noteOn(67, 0.7f);
        auto held = rig.run(1.0);
        rig.e.noteOff(60);
        rig.e.noteOff(64);
        rig.e.noteOff(67);
        auto tail = rig.run(6.0);
        auto after = rig.run(1.0);
        std::printf("route %-12s rms %.4f peak %.3f  tail %.4f  silence %.6f  (cpu %.0f%% of real time, 3 voices)\n",
                    kRouteNames[route], held.rms, held.peak, tail.rms, after.rms, 100.0 * held.secondsCpu / 1.0);
        CHECK(held.bad == 0 && tail.bad == 0, "route %s: non-finite samples", kRouteNames[route]);
        CHECK(held.rms > 0.01, "route %s: too quiet (%.5f)", kRouteNames[route], held.rms);
        CHECK(held.peak <= 1.0, "route %s: peak over full scale", kRouteNames[route]);
        CHECK(after.rms < held.rms * 0.05, "route %s: does not die away (%.5f)", kRouteNames[route], after.rms);
        CHECK(rig.e.view().activeVoices.load() == 0, "route %s: voices left on", kRouteNames[route]);
    }
}

static void testEveryModel() {
    for (int m = 0; m < 24; ++m) {
        Rig rig;
        rig.set(kRoute, kSubtractive);
        rig.set(kSrcModel, float(m));
        rig.set(kFCutoff, 0.9f);
        rig.e.noteOn(57, 1.f);
        auto s = rig.run(0.5);
        CHECK(s.bad == 0 && s.rms > 0.002, "source model %s: rms %.5f bad %ld", kSourceModels[m], s.rms, s.bad);
    }
    for (int m = 0; m < 7; ++m) {
        Rig rig;
        rig.set(kRoute, kCrossMod);
        rig.set(kXModel, float(m));
        rig.set(kFCutoff, 0.9f);
        rig.e.noteOn(57, 1.f);
        auto s = rig.run(0.5);
        CHECK(s.bad == 0 && s.rms > 0.002, "cross model %s: rms %.5f", kCrossModels[m], s.rms);
    }
    for (int m = 0; m < 6; ++m) {
        Rig rig;
        rig.set(kRoute, kStruck);
        rig.set(kRModel, float(m));
        rig.e.noteOn(57, 1.f);
        auto s = rig.run(0.5);
        CHECK(s.bad == 0 && s.rms > 0.002, "resonator model %s: rms %.5f", kResonatorModels[m], s.rms);
    }
    for (int m = 0; m < 4; ++m) {
        Rig rig;
        rig.set(kTMode, float(m));
        rig.set(kTBlend, 1.f);
        rig.e.noteOn(57, 1.f);
        auto s = rig.run(1.0);
        CHECK(s.bad == 0 && s.rms > 0.002, "texture mode %s: rms %.5f", kTextureModes[m], s.rms);
    }
}

static void testPitch() {
    // Plaits' FM engine with no modulation is a sine: count its zero crossings at A4.
    Rig rig;
    rig.set(kRoute, kSubtractive);
    rig.set(kSrcModel, 10);
    rig.set(kSrcHarmonics, 0.f);
    rig.set(kSrcTimbre, 0.f);
    rig.set(kSrcMorph, 0.f);
    rig.set(kFCutoff, 1.f);
    rig.set(kFHighPass, 0.f);
    rig.set(kVDetune, 0.f);
    rig.set(kWDrift, 0.f);
    rig.set(kTBlend, 0.f);
    rig.e.noteOn(69, 1.f);
    rig.run(0.3);
    std::vector<float> l(48000), r(48000);
    rig.e.process(l.data(), r.data(), 48000);
    int cross = 0;
    for (size_t i = 1; i < l.size(); ++i) if (l[i - 1] < 0.f && l[i] >= 0.f) ++cross;
    std::printf("A4 measures %d Hz\n", cross);
    CHECK(std::abs(cross - 440) <= 2, "A4 measured %d Hz", cross);
}

static void testRates() {
    for (double rate : {44100.0, 48000.0, 88200.0, 96000.0}) {
        Rig rig(rate);
        rig.set(kRoute, kSubtractive);
        rig.e.noteOn(60, 1.f);
        auto s = rig.run(1.0);
        CHECK(s.bad == 0 && s.rms > 0.01, "host rate %.0f: rms %.5f", rate, s.rms);
    }
}

static void testGenerate() {
    Rig rig;
    rig.set(kGRun, 1.f);
    rig.set(kGRate, 0.7f);
    rig.set(kGBias, 0.8f);
    rig.e.noteOn(48, 0.9f);
    auto s = rig.run(8.0);
    const int steps = rig.e.view().genStep.load();
    std::printf("generate: %d notes in 8 s, rms %.4f\n", steps, s.rms);
    CHECK(steps >= 8, "generate made only %d notes", steps);
    CHECK(s.rms > 0.005, "generate is silent");
    rig.e.noteOff(48);
    rig.run(1.0);
    const int later = rig.e.view().genStep.load();
    rig.run(3.0);
    CHECK(rig.e.view().genStep.load() == later, "generate keeps playing with no keys and HOLD off");
    // HOLD keeps it going.
    rig.set(kGHold, 1.f);
    rig.e.noteOn(50, 0.9f);
    rig.e.noteOff(50);
    const int a = rig.e.view().genStep.load();
    rig.run(4.0);
    CHECK(rig.e.view().genStep.load() > a + 2, "HOLD does not keep the generator playing");
}

static void testVoices() {
    Rig rig;
    rig.set(kRoute, kSubtractive);
    rig.set(kVVoices, 0);       // 4
    for (int n = 0; n < 8; ++n) rig.e.noteOn(48 + n, 0.8f);
    rig.run(0.2);
    CHECK(rig.e.view().activeVoices.load() == 4, "4 voices: %d active", rig.e.view().activeVoices.load());
    rig.e.allNotesOff();
    rig.run(6.0);
    rig.set(kVMode, 1);         // mono
    rig.e.noteOn(48, 0.8f);
    rig.e.noteOn(52, 0.8f);
    rig.run(0.2);
    CHECK(rig.e.view().activeVoices.load() == 1, "mono: %d active", rig.e.view().activeVoices.load());
    rig.e.allNotesOff();
    rig.run(6.0);
    rig.set(kVVoices, 1);       // 8 voices, so unison can stack 6
    rig.set(kVMode, 2);         // unison
    rig.e.noteOn(48, 0.8f);
    rig.run(0.2);
    CHECK(rig.e.view().activeVoices.load() == 6, "unison: %d active", rig.e.view().activeVoices.load());
}

static void testCpu() {
    // Eight voices on the deep route with the texture on: the heaviest normal patch.
    Rig rig;
    rig.set(kRoute, kDeep);
    rig.set(kTBlend, 0.5f);
    for (int n = 0; n < 8; ++n) rig.e.noteOn(48 + 3 * n, 0.8f);
    auto s = rig.run(2.0);
    std::printf("cpu: 8 voices, deep route, texture on: %.0f%% of one core here\n", 100.0 * s.secondsCpu / 2.0);
}

int main() {
    testRoutes();
    testEveryModel();
    testPitch();
    testRates();
    testGenerate();
    testVoices();
    testCpu();
    if (failures) { std::printf("%d FAILED\n", failures); return 1; }
    std::printf("all engine tests passed\n");
    return 0;
}

// Normalled's sound engine. The modules are Mutable Instruments' own code (third_party/eurorack,
// MIT licence): Plaits, Warps, Rings, Tides 2, Clouds and Marbles, driven the way their panels
// would drive them. Ripples (an analog module, so no code) is modelled in nm_dsp.h.
//
// This header has no Mutable or JUCE includes: the engine is a library with its own build flags.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "nm_params.h"

namespace nm {

constexpr int kMaxVoices = 16;
constexpr double kEngineRate = 48000.0;     // Plaits and Rings run at 48 kHz; the engine does too

// What the panel shows that comes from the sound: lamps, the note display and the meter.
struct EngineView {
    std::atomic<float> meterL{0.f}, meterR{0.f};
    std::atomic<int> activeVoices{0};
    std::atomic<int> genStep{0};             // counts generated notes, for the note display
    std::atomic<int> genNotes[12];           // the last 12 generated notes (-1: none)
    std::atomic<float> motion{0.f};          // the motion LFO, -1..1
    std::atomic<bool> genClock{false};
    EngineView() { for (auto& n : genNotes) n.store(-1); }
};

class Engine {
public:
    Engine();
    ~Engine();

    void prepare(double hostRate, int maxBlock);
    void reset();

    // The panel: one float per parameter (see nm_params.h). Call before process(); the engine
    // keeps its own copy.
    void setParams(const float* values);

    void noteOn(int note, float velocity);
    void noteOff(int note);
    void allNotesOff();
    void setPitchBend(float bend);          // -1..1
    void setModWheel(float v);              // 0..1
    void setPressure(float v);              // 0..1 (channel pressure; poly pressure is folded in)
    void setSustain(bool down);
    void setTempo(double bpm, bool playing, double ppq);

    // Render n samples at the host rate (stereo, overwriting).
    void process(float* left, float* right, int n);

    EngineView& view();
    int latencySamples() const;

private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

}  // namespace nm

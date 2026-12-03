// Normalled: thin wrappers round Mutable Instruments' modules.
//
// Each module's code lives in its own source file (nm_mi_*.cpp): their resource headers define
// the same table names as macros with different values, so two modules must never meet in one
// translation unit. These wrappers only pass the controls in and the audio out; the sound is
// Mutable's code, unchanged.
#pragma once

#include <cstdint>
#include <memory>

namespace nm::mi {

// ---- Plaits: the macro oscillator (one voice). 48 kHz, blocks of up to 24.
struct PlaitsControls {
    float note, harmonics, timbre, morph, decay, colour;
    int engine;
    bool triggerPatched;      // Plaits' own low-pass gate and decay envelope, fired by trigger
    float trigger;
};
class Plaits {
public:
    Plaits();
    ~Plaits();
    void render(const PlaitsControls& c, float* out, float* aux, int n);
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// ---- Warps: the meta-modulator. Runs at 48 kHz (its oscillator's note is compensated).
struct WarpsControls {
    float algorithm;          // 0..1, as Warps' ALGORITHM knob
    float timbre;             // 0..1
    float level1, level2;     // channel drives
    float note;               // the internal oscillator's note
    int carrierShape;         // 0 external (the second input), 1..3 sine, triangle, saw
};
class Warps {
public:
    Warps();
    ~Warps();
    void process(const WarpsControls& c, const float* modulator, const float* carrier, float* out, int n);
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// ---- Rings: the resonator (one part, one voice). 48 kHz, blocks of up to 24.
struct RingsControls {
    int model;                // 0..5 (Rings' six, the last three its bonus models)
    float structure, brightness, damping, position;
    float note;
    bool strum, internalExciter;
};
class Rings {
public:
    Rings();
    ~Rings();
    void process(const RingsControls& c, const float* in, float* out, float* aux, int n);
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// ---- Tides 2: the slope generator (envelopes and the motion LFO).
enum class TidesRamp { AD, Looping, AR };
class Tides {
public:
    Tides();
    ~Tides();
    // gate: per sample, held high or low; rising/falling mark edges at sample 0.
    // frequency is in cycles per sample. Writes the main output (channel 1), as Tides outputs it.
    void render(TidesRamp ramp, float frequency, float pw, float shape, float smoothness,
                bool gateHigh, bool rising, bool falling, float* out, int n);
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// ---- Clouds: the texture synthesizer. 32 kHz, blocks of 32, 16-bit stereo.
struct CloudsControls {
    int mode;                 // granular, stretch, looping delay, spectral
    float position, size, pitch, density, texture, dryWet, spread, feedback, reverb;
    bool freeze;
};
class Clouds {
public:
    Clouds();
    ~Clouds();
    void setBypass(bool b);
    void process(const CloudsControls& c, const short* inLR, short* outLR, int n);   // interleaved L R
    void reset();
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

// ---- Marbles: the random sampler (one T and one X step per call, at a control rate).
struct MarblesControls {
    float rate;               // Marbles' T rate, in semitones about its 2 Hz centre (-60..60)
    float tBias, xSpread, xBias, xSteps, dejaVu;
    int length;               // the deja vu loop, in steps
    int scale;                // one of the six preset scales
};
class Marbles {
public:
    explicit Marbles(float controlRate);
    ~Marbles();
    // Returns T1's gate and the master clock's state; x is X1's voltage (the narrow range).
    void step(const MarblesControls& c, bool& t1, bool& t3, bool& clock, float& x);
private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

}  // namespace nm::mi

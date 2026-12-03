// Normalled: every control on the panel, as one table.
//
// The engine reads a plain float per parameter: a choice or a whole number as its index or value,
// a switch as 0 or 1, a knob as 0..1 (or -1..1 when it is bipolar). The plugin builds its
// parameters from this table, so the panel, the engine and saved sessions can never disagree.
#pragma once

namespace nm {

enum class Kind { Knob, Bipolar, Int, Choice, Toggle };

struct ParamSpec {
    const char* id;           // stable: saved in sessions and presets
    const char* name;         // shown to the host and in the value tag
    const char* section;
    Kind kind;
    float min, max, def;
    const char* const* choices;
    int numChoices;
};

enum Param : int {
    kRoute,
    // SOURCE: the macro oscillator (Plaits)
    kSrcModel, kSrcHarmonics, kSrcTimbre, kSrcMorph, kSrcOctave, kSrcAux, kSrcDecay, kSrcColour,
    // CROSS: the meta-modulator (Warps)
    kXModel, kXAmount, kXTimbre, kXCarrier, kXLevel, kXIntOsc, kXWave,
    // RESONATOR (Rings)
    kRModel, kRStructure, kRBrightness, kRDamping, kRPosition, kRTune, kRSpread, kRExcite,
    // FILTER (modelled on the Ripples circuit)
    kFMode, kFCutoff, kFResonance, kFEnv, kFDrive, kFKeyTrack, kFVelocity, kFHighPass,
    // AMP: an envelope from Tides into a VCA
    kARise, kAFall, kAShape, kAVelocity,
    // TEXTURE (Clouds)
    kTMode, kTPosition, kTSize, kTDensity, kTTexture, kTBlend, kTSpread, kTFeedback, kTReverb, kTFreeze,
    // GENERATE (Marbles)
    kGRun, kGHold, kGRate, kGSpread, kGBias, kGRepeat, kGScale, kGSteps, kGGate,
    // MOTION (Tides) and the controls wired in from the keyboard
    kMTarget, kMRate, kMShape, kMDepth, kMSync, kWVelocity, kWWheel, kWPressure, kWDrift,
    // MACROS
    kKBloom, kKSpace, kKGrit, kKDrift,
    // VOICE · OUT
    kVVoices, kVMode, kVBend, kVGlide, kVDetune, kVTune, kVVolume,
    kNumParams
};

extern const ParamSpec kParams[kNumParams];

// Choice lists, in the order the engine uses them.
extern const char* const kRouteNames[6];
extern const char* const kSourceModels[24];
extern const char* const kCrossModels[7];
extern const char* const kResonatorModels[6];
extern const char* const kFilterModes[3];
extern const char* const kTextureModes[4];
extern const char* const kScaleNames[6];
extern const char* const kMotionTargets[6];

enum Route { kSubtractive, kLpGate, kStruck, kStrummed, kCrossMod, kDeep };

// Which blocks a route uses (the panel lights them, the engine runs only these).
struct RouteBlocks { bool source, cross, resonator, filter; };
RouteBlocks routeBlocks(int route);

}  // namespace nm

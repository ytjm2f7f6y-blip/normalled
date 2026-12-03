#include "nm_params.h"

namespace nm {

const char* const kRouteNames[6] = {"subtractive", "lp gate", "struck", "strummed", "cross-mod", "deep"};
const char* const kSourceModels[24] = {
    "va + filter", "phase dist", "six-op 1", "six-op 2", "six-op 3", "wave terrain", "string machine", "chiptune",
    "virtual analog", "waveshaper", "fm", "grain", "additive", "wavetable", "chord", "speech",
    "swarm", "noise", "particle", "string", "modal", "bass drum", "snare", "hi-hat"};
const char* const kCrossModels[7] = {"crossfade", "fold", "diode ring", "digital ring", "xor", "compare", "vocoder"};
const char* const kResonatorModels[6] = {"modal", "sympathetic", "string", "fm voice", "quantized", "string + reverb"};
const char* const kFilterModes[3] = {"lp4", "lp2", "bp2"};
const char* const kTextureModes[4] = {"granular", "stretch", "looping delay", "spectral"};
const char* const kScaleNames[6] = {"major", "minor", "pentatonic", "pelog", "bhairav", "shri"};
const char* const kMotionTargets[6] = {"harmonics", "timbre", "morph", "brightness", "cutoff", "size"};

static const char* const kOnOff[2] = {"off", "on"};
static const char* const kWaves[3] = {"sine", "triangle", "saw"};
static const char* const kSteps[2] = {"8", "16"};
static const char* const kGates[3] = {"short", "long", "tie"};
static const char* const kVoices[3] = {"4", "8", "16"};
static const char* const kModes[3] = {"poly", "mono", "unison"};
static const char* const kBends[2] = {"2", "12"};

#define KNOB(id, name, sec, def) {id, name, sec, Kind::Knob, 0.f, 1.f, def, nullptr, 0}
#define BIP(id, name, sec, def) {id, name, sec, Kind::Bipolar, -1.f, 1.f, def, nullptr, 0}
#define CHOICE(id, name, sec, list, n, def) {id, name, sec, Kind::Choice, 0.f, float(n - 1), def, list, n}
#define TOGGLE(id, name, sec, def) {id, name, sec, Kind::Toggle, 0.f, 1.f, def, kOnOff, 2}

const ParamSpec kParams[kNumParams] = {
    CHOICE("route", "Route", "route", kRouteNames, 6, 2),

    CHOICE("src_model", "Source model", "source", kSourceModels, 24, 13),
    KNOB("src_harmonics", "Harmonics", "source", 0.62f),
    KNOB("src_timbre", "Timbre", "source", 0.40f),
    KNOB("src_morph", "Morph", "source", 0.71f),
    {"src_octave", "Octave", "source", Kind::Int, -2.f, 2.f, 0.f, nullptr, 0},
    TOGGLE("src_aux", "Aux out", "source", 0),
    KNOB("src_decay", "Gate decay", "source", 0.50f),
    KNOB("src_colour", "Gate colour", "source", 0.40f),

    CHOICE("x_model", "Cross model", "cross", kCrossModels, 7, 1),
    KNOB("x_amount", "Cross amount", "cross", 0.35f),
    KNOB("x_timbre", "Cross timbre", "cross", 0.50f),
    {"x_carrier", "Carrier", "cross", Kind::Int, -12.f, 12.f, 7.f, nullptr, 0},
    KNOB("x_level", "Cross level", "cross", 0.80f),
    TOGGLE("x_intosc", "Internal oscillator", "cross", 1),
    CHOICE("x_wave", "Carrier wave", "cross", kWaves, 3, 0),

    CHOICE("r_model", "Resonator model", "resonator", kResonatorModels, 6, 1),
    KNOB("r_structure", "Structure", "resonator", 0.48f),
    KNOB("r_brightness", "Brightness", "resonator", 0.66f),
    KNOB("r_damping", "Damping", "resonator", 0.72f),
    KNOB("r_position", "Position", "resonator", 0.30f),
    BIP("r_tune", "Fine tune", "resonator", 0.f),
    KNOB("r_spread", "Stereo spread", "resonator", 0.60f),
    KNOB("r_excite", "Exciter level", "resonator", 0.70f),

    CHOICE("f_mode", "Filter mode", "filter", kFilterModes, 3, 0),
    KNOB("f_cutoff", "Cutoff", "filter", 0.58f),
    KNOB("f_resonance", "Resonance", "filter", 0.35f),
    BIP("f_env", "Filter envelope", "filter", 0.f),
    KNOB("f_drive", "Drive", "filter", 0.20f),
    TOGGLE("f_keytrack", "Key track", "filter", 1),
    KNOB("f_velocity", "Velocity to cutoff", "filter", 0.40f),
    KNOB("f_highpass", "High-pass", "filter", 0.10f),

    KNOB("a_rise", "Rise", "amp", 0.10f),
    KNOB("a_fall", "Fall", "amp", 0.62f),
    KNOB("a_shape", "Shape", "amp", 0.50f),
    KNOB("a_velocity", "Velocity", "amp", 0.60f),

    CHOICE("t_mode", "Texture mode", "texture", kTextureModes, 4, 0),
    KNOB("t_position", "Position", "texture", 0.50f),
    KNOB("t_size", "Size", "texture", 0.58f),
    KNOB("t_density", "Density", "texture", 0.64f),
    KNOB("t_texture", "Texture", "texture", 0.70f),
    KNOB("t_blend", "Blend", "texture", 0.30f),
    KNOB("t_spread", "Texture spread", "texture", 0.70f),
    KNOB("t_feedback", "Feedback", "texture", 0.30f),
    KNOB("t_reverb", "Reverb", "texture", 0.50f),
    TOGGLE("t_freeze", "Freeze", "texture", 0),

    TOGGLE("g_run", "Generate", "generate", 0),
    TOGGLE("g_hold", "Hold", "generate", 0),
    KNOB("g_rate", "Generate rate", "generate", 0.50f),
    KNOB("g_spread", "Generate spread", "generate", 0.55f),
    KNOB("g_bias", "Generate bias", "generate", 0.50f),
    KNOB("g_repeat", "Repeat", "generate", 0.80f),
    CHOICE("g_scale", "Scale", "generate", kScaleNames, 6, 2),
    CHOICE("g_steps", "Steps", "generate", kSteps, 2, 1),
    CHOICE("g_gate", "Gate length", "generate", kGates, 3, 1),

    CHOICE("m_target", "Motion target", "motion", kMotionTargets, 6, 0),
    KNOB("m_rate", "Motion rate", "motion", 0.35f),
    KNOB("m_shape", "Motion shape", "motion", 0.40f),
    KNOB("m_depth", "Motion depth", "motion", 0.0f),
    TOGGLE("m_sync", "Motion sync", "motion", 0),
    KNOB("w_velocity", "Velocity to timbre", "motion", 0.40f),
    KNOB("w_wheel", "Mod wheel to morph", "motion", 0.75f),
    KNOB("w_pressure", "Pressure to brightness", "motion", 0.50f),
    KNOB("w_drift", "Drift", "motion", 0.15f),

    KNOB("k_bloom", "Bloom", "macros", 0.f),
    KNOB("k_space", "Space", "macros", 0.f),
    KNOB("k_grit", "Grit", "macros", 0.f),
    KNOB("k_drift", "Drift macro", "macros", 0.f),

    CHOICE("v_voices", "Voices", "voice", kVoices, 3, 1),
    CHOICE("v_mode", "Voice mode", "voice", kModes, 3, 0),
    CHOICE("v_bend", "Bend range", "voice", kBends, 2, 0),
    KNOB("v_glide", "Glide", "voice", 0.f),
    KNOB("v_detune", "Detune", "voice", 0.20f),
    BIP("v_tune", "Tune", "voice", 0.f),
    KNOB("v_volume", "Volume", "voice", 0.72f),
};

RouteBlocks routeBlocks(int route) {
    switch (route) {
        case kSubtractive: return {true, false, false, true};
        case kLpGate: return {true, false, false, false};
        case kStruck: return {true, false, true, false};
        case kStrummed: return {false, false, true, true};
        case kCrossMod: return {true, true, false, true};
        default: return {true, true, true, true};
    }
}

}  // namespace nm

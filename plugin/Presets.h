// Normalled: the factory patches.
//
// Each patch starts from init (every control at its default) and sets only what differs, written
// as "id:value" pairs. Choices and switches are their index (see engine/nm_params.cpp for the
// lists); knobs run 0..1 (bipolar ones -1..1).
//
//   routes      0 subtractive 1 lp gate 2 struck 3 strummed 4 cross-mod 5 deep
//   src_model   0 va+filter 1 phase dist 2-4 six-op 5 wave terrain 6 string machine 7 chiptune
//               8 virtual analog 9 waveshaper 10 fm 11 grain 12 additive 13 wavetable 14 chord
//               15 speech 16 swarm 17 noise 18 particle 19 string 20 modal 21-23 drums
//   x_model     0 crossfade 1 fold 2 diode ring 3 digital ring 4 xor 5 compare 6 vocoder
//   r_model     0 modal 1 sympathetic 2 string 3 fm voice 4 quantized 5 string + reverb
//   f_mode      0 lp4 1 lp2 2 bp2          t_mode 0 granular 1 stretch 2 looping delay 3 spectral
//   g_scale     0 major 1 minor 2 pentatonic 3 pelog 4 bhairav 5 shri
//   m_target    0 harmonics 1 timbre 2 morph 3 brightness 4 cutoff 5 size
#pragma once

namespace npre {

struct Factory {
    const char* name;
    const char* category;
    const char* values;
};

inline constexpr const char* kCategories[] = {"generative", "ambient", "complex", "plucked", "pads", "bass"};
inline constexpr int kNumCategories = 6;

inline constexpr Factory kFactory[] = {
    // ---- generative: hold a key (or a chord) and let it play
    {"sixteen marbles", "generative",
     "route:2 src_model:17 src_decay:0.35 src_colour:0.55 r_model:0 r_structure:0.35 r_brightness:0.62 r_damping:0.55 r_position:0.3 "
     "a_rise:0 a_fall:0.55 g_run:1 g_hold:1 g_rate:0.62 g_spread:0.6 g_bias:0.55 g_repeat:0.5 g_scale:2 g_steps:1 g_gate:0 "
     "t_mode:0 t_blend:0.35 t_size:0.6 t_density:0.55 t_texture:0.6 t_reverb:0.5 k_space:0.3"},
    {"tide clock", "generative",
     "route:1 src_model:10 src_harmonics:0.35 src_timbre:0.5 src_morph:0.3 src_decay:0.45 src_colour:0.6 a_fall:0.5 "
     "g_run:1 g_hold:1 g_rate:0.55 g_spread:0.5 g_repeat:0.85 g_scale:0 g_steps:0 g_gate:1 "
     "m_target:1 m_depth:0.3 m_rate:0.45 m_sync:1 t_mode:2 t_blend:0.3 t_position:0.4 t_feedback:0.5 t_reverb:0.35"},
    {"the kettle is thinking", "generative",
     "route:5 src_model:5 src_harmonics:0.45 src_timbre:0.35 src_morph:0.6 x_model:1 x_amount:0.4 r_model:1 r_structure:0.5 "
     "r_brightness:0.55 r_damping:0.7 r_excite:1 f_mode:1 f_cutoff:0.7 f_resonance:0.25 a_rise:0.05 a_fall:0.6 "
     "g_run:1 g_hold:1 g_rate:0.45 g_spread:0.75 g_bias:0.45 g_repeat:0.3 g_scale:4 "
     "m_target:2 m_depth:0.5 m_rate:0.25 t_mode:3 t_blend:0.4 t_reverb:0.5"},
    {"pentatonic rain", "generative",
     "route:2 src_model:18 src_harmonics:0.6 src_timbre:0.4 src_decay:0.3 r_model:0 r_structure:0.3 r_brightness:0.75 r_damping:0.6 "
     "a_fall:0.5 g_run:1 g_hold:1 g_rate:0.75 g_spread:0.8 g_bias:0.6 g_repeat:0.2 g_scale:2 g_gate:0 "
     "t_mode:0 t_blend:0.45 t_density:0.7 t_size:0.55 t_reverb:0.6 k_space:0.25"},
    {"night shift", "generative",
     "route:4 src_model:8 src_harmonics:0.4 src_timbre:0.45 src_morph:0.35 x_model:2 x_amount:0.45 x_carrier:7 "
     "f_cutoff:0.5 f_resonance:0.45 f_env:0.4 a_fall:0.4 g_run:1 g_hold:1 g_rate:0.58 g_spread:0.55 g_repeat:0.9 g_scale:1 "
     "g_steps:1 g_gate:1 t_mode:2 t_blend:0.3 t_position:0.55 t_feedback:0.45"},
    {"self-playing garden", "generative",
     "route:3 r_model:2 r_structure:0.25 r_brightness:0.55 r_damping:0.6 r_position:0.25 f_mode:1 f_cutoff:0.7 "
     "a_fall:0.65 g_run:1 g_hold:1 g_rate:0.5 g_spread:0.65 g_scale:3 g_repeat:0.6 "
     "t_mode:0 t_blend:0.4 t_reverb:0.7 t_size:0.7 k_space:0.35"},

    // ---- ambient
    {"slow tide garden", "ambient",
     "route:2 src_model:20 src_harmonics:0.4 src_timbre:0.35 r_model:5 r_structure:0.55 r_brightness:0.5 r_damping:0.85 "
     "a_rise:0.3 a_fall:0.8 g_run:1 g_hold:1 g_rate:0.35 g_spread:0.55 g_repeat:0.7 g_scale:2 "
     "m_target:3 m_depth:0.4 m_rate:0.2 t_mode:1 t_blend:0.55 t_size:0.75 t_reverb:0.7 t_feedback:0.4 k_bloom:0.4 k_space:0.65"},
    {"frozen breath", "ambient",
     "route:3 r_model:1 r_structure:0.6 r_brightness:0.45 r_damping:0.9 f_mode:1 f_cutoff:0.55 a_rise:0.45 a_fall:0.85 "
     "t_mode:0 t_blend:0.6 t_density:0.4 t_size:0.8 t_texture:0.7 t_reverb:0.8 t_feedback:0.3 k_space:0.7 w_drift:0.25"},
    {"porch at dusk", "ambient",
     "route:0 src_model:6 src_harmonics:0.5 src_timbre:0.4 src_morph:0.45 f_cutoff:0.52 f_resonance:0.2 f_env:0.25 "
     "a_rise:0.5 a_fall:0.65 m_target:4 m_depth:0.25 m_rate:0.15 t_mode:1 t_blend:0.35 t_reverb:0.6 v_detune:0.35 w_drift:0.3"},
    {"glass harbour", "ambient",
     "route:5 src_model:12 src_harmonics:0.55 src_timbre:0.45 x_model:0 x_amount:0.3 r_model:0 r_brightness:0.8 r_damping:0.75 r_excite:0.95 "
     "f_mode:1 f_cutoff:0.75 a_rise:0.2 a_fall:0.75 g_run:1 g_hold:1 g_rate:0.4 g_scale:0 g_repeat:0.65 "
     "t_mode:3 t_blend:0.45 t_reverb:0.6 k_space:0.4"},
    {"long weekend", "ambient",
     "route:3 r_model:5 r_structure:0.3 r_brightness:0.55 r_damping:0.7 f_mode:1 f_cutoff:0.65 a_fall:0.75 "
     "t_mode:2 t_blend:0.3 t_position:0.6 t_feedback:0.55 t_reverb:0.45 k_space:0.4"},
    {"fog machine", "ambient",
     "route:0 src_model:16 src_harmonics:0.4 src_timbre:0.6 src_morph:0.5 f_cutoff:0.38 f_resonance:0.55 f_env:0.2 "
     "a_rise:0.7 a_fall:0.85 m_target:4 m_depth:0.35 m_rate:0.1 t_mode:0 t_blend:0.6 t_density:0.75 t_texture:0.8 t_reverb:0.75"},

    // ---- complex
    {"mechanical choir", "complex",
     "route:4 src_model:15 src_harmonics:0.5 src_timbre:0.45 src_morph:0.4 x_model:6 x_amount:0.6 x_intosc:1 x_wave:2 x_carrier:0 "
     "f_mode:1 f_cutoff:0.7 a_rise:0.1 a_fall:0.5 m_target:2 m_depth:0.4 m_rate:0.3 t_mode:0 t_blend:0.3"},
    {"folding chair", "complex",
     "route:4 src_model:9 src_harmonics:0.5 src_timbre:0.55 x_model:1 x_amount:0.55 x_level:0.9 f_cutoff:0.6 f_resonance:0.35 "
     "f_env:0.35 a_fall:0.45 m_target:1 m_depth:0.45 m_rate:0.4 m_sync:1 t_blend:0.15"},
    {"bent tine", "complex",
     "route:5 src_model:10 src_harmonics:0.6 src_timbre:0.4 x_model:3 x_amount:0.4 x_carrier:5 r_model:3 r_structure:0.4 "
     "r_brightness:0.6 r_damping:0.6 f_mode:1 f_cutoff:0.7 a_fall:0.6 g_run:1 g_hold:1 g_rate:0.5 g_scale:5 g_repeat:0.5 t_blend:0.25"},
    {"metal weather", "complex",
     "route:5 src_model:18 src_harmonics:0.7 x_model:4 x_amount:0.35 r_model:0 r_brightness:0.85 r_damping:0.7 "
     "f_mode:2 f_cutoff:0.6 f_resonance:0.5 a_fall:0.7 g_run:1 g_hold:1 g_rate:0.4 g_spread:0.85 g_repeat:0.1 g_scale:3 "
     "t_mode:3 t_blend:0.5 t_reverb:0.5"},
    {"ring the changes", "complex",
     "route:4 src_model:3 src_harmonics:0.4 src_timbre:0.5 x_model:2 x_amount:0.5 x_carrier:-5 f_cutoff:0.55 f_env:0.3 "
     "a_fall:0.5 m_target:0 m_depth:0.4 m_rate:0.3 t_blend:0.2"},

    // ---- plucked
    {"struck kalimba", "plucked",
     "route:2 src_model:10 src_harmonics:0.3 src_timbre:0.3 src_decay:0.25 r_model:0 r_structure:0.25 r_brightness:0.6 "
     "r_damping:0.45 r_position:0.2 a_fall:0.5 t_blend:0.15 t_reverb:0.4"},
    {"nylon dream", "plucked",
     "route:3 r_model:2 r_structure:0.2 r_brightness:0.5 r_damping:0.5 r_position:0.15 f_mode:1 f_cutoff:0.7 a_fall:0.55 "
     "t_mode:2 t_blend:0.15 t_reverb:0.4"},
    {"marimba in fog", "plucked",
     "route:2 src_model:17 src_decay:0.2 r_model:0 r_structure:0.42 r_brightness:0.4 r_damping:0.5 a_fall:0.5 "
     "g_run:1 g_hold:1 g_rate:0.55 g_scale:2 g_repeat:0.6 t_blend:0.4 t_reverb:0.6 k_space:0.3"},
    {"rubber band", "plucked",
     "route:1 src_model:1 src_harmonics:0.45 src_timbre:0.55 src_decay:0.3 src_colour:0.3 a_fall:0.35 t_blend:0.1"},

    // ---- pads
    {"warm static", "pads",
     "route:0 src_model:8 src_harmonics:0.45 src_timbre:0.55 src_morph:0.5 f_cutoff:0.5 f_resonance:0.25 f_env:0.2 "
     "a_rise:0.55 a_fall:0.7 t_mode:0 t_blend:0.35 t_texture:0.75 v_detune:0.4 w_drift:0.35 k_drift:0.2"},
    {"cathedral of sorts", "pads",
     "route:5 src_model:14 src_harmonics:0.5 src_timbre:0.4 x_model:0 x_amount:0.25 r_model:1 r_damping:0.8 r_brightness:0.5 "
     "f_mode:1 f_cutoff:0.6 a_rise:0.6 a_fall:0.85 t_mode:1 t_blend:0.5 t_reverb:0.85 k_space:0.6"},
    {"soft focus", "pads",
     "route:0 src_model:13 src_harmonics:0.3 src_timbre:0.4 src_morph:0.6 f_mode:1 f_cutoff:0.48 a_rise:0.5 a_fall:0.7 "
     "m_target:2 m_depth:0.3 m_rate:0.2 t_mode:3 t_blend:0.25"},

    // ---- bass
    {"round bottom", "bass",
     "route:0 src_model:8 src_octave:-1 src_harmonics:0.2 src_timbre:0.3 f_cutoff:0.35 f_resonance:0.3 f_env:0.45 f_velocity:0.5 "
     "a_rise:0 a_fall:0.35 v_mode:1 v_glide:0.15 t_blend:0"},
    {"wobbly table", "bass",
     "route:1 src_model:9 src_octave:-1 src_harmonics:0.4 src_timbre:0.45 src_decay:0.5 a_fall:0.4 "
     "m_target:1 m_depth:0.6 m_rate:0.55 m_sync:1 v_mode:1 t_blend:0"},
    {"sub committee", "bass",
     "route:0 src_model:0 src_octave:-1 src_harmonics:0.1 src_timbre:0.25 f_cutoff:0.28 f_resonance:0.15 f_env:0.3 f_drive:0.4 "
     "a_fall:0.3 v_mode:1 t_blend:0"},
};

inline constexpr int kNumFactory = int(sizeof(kFactory) / sizeof(kFactory[0]));

// Starting points for "new from route": init, with the route and a few settings that suit it.
inline constexpr const char* kRouteStarts[6] = {
    "route:0 src_model:8 f_cutoff:0.55 f_env:0.3 a_fall:0.5 t_blend:0.15",
    "route:1 src_model:10 src_decay:0.45 src_colour:0.5 a_fall:0.5 t_blend:0.15",
    "route:2 src_model:17 src_decay:0.3 r_model:0 t_blend:0.2",
    "route:3 r_model:2 f_mode:1 f_cutoff:0.7 t_blend:0.2",
    "route:4 src_model:8 x_model:2 x_amount:0.4 f_cutoff:0.6 t_blend:0.15",
    "route:5 src_model:13 x_model:1 r_model:1 f_mode:1 f_cutoff:0.6 t_blend:0.25",
};

}  // namespace npre

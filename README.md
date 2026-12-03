# Normalled

A polyphonic modular voice by Rumpus Room Records, an Audio Unit instrument for Logic. Six
classic open-source eurorack modules, their own DSP code compiled in unchanged, pre-patched six
ways, with one knob, key or fader for every function and no shift layer. A petrol powder-coated
panel with walnut cheeks, Moog-style knobs and amber readouts, rendered in Blender.

![Normalled's panel](docs/panel.jpg)

![The patch library](docs/library.jpg)

## The modules

| On the panel | What it is | Code |
| --- | --- | --- |
| SOURCE | macro oscillator, 24 models (virtual analog to speech, chords and drums) | `third_party/eurorack/plaits` |
| CROSS | meta modulator: crossfade, fold, ring mods, XOR, compare, vocoder | `third_party/eurorack/warps` |
| RESONATOR | modal, sympathetic-string, string, FM and chord resonators | `third_party/eurorack/rings` |
| FILTER | four-stage transconductance low-pass, LP4 / LP2 / BP2 taps | Normalled's own model |
| AMP | attack-release envelope into a VCA | `third_party/eurorack/tides2` |
| TEXTURE | granular, stretch, looping delay and spectral, across all voices | `third_party/eurorack/clouds` |
| GENERATE | random sequencer: rate, spread, bias, repeat, six scales | `third_party/eurorack/marbles` |
| MOTION | an LFO for one target, free or synced to Logic | `third_party/eurorack/tides2` |

**Routes** (the ROUTE knob): 1 subtractive (source, filter), 2 lp gate (source through its own
low-pass gate), 3 struck (source excites the resonator), 4 strummed (the resonator's own
exciter, into the filter), 5 cross-mod (source against the cross module's oscillator, into the
filter), 6 deep (all of them). The rail under the header and each module's lamp show the path.

Each voice runs its own source, cross, resonator, filter and amp; the texture processes the
mix. 4, 8 or 16 voices; poly, mono (legato, with glide) or unison (6 stacked, detuned).

## Playing it

See `packaging/READ_ME.txt` (it goes on the disk image). In short: knobs, trimmers and faders
drag (Shift for fine), scroll and double-click for the default; keys click; the small knob by
each module's readout picks its model; PATCH steps through patches, BROWSE opens the library.
27 factory patches across generative, ambient, complex, plucked, pads and bass; your own are
saved to `~/Library/Audio/Presets/Rumpus Room Records/Normalled`.

## Building

GitHub Actions builds the Mac Audio Unit (universal, macOS 11 and up) on every push: engine and
plugin tests, window snapshots, `auval -strict`, an Audio Unit host check, pluginval at
strictness 5, then a disk image (`normalled-mac.dmg`, attached to releases on `v*` tags).

Locally:

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

On Linux the same builds a VST3, only so the code and tests can be checked.

### Layout

- `engine/`: the synth, no JUCE. `nm_params.*` is the one table of controls; `nm_mi*.{h,cpp}`
  wrap each module (each in its own file: their tables share names); `nm_engine.cpp` runs the
  voices at a fixed 48 kHz in blocks of 24, the texture at 32 kHz, and resamples to the host.
- `plugin/`: the Audio Unit (parameters, MIDI, patches, undo, compare) and its window.
- `art/`: the panel. `layout.py` places everything; `textures.py` draws the print and the wear;
  `render.py` builds the panel and parts in Blender and renders them with Cycles;
  `gen_layout_h.py` writes `plugin/Layout.h` so the controls sit on the rendered parts;
  `render_all.sh` renders everything (about an hour on two cores) and `pack_assets.py` puts it
  in `plugin/assets`. Needs `pip install bpy pillow numpy`.
- `third_party/eurorack/`: the modules' code, MIT licensed. See `NOTICE.md`.
- `tests/`: engine tests, a host-style plugin test, window snapshots, the Audio Unit host check.

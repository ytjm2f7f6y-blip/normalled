# Third-party code and fonts in Normalled

## The modules' DSP code

`third_party/eurorack/` holds, unchanged, the DSP code of six modules from Emilie Gillet's
open-source eurorack repository (https://github.com/pichenettes/eurorack, at the commit in
`third_party/eurorack/EURORACK_COMMIT`) and the `stmlib` library it uses
(https://github.com/pichenettes/stmlib, at `STMLIB_COMMIT`). Only the code the upstream
repository releases under the MIT License is used (its STM32 projects); none of its GPL code (the
AVR projects) is included. Three small headers the test builds expect were added beside it:
`warps/drivers/debug_pin.h`, `clouds/drivers/debug_pin.h` (both empty stand-ins) and
`plaits/user_data.h` (copied from the same repository).

| Directory | What Normalled uses it for |
| --- | --- |
| `plaits/` | SOURCE, the macro oscillator (all 24 models) |
| `warps/` | CROSS, the meta modulator |
| `rings/` | RESONATOR, the modal resonator |
| `tides2/` | the AMP envelope and the MOTION LFO |
| `clouds/` | TEXTURE, the granular processor |
| `marbles/` | GENERATE, the random sequencer (and its six scales, in `engine/nm_scales.h`) |
| `stmlib/` | the shared DSP library |

The FILTER is Normalled's own model of a four-stage transconductance low-pass (written for
Normalled; no code from any port of it was used).

As the upstream repository asks, the name of its maker's company is not used on Normalled's
panel or in its name.

The MIT License, as it appears at the top of each of those files:

```
Copyright 2012-2026 Emilie Gillet.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## JUCE

The plugin is built with JUCE 9 (https://juce.com), fetched at build time, under its own licence.

## Fonts

- Barlow, Barlow Condensed (Jeremy Tribby): SIL Open Font License 1.1 (`art/fonts/OFL-Barlow.txt`)
- Jost (indestructible type*): SIL Open Font License 1.1 (`art/fonts/OFL-Jost.txt`)
- Permanent Marker (Font Diner): Apache License 2.0 (`art/fonts/LICENSE-PermanentMarker.txt`)

Barlow and Barlow Condensed are embedded in the plugin for its readouts; the others are only
printed into the rendered panel.

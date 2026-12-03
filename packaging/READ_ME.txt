Normalled: install
==================

0. Quit Logic. If an older "normalled" disk is still open, eject it
   (Finder sidebar, eject button) so only this one is open.
1. Open Terminal (press Cmd+Space, type Terminal, press Return).
2. Paste this line and press Return:

   bash "$(ls -td /Volumes/normalled*/ | head -1)install.sh"

3. Open Logic. Make a Software Instrument track, then in its
   instrument slot: AU Instruments > Rumpus Room Records > Normalled


Using it
--------
Normalled is a polyphonic modular voice: a macro oscillator, a meta
modulator, a modal resonator, a resonant filter, an envelope and VCA,
and a granular texture processor, already patched together six ways.

ROUTE (top left) picks the patch: 1 subtractive, 2 lp gate, 3 struck,
4 strummed, 5 cross-mod, 6 deep. The rail under the header and the
lamps on each module show which modules the sound runs through.

Each module's readout names its model; turn the small knob beside it to
change the model (or click it: click steps on, Shift-click back).

Knobs, trimmers and faders: drag (Shift for fine), scroll, double-click
for the default. The patch readout shows the value as you turn.

Keys: click. A key with one lamp switches; a key with a row of lamps
steps through the settings above it.

PATCH: turn the big knob (or scroll over it) to step through the
patches. BROWSE opens the library: banks on the left, the patches in the
middle (click to choose, double-click or LOAD to play it, PANEL to go
back), NEW FROM ROUTE starts a fresh patch on any route. SAVE keeps the
sound as one of yours, COMPARE plays the patch as stored against your
edits, INIT starts from scratch, RANDOM rolls a new sound, UNDO and REDO
step through your edits.

GENERATE: a random sequencer. Press RUN and hold a key (or a chord):
it plays notes in the scale from the lowest key you hold. HOLD keeps it
playing after you let go. RATE, SPREAD (how far it wanders), BIAS (how
often it plays) and REPEAT (from always new to a loop).

MOTION: an LFO for one target (the readout), synced to Logic's tempo
with SYNC. WIRED IN: how much velocity, the mod wheel, pressure and
drift move the sound.

MACROS: BLOOM, SPACE, GRIT and DRIFT turn several things at once.

Right-click the panel for the window size.

Your patches are kept in:
  ~/Library/Audio/Presets/Rumpus Room Records/Normalled

// Normalled: the real processor, run the way a host runs it. Every factory patch sounds and stays in
// range; state saves and restores; undo, redo and compare do what they say; odd block sizes and
// sample rates work.     plugin_selftest     (exit code 0 when everything passes)
#include "PluginProcessor.h"

#include <cstdio>

namespace {

int failures = 0;
void check(bool ok, const juce::String& what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL: %s\n", what.toRawUTF8());
    }
}

struct Level { double peak = 0, rms = 0; long bad = 0; };

Level play(NormalledProcessor& p, double sr, int block, double seconds, std::initializer_list<int> notes = {48, 55, 60}) {
    juce::AudioBuffer<float> buf(2, block);
    Level r;
    double sum = 0;
    long n = 0;
    const int blocks = int(seconds * sr / block);
    for (int b = 0; b < blocks; ++b) {
        buf.clear();
        juce::MidiBuffer m;
        if (b == 0) for (int note : notes) m.addEvent(juce::MidiMessage::noteOn(1, note, 0.85f), 3);
        if (b == blocks * 2 / 3) for (int note : notes) m.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        p.processBlock(buf, m);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i) {
                const float v = buf.getSample(c, i);
                if (!std::isfinite(v)) ++r.bad;
                r.peak = std::max(r.peak, double(std::abs(v)));
                sum += double(v) * v;
                ++n;
            }
    }
    r.rms = std::sqrt(sum / double(std::max(1L, n)));
    return r;
}

}  // namespace

int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    {
        NormalledProcessor p;
        p.setRateAndBufferSizeDetails(48000, 512);
        p.prepareToPlay(48000, 512);
        check(p.getNumPrograms() > 20, "the factory patches are there");

        // Every factory patch: sound, no blow-ups, no clipping.
        for (int i = 0; i < npre::kNumFactory; ++i) {
            p.loadPatch(i);
            p.prepareToPlay(48000, 512);           // a fresh start for each
            const auto r = play(p, 48000, 512, 3.0);
            std::printf("%-24s %-11s peak %.3f rms %.4f\n", npre::kFactory[i].name, npre::kFactory[i].category, r.peak, r.rms);
            check(r.bad == 0, juce::String(npre::kFactory[i].name) + ": non-finite samples");
            check(r.rms > 0.004, juce::String(npre::kFactory[i].name) + ": too quiet");
            check(r.peak <= 1.0, juce::String(npre::kFactory[i].name) + ": over full scale");
            check(!p.edited(), juce::String(npre::kFactory[i].name) + ": shows as edited straight after loading");
        }

        // Undo and redo.
        p.loadPatch(0);
        const float before = p.value(nm::kFCutoff);
        p.beginEdit("cutoff");
        p.setValue(nm::kFCutoff, 0.123f);
        p.endEdit();
        check(p.edited(), "an edit shows as edited");
        check(p.undo() && std::abs(p.value(nm::kFCutoff) - before) < 1e-4f, "undo puts the cutoff back");
        check(p.redo() && std::abs(p.value(nm::kFCutoff) - 0.123f) < 1e-3f, "redo makes the edit again");

        // Compare: the stored patch, then the edits back.
        p.setCompare(true);
        check(std::abs(p.value(nm::kFCutoff) - before) < 1e-4f, "compare plays the patch as stored");
        p.setCompare(false);
        check(std::abs(p.value(nm::kFCutoff) - 0.123f) < 1e-3f, "compare off brings the edits back");

        // State: save, change everything, restore.
        juce::MemoryBlock state;
        p.getStateInformation(state);
        const auto saved = p.currentSetting();
        const auto name = p.patchName();
        p.randomise();
        p.setStateInformation(state.getData(), int(state.getSize()));
        check(p.currentSetting() == saved, "the session restores every setting");
        check(p.patchName() == name, "the session restores the patch name");
        check(p.edited(), "the session remembers the patch was edited");

        // Random and init make sound too.
        p.randomise();
        p.prepareToPlay(48000, 512);
        const auto rr = play(p, 48000, 512, 2.0);
        check(rr.bad == 0 && rr.peak <= 1.0, "a random patch stays in range");
        p.loadInit();
        p.prepareToPlay(48000, 512);
        check(play(p, 48000, 512, 2.0).rms > 0.004, "init sounds");
        for (int r = 0; r < 6; ++r) {
            p.newFromRoute(r);
            p.prepareToPlay(48000, 512);
            check(play(p, 48000, 512, 2.0).rms > 0.004, juce::String("new from route ") + nm::kRouteNames[r] + " sounds");
        }
    }
    // Hosts' sample rates and block sizes.
    for (double sr : {44100.0, 48000.0, 96000.0}) {
        for (int bs : {32, 64, 333, 1156, 4096}) {
            NormalledProcessor p;
            p.setRateAndBufferSizeDetails(sr, bs);
            p.prepareToPlay(sr, bs);
            p.loadPatch(0);
            const auto r = play(p, sr, bs, 1.5);
            check(r.bad == 0 && r.rms > 0.004, juce::String::formatted("%.0f Hz, blocks of %d: rms %.4f", sr, bs, r.rms));
        }
    }
    // Every parameter is the host's to set, at both ends of its range.
    {
        NormalledProcessor p;
        p.prepareToPlay(48000, 256);
        for (int e = 0; e < 2; ++e) {
            for (int i = 0; i < nm::kNumParams; ++i) {
                if (i == nm::kVVolume) continue;
                p.param(i)->setValueNotifyingHost(e == 0 ? 0.0f : 1.0f);
            }
            const auto r = play(p, 48000, 256, 1.0);
            check(r.bad == 0, juce::String("every control at ") + (e ? "maximum" : "minimum") + ": non-finite samples");
        }
    }
    std::printf(failures ? "%d FAILED\n" : "all plugin tests passed\n", failures);
    return failures ? 1 : 0;
}

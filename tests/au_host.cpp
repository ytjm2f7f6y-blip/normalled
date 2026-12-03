// Normalled: loads the installed Audio Unit the way Logic does (through Core Audio, not as C++),
// plays notes through it and checks that sound comes out: as loaded, with the transport running,
// at Logic's block sizes, and after the host moves a parameter. Mac only; run after installing:
//   au_host            (exits 1 if anything is silent that should not be)
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdio>

namespace {

int fails = 0;
void check(bool ok, const juce::String& what) {
    std::printf("%s %s\n", ok ? "ok:  " : "FAIL:", what.toRawUTF8());
    if (!ok) ++fails;
}

struct Head final : juce::AudioPlayHead {
    bool playing = false;
    double ppq = 0.0, bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(bpm);
        p.setPpqPosition(ppq);
        p.setIsPlaying(playing);
        p.setTimeSignature(juce::AudioPlayHead::TimeSignature{});
        return p;
    }
};

struct Result { double peak = 0.0, rms = 0.0; };

Result play(juce::AudioPluginInstance& p, Head& head, double sr, int block, double seconds) {
    const int outs = p.getTotalNumOutputChannels();
    juce::AudioBuffer<float> buf(std::max(1, outs), block);
    Result r;
    double sum = 0.0;
    long n = 0;
    const int blocks = int(seconds * sr / block);
    for (int b = 0; b < blocks; ++b) {
        buf.clear();
        juce::MidiBuffer m;
        if (b == 0) for (int note : {48, 55, 60}) m.addEvent(juce::MidiMessage::noteOn(1, note, 0.9f), 5);
        if (b == blocks / 2) for (int note : {48, 55, 60}) m.addEvent(juce::MidiMessage::noteOff(1, note), 0);
        p.processBlock(buf, m);
        if (head.playing) head.ppq += double(block) / sr * head.bpm / 60.0;
        for (int c = 0; c < outs; ++c)
            for (int i = 0; i < block; ++i) {
                const double v = buf.getSample(c, i);
                r.peak = std::max(r.peak, std::abs(v));
                sum += v * v;
                ++n;
            }
    }
    r.rms = std::sqrt(sum / double(std::max(1L, n)));
    return r;
}

}  // namespace

int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioUnitPluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile(found, "AudioUnit:Synths/aumu,Nrmd,SamP");
    if (found.isEmpty())
        for (const auto& id : format.searchPathsForPlugins({}, false, false))
            if (id.contains("Nrmd")) format.findAllTypesForFile(found, id);
    check(!found.isEmpty(), "the system finds it (aumu Nrmd SamP)");
    if (found.isEmpty()) return 1;
    const double sr = 48000.0;
    juce::String error;
    std::unique_ptr<juce::AudioPluginInstance> p(format.createInstanceFromDescription(*found[0], sr, 512, error));
    check(p != nullptr, "it loads as an Audio Unit" + (error.isEmpty() ? juce::String() : ": " + error));
    if (!p) return 1;
    Head head;
    p->setPlayHead(&head);
    std::printf("      %d parameters, %d factory patches\n", p->getParameters().size(), p->getNumPrograms());

    p->prepareToPlay(sr, 512);
    const Result a = play(*p, head, sr, 512, 2.0);
    std::printf("      as loaded: peak %.3f, rms %.4f\n", a.peak, a.rms);
    check(a.peak > 0.02, "a chord sounds");

    head.playing = true;
    const Result b = play(*p, head, sr, 512, 2.0);
    check(b.peak > 0.02, juce::String::formatted("with the transport running (peak %.3f)", b.peak));
    head.playing = false;

    for (int bs : {64, 1156, 4096}) {
        p->releaseResources();
        p->prepareToPlay(sr, bs);
        const Result r = play(*p, head, sr, bs, 2.0);
        check(r.peak > 0.02, juce::String::formatted("blocks of %d samples (peak %.3f)", bs, r.peak));
    }
    for (double rate : {44100.0, 96000.0}) {
        p->releaseResources();
        p->setRateAndBufferSizeDetails(rate, 512);
        p->prepareToPlay(rate, 512);
        const Result r = play(*p, head, rate, 512, 2.0);
        check(r.peak > 0.02, juce::String::formatted("at %.0f Hz (peak %.3f)", rate, r.peak));
    }

    // The host changes the patch and moves the volume: both reach the sound.
    p->releaseResources();
    p->prepareToPlay(sr, 512);
    if (p->getNumPrograms() > 1) {
        p->setCurrentProgram(p->getNumPrograms() - 1);
        const Result r = play(*p, head, sr, 512, 2.0);
        check(r.peak > 0.02, "after the host picks the last factory patch (" + p->getProgramName(p->getCurrentProgram()) + ")");
    }
    juce::AudioProcessorParameter* volume = nullptr;
    for (auto* q : p->getParameters())
        if (q->getName(40) == "Volume") volume = q;
    check(volume != nullptr, "the host sees the volume");
    if (volume) {
        volume->setValueNotifyingHost(0.9f);
        const Result loud = play(*p, head, sr, 512, 1.5);
        volume->setValueNotifyingHost(0.2f);
        const Result soft = play(*p, head, sr, 512, 1.5);
        std::printf("      volume 0.9: rms %.4f; 0.2: rms %.4f\n", loud.rms, soft.rms);
        check(soft.rms < loud.rms * 0.5, "the host's volume change reaches the sound");
    }
    p->releaseResources();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}

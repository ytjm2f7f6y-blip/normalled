// Normalled: renders the window to PNG files after playing through the plugin, for checking it
// without a host:  ui_snapshot [folder] [scale]
#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace {

void play(NormalledProcessor& proc, int blocks) {
    juce::AudioBuffer<float> io(2, 1024);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        if (b == 0) for (int n : {48, 55, 60, 64}) midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.9f), 0);
        proc.processBlock(io, midi);
    }
}

int named(const char* n) {
    for (int i = 0; i < npre::kNumFactory; ++i)
        if (juce::String(npre::kFactory[i].name) == n) return i;
    return 0;
}

void shot(const juce::String& dir, const char* file, int patch, float scale, bool library = false) {
    NormalledProcessor proc;
    proc.setRateAndBufferSizeDetails(48000, 1024);
    proc.prepareToPlay(48000, 1024);
    proc.loadPatch(patch);
    proc.uiScale = scale;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto* ne = dynamic_cast<NormalledEditor*>(ed.get());
    play(proc, 120);
    if (library) ne->openLibrary(true);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
    juce::File f(dir + "/" + file);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}

}  // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String dir = argc > 1 ? argv[1] : ".";
    const float k = argc > 2 ? juce::jlimit(0.5f, 2.0f, juce::String(argv[2]).getFloatValue()) : 1.0f;
    shot(dir, "ui_slow_tide_garden.png", named("slow tide garden"), k);
    shot(dir, "ui_mechanical_choir.png", named("mechanical choir"), k);
    shot(dir, "ui_round_bottom.png", named("round bottom"), k);
    shot(dir, "ui_library.png", named("frozen breath"), k, true);
    shot(dir, "ui_75.png", named("warm static"), 0.75f * k);
    return 0;
}

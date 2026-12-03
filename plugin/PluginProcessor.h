// Normalled: the Audio Unit. Parameters straight from the engine's table, MIDI into the engine,
// patches (factory and your own), compare, undo and redo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "nm_engine.h"
#include "nm_params.h"
#include "Presets.h"

#include <array>
#include <atomic>
#include <vector>

#ifndef JucePlugin_Name
 #define JucePlugin_Name "Normalled"
#endif
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.0.0"
#endif

class NormalledProcessor final : public juce::AudioProcessor {
public:
    NormalledProcessor();
    ~NormalledProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return npre::kNumFactory; }
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- parameters (message thread)
    juce::RangedAudioParameter* param(int index) const { return params_[size_t(index)]; }
    juce::RangedAudioParameter* param(const juce::String& id) const;
    float value(int index) const;                         // in the engine's units
    void setValue(int index, float v);                    // in the engine's units, the host told
    using Setting = std::vector<float>;
    Setting currentSetting() const;
    void applySetting(const Setting& s);

    // ---- patches
    struct Patch { juce::String name, category; bool factory = true; juce::File file; int route = 0; bool generate = false; };
    const std::vector<Patch>& patches() const { return patches_; }
    void rescanPatches();
    void loadPatch(int index);
    void stepPatch(int delta);
    int patchIndex() const { return patchIndex_; }
    juce::String patchName() const { return patchName_; }
    juce::String patchCategory() const { return patchCategory_; }
    bool edited() const;
    void loadInit();
    void newFromRoute(int route);
    void randomise();
    juce::String savePatch(const juce::String& name, const juce::String& category);    // "" when it worked, else why not
    bool deletePatch(int index);
    static juce::File patchFolder();

    // ---- compare: the patch as stored, against your edits
    bool comparing() const { return comparing_; }
    void setCompare(bool on);

    // ---- undo and redo: the sound before and after each edit made on the panel
    void beginEdit(const juce::String& what);
    void endEdit();
    bool undo();
    bool redo();
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }

    // ---- the window
    float uiScale = 1.0f;
    nm::EngineView& view() { return engine_.view(); }
    double sampleRate() const { return sampleRate_; }
    nm::Engine& engine() { return engine_; }                // for tests

private:
    struct Snapshot { Setting values, stored; juce::String name, category; int index = -1; };
    Snapshot snapshot() const { return {currentSetting(), stored_, patchName_, patchCategory_, patchIndex_}; }
    void restore(const Snapshot& s);
    void pushUndo(const juce::String& what, Snapshot before);
    Setting parseValues(const char* text, const Setting& base) const;
    void loadSetting(const Setting& s, const juce::String& name, const juce::String& category, int index, const juce::String& what);

    nm::Engine engine_;
    std::array<juce::RangedAudioParameter*, nm::kNumParams> params_{};
    std::array<std::atomic<float>*, nm::kNumParams> raw_{};
    std::array<float, nm::kNumParams> values_{};

    std::vector<Patch> patches_;
    int patchIndex_ = -1;
    juce::String patchName_ = "init", patchCategory_ = "";
    Setting stored_;                       // the patch as loaded or saved: what "edited" compares against
    bool comparing_ = false;
    Setting compareStash_;
    struct UndoStep { juce::String what; Snapshot before, after; };
    std::vector<UndoStep> undo_, redo_;
    Snapshot pending_;
    juce::String pendingWhat_;
    bool editing_ = false;

    double sampleRate_ = 48000.0;
    std::vector<float> l_, r_;
    juce::Random rng_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NormalledProcessor)
};

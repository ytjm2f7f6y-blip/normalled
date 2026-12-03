// Normalled: the window. The rendered panel, with the rendered knobs, keys and faders drawn on it
// at their settings, its lamps lit from the lit render, and the readouts written in amber.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Layout.h"
#include "PluginProcessor.h"

class NormalledEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit NormalledEditor(NormalledProcessor&);
    ~NormalledEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override;

    // For tests and snapshots.
    void openLibrary(bool open);
    bool libraryOpen() const { return libOpen_; }

private:
    void timerCallback() override;

    struct Strip { juce::Image img; int frames = 0, fw = 0; };
    static Strip loadStrip(const void* data, int size);
    juce::Image frame(const Strip& s, int index) const;
    juce::Image frameFor(const Strip& s, float v) const;

    // What the panel shows (all in points).
    float norm(int param) const;                        // a parameter, 0..1
    int paramIndex(const char* id) const;
    bool lampLit(int lamp, float& brightness) const;
    bool keyDown(const nml::Control& c, int index, bool lib) const;
    juce::Rectangle<float> controlBounds(const nml::Control& c) const;
    int hitControl(juce::Point<float> p, bool lib) const;
    juce::Point<float> toPanel(juce::Point<float> p) const { return p / scale_; }
    juce::Point<float> toLibrary(juce::Point<float> p) const { return toPanel(p) - libOrigin(); }
    juce::Point<float> libOrigin() const { return {(nml::kW - nml::kLibW) / 2.0f, (nml::kH - nml::kLibH) / 2.0f}; }

    void drawLamps(juce::Graphics&, const nml::Lamp* lamps, int n, const juce::Image& lit, bool lib);
    void drawControls(juce::Graphics&, const nml::Control* ctl, int n, bool lib);
    void drawDisplays(juce::Graphics&);
    void drawLibrary(juce::Graphics&);
    void drawText(juce::Graphics&, const juce::String& s, juce::Rectangle<float> r, float size, juce::Justification j,
                  juce::Colour c, bool glow, float tracking = 0.05f);

    // Acting on the panel.
    void press(const nml::Control& c, int index, bool lib, const juce::ModifierKeys& mods);
    void action(const juce::String& name, const juce::ModifierKeys& mods);
    void nudge(int index, float delta, bool fine);
    void showTag(int param);
    void savePrompt();
    void sizeMenu();
    std::vector<int> libraryRows() const;

    NormalledProcessor& proc_;
    juce::Image bare_, lit_, libBare_, libLit_, keyUp_, keyDown_, faderCap_;
    Strip knobMd_, knobXs_, trim_, enc32_, enc50_;
    juce::Typeface::Ptr dispFont_, labelFont_;
    float scale_ = 1.0f;

    std::vector<int> ctlParam_, libCtlParam_;           // each control's parameter index (-1: an action)
    // What lights each lamp, worked out once.
    enum class LampKind { None, Route, Power, Chain, GenClock, Motion, Meter, Switch, Option, Browse, Compare, Held };
    struct LampRole { LampKind kind = LampKind::None; int a = 0, b = 0; };
    std::vector<LampRole> lampRole_;
    int lampIndex(const char* id) const;

    // Interaction
    int drag_ = -1;
    bool dragLib_ = false, dragged_ = false;
    float dragValue_ = 0.0f, encAccum_ = 0.0f;
    juce::Point<float> dragFrom_;
    int held_ = -1;                                     // a key held down
    bool heldLib_ = false;
    juce::String tag_;
    double tagUntil_ = 0.0;
    bool libOpen_ = false;
    int libBank_ = 7, libSel_ = 0, libTop_ = 0;
    double lastWheel_ = 0.0;

    // Animation: what was last painted, so only what changed is repainted.
    float meter_[2] = {-100.0f, -100.0f};       // dB, as the meter shows it
    int genStep_ = -1;
    std::vector<float> lastNorm_;
    std::vector<char> lastLamp_;
    juce::String lastDisplays_;
    float lastMotion_ = 0.0f;
    bool lastClock_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NormalledEditor)
};

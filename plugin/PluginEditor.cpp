#include "PluginEditor.h"

#include "BinaryData.h"

using nml::Ctl;

namespace {

// Text in this file is UTF-8 (the middle dots): JUCE wants to be told.
juce::String U(const char* s) { return juce::String::fromUTF8(s); }

const juce::Colour kAmber(0xfff4a83a), kAmberDim(0xff7a5422), kAmberSub(0xffb47c30), kHint(0xffea8a5e);
const char* const kHints[6] = {"pads · basses · leads", "plucky · woody · west coast", "mallets · bells · plucks",
                               "strings · harps · drones", "ring mod · folds · vocoder", "everything · evolving"};
const char* const kModules[6] = {"source", "cross", "resonator", "filter", "amp", "texture"};
const char* const kBanks[8] = {"generative", "ambient", "complex", "plucked", "pads", "bass", "user", "all"};
constexpr float kPx = 2.0f;           // the renders' pixels per point

// The meter's segments: the level (dB) each one lights at, spread to match the printed scale.
float segmentDb(int s) {
    const float pos = float(s);
    if (pos <= 13.0f / 3.0f) return -24.0f + 12.0f * pos / (13.0f / 3.0f);
    if (pos <= 26.0f / 3.0f) return -12.0f + 6.0f * (pos - 13.0f / 3.0f) / (13.0f / 3.0f);
    return -6.0f + 6.0f * (pos - 26.0f / 3.0f) / (13.0f / 3.0f);
}

bool inChain(int module, int route) {
    const auto rb = nm::routeBlocks(route);
    switch (module) {
        case 0: return rb.source;
        case 1: return rb.cross;
        case 2: return rb.resonator;
        case 3: return rb.filter;
        default: return true;           // the amp and the texture are always in the chain
    }
}

}  // namespace

// ---------------------------------------------------------------------------------------------
NormalledEditor::Strip NormalledEditor::loadStrip(const void* data, int size) {
    Strip s;
    s.img = juce::ImageCache::getFromMemory(data, size);
    s.fw = s.img.getWidth();
    s.frames = s.fw > 0 ? s.img.getHeight() / s.fw : 0;
    return s;
}

NormalledEditor::NormalledEditor(NormalledProcessor& p) : AudioProcessorEditor(p), proc_(p) {
    using namespace BinaryData;
    bare_ = juce::ImageCache::getFromMemory(panel_bare_jpg, panel_bare_jpgSize);
    lit_ = juce::ImageCache::getFromMemory(panel_lit_jpg, panel_lit_jpgSize);
    libBare_ = juce::ImageCache::getFromMemory(library_bare_jpg, library_bare_jpgSize);
    libLit_ = juce::ImageCache::getFromMemory(library_lit_jpg, library_lit_jpgSize);
    keyUp_ = juce::ImageCache::getFromMemory(key_up_png, key_up_pngSize);
    keyDown_ = juce::ImageCache::getFromMemory(key_down_png, key_down_pngSize);
    faderCap_ = juce::ImageCache::getFromMemory(fader_cap_png, fader_cap_pngSize);
    knobMd_ = loadStrip(knob_md_png, knob_md_pngSize);
    knobXs_ = loadStrip(knob_xs_png, knob_xs_pngSize);
    trim_ = loadStrip(trim_png, trim_pngSize);
    enc32_ = loadStrip(enc32_png, enc32_pngSize);
    enc50_ = loadStrip(enc50_png, enc50_pngSize);
    dispFont_ = juce::Typeface::createSystemTypefaceFor(BarlowCondensedSemiBold_ttf, BarlowCondensedSemiBold_ttfSize);
    labelFont_ = juce::Typeface::createSystemTypefaceFor(BarlowSemiBold_ttf, BarlowSemiBold_ttfSize);

    for (const auto& c : nml::kControls) ctlParam_.push_back(c.param ? paramIndex(c.param) : -1);
    for (const auto& c : nml::kLibControls) libCtlParam_.push_back(c.param ? paramIndex(c.param) : -1);
    lastNorm_.assign(std::size(nml::kControls), -1.0f);
    for (const auto& l : nml::kLamps) {
        const juce::String id = l.id;
        LampRole r;
        if (id.startsWith("route_")) r = {LampKind::Route, id.getTrailingIntValue(), 0};
        else if (id == "power") r = {LampKind::Power, 0, 0};
        else if (id == "gen_clock") r = {LampKind::GenClock, 0, 0};
        else if (id == "motion_lfo") r = {LampKind::Motion, 0, 0};
        else if (id.startsWith("meter_")) r = {LampKind::Meter, id.substring(6, 7).getIntValue(), id.getTrailingIntValue()};
        else
            for (int m = 0; m < 6; ++m)
                if (id == juce::String("rail_") + kModules[m] || id == juce::String("mod_") + kModules[m]) r = {LampKind::Chain, m, 0};
        lampRole_.push_back(r);
    }
    for (size_t i = 0; i < std::size(nml::kControls); ++i) {         // the keys' lamps
        const auto& c = nml::kControls[i];
        for (int k = 0; k < c.lamps; ++k) {
            auto& r = lampRole_[size_t(c.lamp0 + k)];
            const int p = ctlParam_[i];
            if (p >= 0) r = c.lamps > 1 ? LampRole{LampKind::Option, p, k} : LampRole{LampKind::Switch, p, 0};
            else if (juce::String(c.action) == "browse") r = {LampKind::Browse, 0, 0};
            else if (juce::String(c.action) == "compare") r = {LampKind::Compare, 0, 0};
            else r = {LampKind::Held, int(i), 0};
        }
    }
    lastLamp_.assign(std::size(nml::kLamps), 2);

    const float startScale = proc_.uiScale;          // (setting the limits resizes the window, and with it uiScale)
    setResizable(true, true);
    setResizeLimits(int(nml::kW * 0.6f), int(nml::kH * 0.6f), int(nml::kW * 2.0f), int(nml::kH * 2.0f));
    getConstrainer()->setFixedAspectRatio(double(nml::kW) / double(nml::kH));
    setSize(juce::roundToInt(nml::kW * startScale), juce::roundToInt(nml::kH * startScale));
    startTimerHz(30);
}

NormalledEditor::~NormalledEditor() { stopTimer(); }

void NormalledEditor::resized() {
    scale_ = float(getWidth()) / nml::kW;
    proc_.uiScale = scale_;
}

int NormalledEditor::paramIndex(const char* id) const {
    for (int i = 0; i < nm::kNumParams; ++i)
        if (juce::String(id) == nm::kParams[i].id) return i;
    jassertfalse;
    return -1;
}

int NormalledEditor::lampIndex(const char* id) const {
    for (int i = 0; i < int(std::size(nml::kLamps)); ++i)
        if (juce::String(id) == nml::kLamps[i].id) return i;
    return -1;
}

float NormalledEditor::norm(int param) const { return param >= 0 ? proc_.param(param)->getValue() : 0.0f; }

juce::Image NormalledEditor::frame(const Strip& s, int index) const {
    if (s.frames <= 0) return {};
    index = juce::jlimit(0, s.frames - 1, index);
    return s.img.getClippedImage({0, index * s.fw, s.fw, s.fw});
}

juce::Image NormalledEditor::frameFor(const Strip& s, float v) const {
    return frame(s, juce::roundToInt(juce::jlimit(0.0f, 1.0f, v) * float(s.frames - 1)));
}

// ---------------------------------------------------------------------------------------------
// What is lit
bool NormalledEditor::lampLit(int lamp, float& b) const {
    b = 1.0f;
    const auto& r = lampRole_[size_t(lamp)];
    auto& v = const_cast<NormalledProcessor&>(proc_).view();
    switch (r.kind) {
        case LampKind::Route: return r.a == juce::roundToInt(proc_.value(nm::kRoute));
        case LampKind::Power: return true;
        case LampKind::Chain: return inChain(r.a, juce::roundToInt(proc_.value(nm::kRoute)));
        case LampKind::GenClock: return proc_.value(nm::kGRun) > 0.5f && v.genClock.load();
        case LampKind::Motion: {
            const float m = juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * v.motion.load());
            b = 0.15f + 0.85f * m * m;
            return true;
        }
        case LampKind::Meter: return meter_[r.a] >= segmentDb(r.b) - 0.01f;
        case LampKind::Switch: return proc_.value(r.a) > 0.5f;
        case LampKind::Option: return juce::roundToInt(proc_.value(r.a)) == r.b;
        case LampKind::Browse: return libOpen_;
        case LampKind::Compare: return proc_.comparing();
        case LampKind::Held: return held_ == r.a && !heldLib_;
        case LampKind::None: break;
    }
    return false;
}

bool NormalledEditor::keyDown(const nml::Control& c, int index, bool lib) const {
    if (held_ == index && heldLib_ == lib) return true;
    const int p = lib ? -1 : ctlParam_[size_t(index)];
    if (p >= 0 && c.lamps <= 1) return proc_.value(p) > 0.5f;           // a switch stays down while it is on
    if (!lib && c.action && juce::String(c.action) == "compare") return proc_.comparing();
    if (lib && c.action && juce::String(c.action).startsWith("bank_"))
        return juce::String(c.action).fromFirstOccurrenceOf("bank_", false, false) == kBanks[libBank_];
    return false;
}

// ---------------------------------------------------------------------------------------------
// Painting
void NormalledEditor::paint(juce::Graphics& g) {
    g.addTransform(juce::AffineTransform::scale(scale_));
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(bare_, {0.0f, 0.0f, nml::kW, nml::kH});
    // The rail: the segments the route's signal runs along.
    {
        const int route = juce::roundToInt(proc_.value(nm::kRoute));
        int first = -1, last = -1;
        for (int m = 0; m < 6; ++m)
            if (inChain(m, route)) { if (first < 0) first = m; last = m; }
        for (int s = 0; s < 5; ++s) {
            if (s < first || s >= last) continue;
            const juce::Rectangle<float> r(nml::kRailSeg[s][0], nml::kRailY - 2.5f, nml::kRailSeg[s][1] - nml::kRailSeg[s][0], 5.0f);
            g.drawImage(lit_.getClippedImage((r * kPx).toNearestInt()), r);
        }
    }
    g.setOpacity(1.0f);
    drawLamps(g, nml::kLamps, int(std::size(nml::kLamps)), lit_, false);
    drawDisplays(g);
    drawControls(g, nml::kControls, int(std::size(nml::kControls)), false);
    if (libOpen_) drawLibrary(g);
}

void NormalledEditor::drawLamps(juce::Graphics& g, const nml::Lamp* lamps, int n, const juce::Image& lit, bool lib) {
    for (int i = 0; i < n; ++i) {
        float b = 1.0f;
        bool on = false;
        if (!lib) {
            on = lampLit(i, b);
        } else {
            // the library's key lamps: the bank shown, and a key while it is held
            const juce::String id = lamps[i].id;
            for (size_t k = 0; k < std::size(nml::kLibControls); ++k) {
                const auto& c = nml::kLibControls[k];
                if (c.lamps > 0 && i == c.lamp0) on = keyDown(c, int(k), true);
            }
        }
        if (!on) continue;
        const auto& l = lamps[i];
        const juce::Rectangle<float> r(l.x - l.rx - 2.5f, l.y - l.ry - 2.5f, 2 * l.rx + 5.0f, 2 * l.ry + 5.0f);
        g.setColour(juce::Colours::white.withAlpha(b));
        g.drawImage(lit.getClippedImage((r * kPx).toNearestInt()), r);
        // The glow round a lit lens (the render has none: a camera would see it).
        const juce::String id = l.id;
        const juce::Colour c = id.startsWith("meter_") ? (id.getTrailingIntValue() >= 12 ? juce::Colour(0xfff5cc45) : juce::Colour(0xff7fdc5a))
                                                       : juce::Colour(0xffff4628);
        const float gr = std::max(l.rx, l.ry) * (l.round ? 3.2f : 1.6f);
        juce::ColourGradient glow(c.withAlpha(0.33f * b), l.x, l.y, c.withAlpha(0.0f), l.x + gr, l.y, true);
        g.setGradientFill(glow);
        g.fillEllipse(l.x - gr, l.y - gr, 2 * gr, 2 * gr);
        g.setOpacity(1.0f);
    }
}

void NormalledEditor::drawControls(juce::Graphics& g, const nml::Control* ctl, int n, bool lib) {
    g.setOpacity(1.0f);         // (a colour's alpha set earlier would fade the images)
    for (int i = 0; i < n; ++i) {
        const auto& c = ctl[i];
        const int p = lib ? -1 : ctlParam_[size_t(i)];
        juce::Image img;
        float box = 0.0f, cy = c.y;
        switch (c.type) {
            case Ctl::Knob:
                img = frameFor(c.size == 0 ? knobMd_ : knobXs_, norm(p));
                box = 2 * nml::kKnobR[c.size] + 2 * nml::kSpriteMargin;
                break;
            case Ctl::Trim:
                img = frameFor(trim_, norm(p));
                box = 2 * nml::kTrimR + 2 * nml::kSpriteMargin;
                break;
            case Ctl::Encoder:
                if (c.size == 1) {               // endless: it turns a notch per patch
                    const int step = lib ? libSel_ : std::max(0, proc_.patchIndex());
                    img = frame(enc50_, (step * 4) % std::max(1, enc50_.frames));
                } else {
                    img = frameFor(enc32_, norm(p));
                }
                box = 2 * nml::kEncR[c.size] + 2 * nml::kSpriteMargin;
                break;
            case Ctl::Key: {
                img = keyDown(c, i, lib) ? keyDown_ : keyUp_;
                const juce::Rectangle<float> r(c.x - nml::kKeyW / 2 - nml::kSpriteMargin, c.y - nml::kKeyH / 2 - nml::kSpriteMargin,
                                               nml::kKeyW + 2 * nml::kSpriteMargin, nml::kKeyH + 2 * nml::kSpriteMargin);
                g.drawImage(img, r);
                continue;
            }
            case Ctl::Fader: {
                cy = c.y1 + (c.y0 - c.y1) * norm(p);
                const juce::Rectangle<float> r(c.x - nml::kFaderCapW / 2 - nml::kSpriteMargin, cy - nml::kFaderCapH / 2 - nml::kSpriteMargin,
                                               nml::kFaderCapW + 2 * nml::kSpriteMargin, nml::kFaderCapH + 2 * nml::kSpriteMargin);
                g.drawImage(faderCap_, r);
                continue;
            }
        }
        if (img.isValid()) g.drawImage(img, {c.x - box / 2, cy - box / 2, box, box});
    }
}

void NormalledEditor::drawText(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, float size, juce::Justification j,
                               juce::Colour c, bool glow, float tracking) {
    juce::Font f(juce::FontOptions(dispFont_).withHeight(size));
    f.setExtraKerningFactor(tracking);
    g.setFont(f);
    if (glow) {          // a soft halo, as a vacuum-fluorescent readout has
        g.setColour(c.withAlpha(0.10f));
        for (int k = 0; k < 8; ++k) {
            const float a = juce::MathConstants<float>::twoPi * float(k) / 8.0f;
            g.drawText(s, r.translated(1.3f * std::cos(a), 1.3f * std::sin(a)), j, false);
        }
    }
    g.setColour(c);
    g.drawText(s, r, j, false);
}

void NormalledEditor::drawDisplays(juce::Graphics& g) {
    const int route = juce::roundToInt(proc_.value(nm::kRoute));
    auto rect = [](const nml::Display& d, float inset = 4.0f) { return juce::Rectangle<float>(d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0).reduced(inset); };
    auto choice = [this](int p) { return proc_.param(p)->getCurrentValueAsText().toUpperCase(); };
    for (const auto& d : nml::kDisplays) {
        const juce::String id = d.id;
        auto r = rect(d);
        if (id.startsWith("disp_") && id != "disp_patch" && id != "disp_notes" && id != "disp_scale" && id != "disp_target") {
            const juce::String mod = id.substring(5);
            int m = 0;
            while (m < 6 && mod != kModules[m]) ++m;
            const bool on = inChain(m, route);
            juce::String model, status = on ? "IN CHAIN" : "BYPASSED";
            switch (m) {
                case 0: model = choice(nm::kSrcModel); break;
                case 1: model = choice(nm::kXModel); break;
                case 2: model = choice(nm::kRModel); break;
                case 3: model = choice(nm::kFMode); break;
                case 4: model = route == nm::kLpGate ? "LOW-PASS GATE" : "VCA"; status = "SET BY ROUTE"; break;
                default:
                    model = choice(nm::kTMode);
                    status = proc_.value(nm::kTFreeze) > 0.5f ? "FROZEN" : (proc_.value(nm::kTBlend) < 0.01f ? "DRY" : "ALL VOICES");
                    break;
            }
            drawText(g, model, r.withTrimmedBottom(r.getHeight() * 0.42f).translated(0, 1), 15.5f, juce::Justification::centred, on ? kAmber : kAmberDim, on);
            drawText(g, status, r.withTrimmedTop(r.getHeight() * 0.58f).translated(0, -1), 10.0f, juce::Justification::centred, kAmberSub, false, 0.16f);
        } else if (id == "disp_patch") {
            r = r.reduced(8, 2);
            const float lh = r.getHeight() / 4.6f;
            const int idx = proc_.patchIndex();
            juce::String l1 = idx >= 0 ? juce::String(idx + 1).paddedLeft('0', 3) + U(" · ") + (proc_.patches()[size_t(idx)].factory ? "FACTORY" : "YOURS")
                                       : U("--- · NEW");
            juce::String l3 = proc_.patchCategory().toUpperCase();
            l3 << (l3.isEmpty() ? juce::String() : U(" · ")) << juce::String(nm::kRouteNames[juce::jlimit(0, 5, route)]).toUpperCase();
            if (proc_.edited() && !proc_.comparing()) l3 << U(" · EDITED");
            juce::String l4;
            if (juce::Time::getMillisecondCounterHiRes() < tagUntil_) l4 = tag_;
            else if (proc_.comparing()) l4 = "COMPARING WITH THE STORED PATCH";
            else l4 = juce::String(proc_.view().activeVoices.load()) + " OF " + choice(nm::kVVoices) + U(" VOICES · ") + choice(nm::kVMode);
            drawText(g, l1, r.withHeight(lh).translated(0, 0.3f * lh), 12.0f, juce::Justification::centredLeft, kAmberSub, false, 0.12f);
            drawText(g, proc_.patchName().toUpperCase(), r.withHeight(1.5f * lh).translated(0, 1.2f * lh), 23.0f, juce::Justification::centredLeft, kAmber, true);
            drawText(g, l3, r.withHeight(lh).translated(0, 2.7f * lh), 12.0f, juce::Justification::centredLeft, kAmberSub, false, 0.08f);
            drawText(g, l4, r.withHeight(lh).translated(0, 3.6f * lh), 12.0f, juce::Justification::centredLeft, kAmberSub, false, 0.10f);
        } else if (id == "disp_notes") {
            // The generator's last twelve notes: higher is higher, the newest brightest.
            auto& v = proc_.view();
            const bool running = proc_.value(nm::kGRun) > 0.5f;
            const int step = v.genStep.load();
            int lo = 127, hi = 0;
            for (int k = 0; k < 12; ++k) {
                const int n = v.genNotes[size_t(k)].load();
                if (n > 0) { lo = std::min(lo, n); hi = std::max(hi, n); }
            }
            if (hi < lo) { lo = 48; hi = 72; }
            const float span = float(std::max(12, hi - lo));
            const auto in = r.reduced(6, 4);
            for (int k = 0; k < 12; ++k) {
                const int slot = ((step - 11 + k) % 12 + 12) % 12;
                const int n = v.genNotes[size_t(slot)].load();
                const bool cur = k == 11;
                const float sz = cur ? 8.0f : 6.0f;
                const float x = in.getX() + in.getWidth() * (float(k) + 0.5f) / 12.0f - sz / 2;
                const float y = n > 0 ? in.getBottom() - sz - (in.getHeight() - sz) * float(n - lo) / span : in.getBottom() - sz;
                const juce::Colour col = !running || n <= 0 ? kAmberDim : (cur ? juce::Colour(0xffffd08a) : kAmber);
                if (running && n > 0) {
                    g.setColour(col.withAlpha(0.18f));
                    g.fillRoundedRectangle(x - 1.5f, y - 1.5f, sz + 3, sz + 3, 2.5f);
                }
                g.setColour(col);
                g.fillRoundedRectangle(x, y, sz, sz, 1.0f);
            }
        } else if (id == "disp_scale") {
            drawText(g, choice(nm::kGScale), r, 15.0f, juce::Justification::centred, kAmber, true);
        } else if (id == "disp_target") {
            drawText(g, "TO " + choice(nm::kMTarget), r, 15.0f, juce::Justification::centred, kAmber, true);
        }
    }
    // The route's hint, under the route list.
    juce::Font f(juce::FontOptions(labelFont_).withHeight(9.5f));
    f.setExtraKerningFactor(0.14f);
    g.setFont(f);
    g.setColour(kHint);
    g.drawText(U(kHints[juce::jlimit(0, 5, route)]).toUpperCase(), juce::Rectangle<float>(nml::kHintX, nml::kHintY - 7, 360, 14),
               juce::Justification::centredLeft, false);
}

std::vector<int> NormalledEditor::libraryRows() const {
    std::vector<int> rows;
    const auto& ps = proc_.patches();
    for (int i = 0; i < int(ps.size()); ++i) {
        const auto& p = ps[size_t(i)];
        const bool show = libBank_ == 7 || (libBank_ == 6 && !p.factory) || (libBank_ < 6 && p.category == kBanks[libBank_]);
        if (show) rows.push_back(i);
    }
    return rows;
}

void NormalledEditor::drawLibrary(juce::Graphics& g) {
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillRect(juce::Rectangle<float>(0, 0, nml::kW, nml::kH));
    const auto o = libOrigin();
    juce::Graphics::ScopedSaveState save(g);
    g.addTransform(juce::AffineTransform::translation(o.x, o.y));
    // its shadow on the panel under it
    for (int k = 6; k > 0; --k) {
        g.setColour(juce::Colours::black.withAlpha(0.06f));
        g.fillRoundedRectangle(juce::Rectangle<float>(0, 0, nml::kLibW, nml::kLibH).expanded(float(k) * 2.0f).translated(4, 8), 10.0f);
    }
    g.setOpacity(1.0f);
    g.drawImage(libBare_, {0.0f, 0.0f, nml::kLibW, nml::kLibH});
    drawLamps(g, nml::kLibLamps, int(std::size(nml::kLibLamps)), libLit_, true);

    // The list.
    const auto rows = libraryRows();
    juce::Rectangle<float> r(nml::kListX0, nml::kListY0, nml::kListX1 - nml::kListX0, nml::kListY1 - nml::kListY0);
    r = r.reduced(12, 8);
    drawText(g, U("BANK · ") + juce::String(kBanks[libBank_]).toUpperCase(), r.withHeight(18), 13.0f, juce::Justification::centredLeft, kAmberSub, false, 0.14f);
    drawText(g, juce::String(int(rows.size())) + (rows.size() == 1 ? " PATCH" : " PATCHES"), r.withHeight(18), 13.0f, juce::Justification::centredRight, kAmberSub, false, 0.14f);
    g.setColour(kAmber.withAlpha(0.35f));
    g.fillRect(r.getX(), r.getY() + 22, r.getWidth(), 1.0f);
    const float rowH = 26.0f;
    const auto list = r.withTrimmedTop(28);
    const int visible = int(list.getHeight() / rowH);
    libSel_ = rows.empty() ? 0 : juce::jlimit(0, int(rows.size()) - 1, libSel_);
    if (libSel_ < libTop_) libTop_ = libSel_;
    if (libSel_ >= libTop_ + visible) libTop_ = libSel_ - visible + 1;
    libTop_ = juce::jlimit(0, std::max(0, int(rows.size()) - visible), libTop_);
    for (int k = 0; k < visible && libTop_ + k < int(rows.size()); ++k) {
        const int ri = libTop_ + k;
        const auto& p = proc_.patches()[size_t(rows[size_t(ri)])];
        const auto row = list.withHeight(rowH).translated(0, float(k) * rowH);
        const bool sel = ri == libSel_;
        const bool current = rows[size_t(ri)] == proc_.patchIndex();
        const juce::Colour fg = sel ? juce::Colour(0xff1b1d17) : kAmber;
        if (sel) {
            g.setColour(kAmber.withAlpha(0.92f));
            g.fillRoundedRectangle(row.reduced(0, 1), 2.0f);
        }
        drawText(g, juce::String(rows[size_t(ri)] + 1).paddedLeft('0', 3), row.withWidth(34).withTrimmedLeft(6), 12.5f, juce::Justification::centredLeft, sel ? fg : kAmberSub, false, 0.08f);
        drawText(g, p.name.toUpperCase(), row.withTrimmedLeft(46).withTrimmedRight(130), 17.0f, juce::Justification::centredLeft, fg, !sel);
        if (current) {                       // the patch playing now
            g.setColour(fg);
            g.fillEllipse(row.getX() + 37.0f, row.getCentreY() - 2.5f, 5.0f, 5.0f);
        }
        drawText(g, juce::String(nm::kRouteNames[juce::jlimit(0, 5, p.route)]).toUpperCase(), row.withTrimmedLeft(row.getWidth() - 128).withWidth(90), 12.5f,
                 juce::Justification::centredLeft, sel ? fg : kAmberSub, false, 0.1f);
        drawText(g, p.generate ? "GEN" : "", row.withTrimmedLeft(row.getWidth() - 36), 12.5f, juce::Justification::centredLeft, sel ? fg : kAmberSub, false, 0.1f);
    }
    if (rows.empty())
        drawText(g, libBank_ == 6 ? "NO PATCHES OF YOUR OWN YET: SAVE ONE" : "EMPTY", list.withHeight(rowH * 2), 15.0f, juce::Justification::centred, kAmberDim, false);
    drawControls(g, nml::kLibControls, int(std::size(nml::kLibControls)), true);
}

// ---------------------------------------------------------------------------------------------
// Interaction
juce::Rectangle<float> NormalledEditor::controlBounds(const nml::Control& c) const {
    switch (c.type) {
        case Ctl::Knob: { const float r = nml::kKnobR[c.size] + 4; return {c.x - r, c.y - r, 2 * r, 2 * r}; }
        case Ctl::Trim: { const float r = nml::kTrimR + 3; return {c.x - r, c.y - r, 2 * r, 2 * r}; }
        case Ctl::Encoder: { const float r = nml::kEncR[c.size] + 3; return {c.x - r, c.y - r, 2 * r, 2 * r}; }
        case Ctl::Key: return {c.x - nml::kKeyW / 2 - 3, c.y - nml::kKeyH / 2 - 3, nml::kKeyW + 6, nml::kKeyH + 6};
        case Ctl::Fader: return {c.x - nml::kFaderCapW / 2 - 2, c.y0 - nml::kFaderCapH / 2 - 2, nml::kFaderCapW + 4, c.y1 - c.y0 + nml::kFaderCapH + 4};
    }
    return {};
}

int NormalledEditor::hitControl(juce::Point<float> p, bool lib) const {
    const auto* ctl = lib ? nml::kLibControls : nml::kControls;
    const int n = lib ? int(std::size(nml::kLibControls)) : int(std::size(nml::kControls));
    for (int i = 0; i < n; ++i) {
        const auto b = controlBounds(ctl[i]);
        if (ctl[i].type == Ctl::Knob || ctl[i].type == Ctl::Trim || ctl[i].type == Ctl::Encoder) {
            if (p.getDistanceFrom(b.getCentre()) <= b.getWidth() / 2) return i;
        } else if (b.contains(p)) {
            return i;
        }
    }
    return -1;
}

void NormalledEditor::mouseMove(const juce::MouseEvent& e) {
    const bool lib = libOpen_;
    const auto p = lib ? toLibrary(e.position) : toPanel(e.position);
    setMouseCursor(hitControl(p, lib) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void NormalledEditor::showTag(int param) {
    if (param < 0) return;
    auto* p = proc_.param(param);
    tag_ = (juce::String(nm::kParams[param].name) + "  " + p->getCurrentValueAsText()).toUpperCase();
    tagUntil_ = juce::Time::getMillisecondCounterHiRes() + 1500.0;
}

void NormalledEditor::mouseDown(const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu()) { sizeMenu(); return; }
    const bool lib = libOpen_;
    const auto p = lib ? toLibrary(e.position) : toPanel(e.position);
    dragged_ = false;
    encAccum_ = 0.0f;
    drag_ = hitControl(p, lib);
    dragLib_ = lib;
    dragFrom_ = e.position;
    if (lib && drag_ < 0) {
        // a row of the list
        juce::Rectangle<float> r(nml::kListX0, nml::kListY0, nml::kListX1 - nml::kListX0, nml::kListY1 - nml::kListY0);
        const auto list = r.reduced(12, 8).withTrimmedTop(28);
        if (list.contains(p)) {
            const int k = libTop_ + int((p.y - list.getY()) / 26.0f);
            const auto rows = libraryRows();
            if (k >= 0 && k < int(rows.size())) libSel_ = k;
        } else if (!juce::Rectangle<float>(0, 0, nml::kLibW, nml::kLibH).contains(p)) {
            openLibrary(false);          // a click outside the library closes it
        }
        repaint();
        return;
    }
    if (drag_ < 0) return;
    const auto& c = lib ? nml::kLibControls[drag_] : nml::kControls[drag_];
    const int param = lib ? -1 : ctlParam_[size_t(drag_)];
    if (c.type == Ctl::Key) {
        held_ = drag_;
        heldLib_ = lib;
        press(c, drag_, lib, e.mods);
        repaint();
        return;
    }
    if (param >= 0) {
        proc_.beginEdit(nm::kParams[param].name);
        proc_.param(param)->beginChangeGesture();
        dragValue_ = norm(param);
        if (c.type == Ctl::Fader) {           // a click on the slot away from the cap moves it there
            const float capY = c.y1 + (c.y0 - c.y1) * dragValue_;
            if (std::abs(p.y - capY) > nml::kFaderCapH / 2 + 2) {
                dragValue_ = juce::jlimit(0.0f, 1.0f, (c.y1 - p.y) / (c.y1 - c.y0));
                proc_.param(param)->setValueNotifyingHost(dragValue_);
            }
        }
        showTag(param);
    }
}

void NormalledEditor::mouseDrag(const juce::MouseEvent& e) {
    if (drag_ < 0) return;
    const bool lib = dragLib_;
    const auto& c = lib ? nml::kLibControls[drag_] : nml::kControls[drag_];
    const int param = lib ? -1 : ctlParam_[size_t(drag_)];
    if (c.type == Ctl::Key) return;
    const auto d = (e.position - dragFrom_) / scale_;
    if (!dragged_ && d.getDistanceFromOrigin() < 2.0f) return;
    dragged_ = true;
    dragFrom_ = e.position;
    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    if (c.type == Ctl::Encoder) {
        encAccum_ += (-d.y + d.x) / 14.0f;
        while (std::abs(encAccum_) >= 1.0f) {
            const int step = encAccum_ > 0 ? 1 : -1;
            encAccum_ -= float(step);
            if (param >= 0) {
                auto* pp = proc_.param(param);
                const int n = nm::kParams[param].numChoices;
                const int idx = juce::jlimit(0, n - 1, juce::roundToInt(proc_.value(param)) + step);
                pp->setValueNotifyingHost(pp->convertTo0to1(float(idx)));
                showTag(param);
            } else if (lib) {
                libSel_ += step;
            } else {
                proc_.stepPatch(step);
            }
        }
        repaint();
        return;
    }
    if (param < 0) return;
    float delta;
    if (c.type == Ctl::Fader) delta = -d.y / (c.y1 - c.y0);
    else delta = (-d.y + 0.5f * d.x) / (c.type == Ctl::Trim ? 160.0f : 220.0f);
    if (fine) delta *= 0.15f;
    dragValue_ = juce::jlimit(0.0f, 1.0f, dragValue_ + delta);
    auto* pp = proc_.param(param);
    float v = dragValue_;
    if (c.steps > 1 || nm::kParams[param].kind == nm::Kind::Int || nm::kParams[param].kind == nm::Kind::Choice)
        v = pp->convertTo0to1(std::round(pp->convertFrom0to1(dragValue_)));
    if (std::abs(v - pp->getValue()) > 1e-6f) pp->setValueNotifyingHost(v);
    showTag(param);
    repaint(controlBounds(c).expanded(14).transformedBy(juce::AffineTransform::scale(scale_)).toNearestInt());
}

void NormalledEditor::mouseUp(const juce::MouseEvent& e) {
    const bool lib = dragLib_;
    if (drag_ >= 0) {
        const auto& c = lib ? nml::kLibControls[drag_] : nml::kControls[drag_];
        const int param = lib ? -1 : ctlParam_[size_t(drag_)];
        if (c.type == Ctl::Encoder && !dragged_ && c.type != Ctl::Key) {
            // a click steps it: on, or back with shift
            const int step = e.mods.isShiftDown() ? -1 : 1;
            if (param >= 0) {
                auto* pp = proc_.param(param);
                const int n = nm::kParams[param].numChoices;
                const int idx = ((juce::roundToInt(proc_.value(param)) + step) % n + n) % n;
                pp->setValueNotifyingHost(pp->convertTo0to1(float(idx)));
                showTag(param);
            } else if (lib) {
                libSel_ += step;
            } else {
                proc_.stepPatch(step);
            }
        }
        if (param >= 0 && c.type != Ctl::Key) {
            proc_.param(param)->endChangeGesture();
            proc_.endEdit();
        }
    }
    drag_ = -1;
    held_ = -1;
    repaint();
}

void NormalledEditor::mouseDoubleClick(const juce::MouseEvent& e) {
    const bool lib = libOpen_;
    const auto p = lib ? toLibrary(e.position) : toPanel(e.position);
    if (lib) {
        juce::Rectangle<float> r(nml::kListX0, nml::kListY0, nml::kListX1 - nml::kListX0, nml::kListY1 - nml::kListY0);
        if (r.contains(p)) {
            const auto rows = libraryRows();
            if (libSel_ >= 0 && libSel_ < int(rows.size())) proc_.loadPatch(rows[size_t(libSel_)]);
            repaint();
        }
        return;
    }
    const int i = hitControl(p, false);
    if (i < 0) return;
    const int param = ctlParam_[size_t(i)];
    const auto t = nml::kControls[i].type;
    if (param < 0 || t == Ctl::Key || t == Ctl::Encoder) return;
    proc_.beginEdit(nm::kParams[param].name);
    auto* pp = proc_.param(param);
    pp->beginChangeGesture();
    pp->setValueNotifyingHost(pp->getDefaultValue());
    pp->endChangeGesture();
    proc_.endEdit();
    showTag(param);
    repaint();
}

void NormalledEditor::nudge(int param, float delta, bool fine) {
    auto* pp = proc_.param(param);
    const auto kind = nm::kParams[param].kind;
    if (kind == nm::Kind::Int || kind == nm::Kind::Choice || kind == nm::Kind::Toggle) {
        const int step = delta > 0 ? 1 : -1;
        const float v = juce::jlimit(nm::kParams[param].min, nm::kParams[param].max, std::round(proc_.value(param)) + float(step));
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(pp->convertTo0to1(v));
        pp->endChangeGesture();
    } else {
        pp->beginChangeGesture();
        pp->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, pp->getValue() + delta * (fine ? 0.2f : 1.0f)));
        pp->endChangeGesture();
    }
    showTag(param);
}

void NormalledEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const bool lib = libOpen_;
    const auto p = lib ? toLibrary(e.position) : toPanel(e.position);
    const float dy = (w.isReversed ? -w.deltaY : w.deltaY) + 0.5f * w.deltaX;
    if (std::abs(dy) < 1e-4f) return;
    const int i = hitControl(p, lib);
    // Stepped controls take one step per notch (a trackpad's flood is thinned out).
    const double now = juce::Time::getMillisecondCounterHiRes();
    const bool stepOk = now - lastWheel_ > 70.0;
    if (lib) {
        juce::Rectangle<float> r(nml::kListX0, nml::kListY0, nml::kListX1 - nml::kListX0, nml::kListY1 - nml::kListY0);
        if ((r.contains(p) || (i >= 0 && nml::kLibControls[i].type == Ctl::Encoder)) && stepOk) {
            libSel_ += dy > 0 ? -1 : 1;
            lastWheel_ = now;
            repaint();
        }
        return;
    }
    if (i < 0) return;
    const auto& c = nml::kControls[i];
    const int param = ctlParam_[size_t(i)];
    if (param < 0) {
        if (c.type == Ctl::Encoder && stepOk) { proc_.stepPatch(dy > 0 ? -1 : 1); lastWheel_ = now; repaint(); }
        return;
    }
    const auto kind = nm::kParams[param].kind;
    const bool stepped = kind == nm::Kind::Int || kind == nm::Kind::Choice || kind == nm::Kind::Toggle;
    if (stepped && !stepOk) return;
    lastWheel_ = now;
    proc_.beginEdit(nm::kParams[param].name);
    nudge(param, stepped ? (dy > 0 ? 1.0f : -1.0f) : dy * 0.12f, e.mods.isShiftDown());
    proc_.endEdit();
    repaint();
}

void NormalledEditor::press(const nml::Control& c, int index, bool lib, const juce::ModifierKeys& mods) {
    const int param = lib ? -1 : ctlParam_[size_t(index)];
    if (param >= 0) {
        auto* pp = proc_.param(param);
        proc_.beginEdit(nm::kParams[param].name);
        pp->beginChangeGesture();
        if (nm::kParams[param].kind == nm::Kind::Toggle) {
            pp->setValueNotifyingHost(proc_.value(param) > 0.5f ? 0.0f : 1.0f);
        } else {
            const int n = nm::kParams[param].numChoices;
            const int step = mods.isShiftDown() ? -1 : 1;
            const int idx = ((juce::roundToInt(proc_.value(param)) + step) % n + n) % n;
            pp->setValueNotifyingHost(pp->convertTo0to1(float(idx)));
        }
        pp->endChangeGesture();
        proc_.endEdit();
        showTag(param);
        return;
    }
    if (c.action) action(c.action, mods);
}

void NormalledEditor::action(const juce::String& a, const juce::ModifierKeys&) {
    if (a == "browse" || a == "panel") openLibrary(a == "browse" ? !libOpen_ : false);
    else if (a == "save") savePrompt();
    else if (a == "compare") proc_.setCompare(!proc_.comparing());
    else if (a == "init") proc_.loadInit();
    else if (a == "random") proc_.randomise();
    else if (a == "undo") proc_.undo();
    else if (a == "redo") proc_.redo();
    else if (a.startsWith("bank_")) {
        const auto b = a.fromFirstOccurrenceOf("bank_", false, false);
        for (int i = 0; i < 8; ++i)
            if (b == kBanks[i]) libBank_ = i;
        libSel_ = 0;
        libTop_ = 0;
    } else if (a == "load") {
        const auto rows = libraryRows();
        if (libSel_ >= 0 && libSel_ < int(rows.size())) proc_.loadPatch(rows[size_t(libSel_)]);
    } else if (a == "delete") {
        const auto rows = libraryRows();
        if (libSel_ < 0 || libSel_ >= int(rows.size())) return;
        const int idx = rows[size_t(libSel_)];
        if (proc_.patches()[size_t(idx)].factory) {
            tag_ = "FACTORY PATCHES CAN'T BE DELETED";
            tagUntil_ = juce::Time::getMillisecondCounterHiRes() + 2000.0;
            return;
        }
        const auto name = proc_.patches()[size_t(idx)].name;
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Delete patch", "Delete \"" + name + "\"? This can't be undone.",
            "Delete", "Keep", this, juce::ModalCallbackFunction::create([this, idx](int r) {
                if (r == 1) proc_.deletePatch(idx);
                repaint();
            }));
    } else if (a.startsWith("new_")) {
        proc_.newFromRoute(a.getTrailingIntValue());
        openLibrary(false);
    }
    repaint();
}

void NormalledEditor::openLibrary(bool open) {
    libOpen_ = open;
    if (open) {
        proc_.rescanPatches();
        // show the bank the current patch is in, with it selected
        const int idx = proc_.patchIndex();
        if (idx >= 0) {
            const auto& p = proc_.patches()[size_t(idx)];
            libBank_ = 7;
            for (int i = 0; i < 6; ++i)
                if (p.category == kBanks[i]) libBank_ = i;
            if (!p.factory) libBank_ = 6;
            const auto rows = libraryRows();
            for (int k = 0; k < int(rows.size()); ++k)
                if (rows[size_t(k)] == idx) libSel_ = k;
        }
    }
    repaint();
}

void NormalledEditor::savePrompt() {
    auto* w = new juce::AlertWindow("Save patch", "Saved with your patches (" + NormalledProcessor::patchFolder().getFullPathName() + ").",
                                    juce::MessageBoxIconType::NoIcon, this);
    const bool own = proc_.patchIndex() >= 0 && !proc_.patches()[size_t(proc_.patchIndex())].factory;
    w->addTextEditor("name", own || proc_.patchIndex() < 0 ? proc_.patchName() : proc_.patchName() + " 2", "Name");
    juce::StringArray cats;
    for (int i = 0; i < npre::kNumCategories; ++i) cats.add(npre::kCategories[i]);
    w->addComboBox("category", cats, "Bank");
    if (auto* cb = w->getComboBoxComponent("category")) {
        const int ci = cats.indexOf(proc_.patchCategory());
        cb->setSelectedItemIndex(ci >= 0 ? ci : 0);
    }
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int r) {
        if (r == 1) {
            const auto name = w->getTextEditorContents("name");
            const auto cat = w->getComboBoxComponent("category")->getText();
            const auto err = proc_.savePatch(name, cat);
            tag_ = err.isEmpty() ? juce::String("SAVED") : err.toUpperCase();
            tagUntil_ = juce::Time::getMillisecondCounterHiRes() + 2500.0;
        }
        repaint();
    }), true);
}

void NormalledEditor::sizeMenu() {
    juce::PopupMenu m;
    const int sizes[] = {70, 85, 100, 115, 130, 150};
    m.addSectionHeader("Window size");
    for (int s : sizes) m.addItem(s, juce::String(s) + " %", true, std::abs(scale_ * 100.0f - float(s)) < 1.0f);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [this](int r) {
        if (r > 0) setSize(juce::roundToInt(nml::kW * float(r) / 100.0f), juce::roundToInt(nml::kH * float(r) / 100.0f));
    });
}

// ---------------------------------------------------------------------------------------------
void NormalledEditor::timerCallback() {
    auto& v = proc_.view();
    // The meter falls back slowly, as a needle would; it rises at once.
    for (int ch = 0; ch < 2; ++ch) {
        const float lin = (ch == 0 ? v.meterL : v.meterR).load();
        const float db = lin > 1e-6f ? juce::Decibels::gainToDecibels(lin) : -100.0f;
        meter_[ch] = db > meter_[ch] ? db : std::max(db, meter_[ch] - 1.2f);
    }
    if (libOpen_) {
        const auto o = libOrigin();
        repaint(juce::Rectangle<float>(o.x, o.y, nml::kLibW, nml::kLibH).transformedBy(juce::AffineTransform::scale(scale_)).getSmallestIntegerContainer());
    }
    auto dirty = [this](juce::Rectangle<float> r) {
        repaint(r.transformedBy(juce::AffineTransform::scale(scale_)).getSmallestIntegerContainer().expanded(2));
    };
    // Controls the host (or a patch) moved.
    for (size_t i = 0; i < std::size(nml::kControls); ++i) {
        const int p = ctlParam_[i];
        const float n = p >= 0 ? norm(p) : float(proc_.patchIndex());
        if (n != lastNorm_[i]) {
            lastNorm_[i] = n;
            const auto& c = nml::kControls[i];
            dirty(controlBounds(c).expanded(nml::kSpriteMargin));
        }
    }
    // Lamps.
    for (int i = 0; i < int(std::size(nml::kLamps)); ++i) {
        float b = 1.0f;
        const bool on = lampLit(i, b);
        const char s = char(on ? (1 + int(b * 20.0f)) : 0);
        if (s != lastLamp_[size_t(i)]) {
            lastLamp_[size_t(i)] = s;
            const auto& l = nml::kLamps[i];
            const float gr = std::max(l.rx, l.ry) * 3.4f + 3;
            dirty({l.x - gr, l.y - gr, 2 * gr, 2 * gr});
        }
    }
    // Readouts: repaint them when anything they show has changed.
    juce::String key;
    key << proc_.patchName() << proc_.patchIndex() << int(proc_.edited()) << int(proc_.comparing()) << v.activeVoices.load()
        << (juce::Time::getMillisecondCounterHiRes() < tagUntil_ ? tag_ : juce::String()) << v.genStep.load();
    for (int p : {nm::kRoute, nm::kSrcModel, nm::kXModel, nm::kRModel, nm::kFMode, nm::kTMode, nm::kTFreeze, nm::kTBlend, nm::kGScale,
                  nm::kMTarget, nm::kVVoices, nm::kVMode, nm::kGRun})
        key << "," << proc_.value(p);
    if (key != lastDisplays_) {
        lastDisplays_ = key;
        for (const auto& d : nml::kDisplays) dirty({d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0});
        dirty({0, 0, nml::kW, nml::kRailY + 6});        // the route list, its hint and the rail
    }
}

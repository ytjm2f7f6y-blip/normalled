#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace {

juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < nm::kNumParams; ++i) {
        const auto& p = nm::kParams[i];
        const juce::ParameterID id{p.id, 1};
        switch (p.kind) {
            case nm::Kind::Knob:
            case nm::Kind::Bipolar:
                layout.add(std::make_unique<juce::AudioParameterFloat>(id, p.name, juce::NormalisableRange<float>(p.min, p.max), p.def,
                    juce::AudioParameterFloatAttributes().withStringFromValueFunction([bip = p.kind == nm::Kind::Bipolar](float v, int) {
                        return bip ? juce::String(v >= 0 ? "+" : "") + juce::String(v * 5.0f, 1) : juce::String(v * 10.0f, 1);
                    })));
                break;
            case nm::Kind::Int:
                layout.add(std::make_unique<juce::AudioParameterInt>(id, p.name, int(p.min), int(p.max), int(p.def)));
                break;
            case nm::Kind::Choice: {
                juce::StringArray names;
                for (int c = 0; c < p.numChoices; ++c) names.add(p.choices[c]);
                layout.add(std::make_unique<juce::AudioParameterChoice>(id, p.name, names, int(p.def)));
                break;
            }
            case nm::Kind::Toggle:
                layout.add(std::make_unique<juce::AudioParameterBool>(id, p.name, p.def > 0.5f));
                break;
        }
    }
    return layout;
}

juce::String routeTag(int r) { return nm::kRouteNames[juce::jlimit(0, 5, r)]; }

}  // namespace

NormalledProcessor::NormalledProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "params", createLayout()) {
    for (int i = 0; i < nm::kNumParams; ++i) {
        params_[size_t(i)] = apvts.getParameter(nm::kParams[i].id);
        raw_[size_t(i)] = apvts.getRawParameterValue(nm::kParams[i].id);
        jassert(params_[size_t(i)] != nullptr && raw_[size_t(i)] != nullptr);
    }
    rescanPatches();
    stored_ = currentSetting();
    engine_.prepare(48000.0, 512);
    rng_.setSeedRandomly();
}

bool NormalledProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void NormalledProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    sampleRate_ = sampleRate;
    engine_.prepare(sampleRate, samplesPerBlock);
    engine_.reset();
    const size_t n = size_t(std::max(samplesPerBlock, 32));
    l_.assign(n, 0.0f);
    r_.assign(n, 0.0f);
    setLatencySamples(engine_.latencySamples());
}

void NormalledProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (int(l_.size()) < n) {          // a host sending more than it promised: grow (rare)
        l_.resize(size_t(n));
        r_.resize(size_t(n));
    }
    for (int i = 0; i < nm::kNumParams; ++i) values_[size_t(i)] = raw_[size_t(i)]->load(std::memory_order_relaxed);
    engine_.setParams(values_.data());

    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            double bpm = 120.0, ppq = 0.0;
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            engine_.setTempo(bpm, pos->getIsPlaying(), ppq);
        }
    }

    int done = 0;
    auto renderTo = [&](int upTo) {
        if (upTo > done) {
            engine_.process(l_.data() + done, r_.data() + done, upTo - done);
            done = upTo;
        }
    };
    for (const auto meta : midi) {
        const auto msg = meta.getMessage();
        renderTo(juce::jlimit(0, n, meta.samplePosition));
        if (msg.isNoteOn()) engine_.noteOn(msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine_.noteOff(msg.getNoteNumber());
        else if (msg.isPitchWheel()) engine_.setPitchBend(float(msg.getPitchWheelValue() - 8192) / 8192.0f);
        else if (msg.isChannelPressure()) engine_.setPressure(float(msg.getChannelPressureValue()) / 127.0f);
        else if (msg.isAftertouch()) engine_.setPressure(float(msg.getAfterTouchValue()) / 127.0f);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine_.allNotesOff();
        else if (msg.isController()) {
            const int cc = msg.getControllerNumber();
            const float v = float(msg.getControllerValue()) / 127.0f;
            if (cc == 1) engine_.setModWheel(v);
            else if (cc == 64) engine_.setSustain(v >= 0.5f);
        }
    }
    renderTo(n);
    midi.clear();

    auto* outL = buffer.getWritePointer(0);
    if (buffer.getNumChannels() > 1) {
        std::copy(l_.begin(), l_.begin() + n, outL);
        std::copy(r_.begin(), r_.begin() + n, buffer.getWritePointer(1));
    } else {
        for (int i = 0; i < n; ++i) outL[i] = 0.5f * (l_[size_t(i)] + r_[size_t(i)]);
    }
}

juce::AudioProcessorEditor* NormalledProcessor::createEditor() { return new NormalledEditor(*this); }

// ---------------------------------------------------------------------------------------------
// Parameters
juce::RangedAudioParameter* NormalledProcessor::param(const juce::String& id) const {
    for (int i = 0; i < nm::kNumParams; ++i)
        if (id == nm::kParams[i].id) return params_[size_t(i)];
    return nullptr;
}

float NormalledProcessor::value(int index) const {
    auto* p = params_[size_t(index)];
    return p->convertFrom0to1(p->getValue());
}

void NormalledProcessor::setValue(int index, float v) {
    auto* p = params_[size_t(index)];
    const float n = p->convertTo0to1(v);
    if (std::abs(n - p->getValue()) > 1e-6f) p->setValueNotifyingHost(n);
}

NormalledProcessor::Setting NormalledProcessor::currentSetting() const {
    Setting s(static_cast<size_t>(nm::kNumParams), 0.0f);
    for (int i = 0; i < nm::kNumParams; ++i) s[size_t(i)] = value(i);
    return s;
}

void NormalledProcessor::applySetting(const Setting& s) {
    for (int i = 0; i < nm::kNumParams && i < int(s.size()); ++i) {
        auto* p = params_[size_t(i)];
        p->beginChangeGesture();
        setValue(i, s[size_t(i)]);
        p->endChangeGesture();
    }
}

// ---------------------------------------------------------------------------------------------
// Patches
juce::File NormalledProcessor::patchFolder() {
   #if JUCE_MAC
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Audio/Presets/Rumpus Room Records/Normalled");
   #else
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Rumpus Room Records/Normalled/Patches");
   #endif
}

NormalledProcessor::Setting NormalledProcessor::parseValues(const char* text, const Setting& base) const {
    Setting s = base;
    for (const auto& tok : juce::StringArray::fromTokens(text, " ", "")) {
        const auto id = tok.upToFirstOccurrenceOf(":", false, false);
        const float v = tok.fromFirstOccurrenceOf(":", false, false).getFloatValue();
        bool found = false;
        for (int i = 0; i < nm::kNumParams; ++i)
            if (id == nm::kParams[i].id) { s[size_t(i)] = v; found = true; break; }
        jassert(found);
        juce::ignoreUnused(found);
    }
    return s;
}

static NormalledProcessor::Setting defaults() {
    NormalledProcessor::Setting s(static_cast<size_t>(nm::kNumParams), 0.0f);
    for (int i = 0; i < nm::kNumParams; ++i) s[size_t(i)] = nm::kParams[i].def;
    return s;
}

void NormalledProcessor::rescanPatches() {
    patches_.clear();
    const auto init = defaults();
    for (int i = 0; i < npre::kNumFactory; ++i) {
        const auto s = parseValues(npre::kFactory[i].values, init);
        patches_.push_back({npre::kFactory[i].name, npre::kFactory[i].category, true, {}, int(s[nm::kRoute]), s[nm::kGRun] > 0.5f});
    }
    const auto folder = patchFolder();
    if (folder.isDirectory()) {
        auto files = folder.findChildFiles(juce::File::findFiles, false, "*.nmpatch");
        files.sort();
        for (const auto& f : files) {
            if (auto xml = juce::XmlDocument::parse(f)) {
                patches_.push_back({xml->getStringAttribute("name", f.getFileNameWithoutExtension()), xml->getStringAttribute("category", "user"),
                                    false, f, xml->getIntAttribute("route", 0), xml->getBoolAttribute("generate", false)});
            }
        }
    }
}

void NormalledProcessor::loadSetting(const Setting& s, const juce::String& name, const juce::String& category, int index, const juce::String& what) {
    const auto before = snapshot();
    comparing_ = false;
    applySetting(s);
    stored_ = s;
    patchName_ = name;
    patchCategory_ = category;
    patchIndex_ = index;
    pushUndo(what, before);
}

void NormalledProcessor::loadPatch(int index) {
    if (index < 0 || index >= int(patches_.size())) return;
    const auto& p = patches_[size_t(index)];
    Setting s = defaults();
    if (p.factory) {
        s = parseValues(npre::kFactory[index].values, s);
    } else {
        auto xml = juce::XmlDocument::parse(p.file);
        if (!xml) return;
        for (int i = 0; i < nm::kNumParams; ++i)
            s[size_t(i)] = float(xml->getDoubleAttribute(nm::kParams[i].id, nm::kParams[i].def));
    }
    // A patch keeps your volume: changing sounds should not jump the level.
    s[nm::kVVolume] = value(nm::kVVolume);
    loadSetting(s, p.name, p.category, index, "patch");
}

void NormalledProcessor::stepPatch(int delta) {
    if (patches_.empty()) return;
    const int n = int(patches_.size());
    const int i = patchIndex_ < 0 ? (delta > 0 ? 0 : n - 1) : ((patchIndex_ + delta) % n + n) % n;
    loadPatch(i);
}

int NormalledProcessor::getCurrentProgram() { return juce::jlimit(0, npre::kNumFactory - 1, patchIndex_ < 0 ? 0 : patchIndex_); }

void NormalledProcessor::setCurrentProgram(int index) {
    if (index >= 0 && index < npre::kNumFactory) loadPatch(index);
}

const juce::String NormalledProcessor::getProgramName(int index) {
    return index >= 0 && index < npre::kNumFactory ? juce::String(npre::kFactory[index].name) : juce::String();
}

bool NormalledProcessor::edited() const {
    const auto now = currentSetting();
    for (int i = 0; i < nm::kNumParams; ++i) {
        if (i == nm::kVVolume) continue;
        if (std::abs(now[size_t(i)] - stored_[size_t(i)]) > 1e-4f) return true;
    }
    return false;
}

void NormalledProcessor::loadInit() {
    auto s = defaults();
    s[nm::kVVolume] = value(nm::kVVolume);
    loadSetting(s, "init", "", -1, "init");
}

void NormalledProcessor::newFromRoute(int route) {
    auto s = parseValues(npre::kRouteStarts[juce::jlimit(0, 5, route)], defaults());
    s[nm::kVVolume] = value(nm::kVVolume);
    loadSetting(s, "new " + routeTag(route), "", -1, "new patch");
}

void NormalledProcessor::randomise() {
    // A random patch that is still a sound: each block's model and its controls in useful ranges,
    // the macros and voice settings left as they are.
    auto s = currentSetting();
    auto r = [this](float lo, float hi) { return lo + (hi - lo) * rng_.nextFloat(); };
    auto pick = [this](int n) { return float(rng_.nextInt(n)); };
    s[nm::kRoute] = pick(6);
    s[nm::kSrcModel] = pick(21);                  // not the drums
    s[nm::kSrcHarmonics] = r(0.1f, 0.9f);
    s[nm::kSrcTimbre] = r(0.15f, 0.85f);
    s[nm::kSrcMorph] = r(0.1f, 0.9f);
    s[nm::kSrcOctave] = rng_.nextFloat() < 0.75f ? 0.0f : (rng_.nextBool() ? 1.0f : -1.0f);
    s[nm::kSrcDecay] = r(0.2f, 0.7f);
    s[nm::kSrcColour] = r(0.2f, 0.8f);
    s[nm::kXModel] = pick(7);
    s[nm::kXAmount] = r(0.15f, 0.7f);
    s[nm::kXTimbre] = r(0.2f, 0.8f);
    s[nm::kXCarrier] = float(juce::Array<int>{0, 0, 7, 12, -12, 5, -5, 3}[rng_.nextInt(8)]);
    s[nm::kRModel] = pick(6);
    s[nm::kRStructure] = r(0.15f, 0.75f);
    s[nm::kRBrightness] = r(0.3f, 0.85f);
    s[nm::kRDamping] = r(0.4f, 0.9f);
    s[nm::kRPosition] = r(0.1f, 0.6f);
    s[nm::kFMode] = pick(3);
    s[nm::kFCutoff] = r(0.35f, 0.8f);
    s[nm::kFResonance] = r(0.05f, 0.6f);
    s[nm::kFEnv] = r(-0.2f, 0.6f);
    s[nm::kFDrive] = r(0.0f, 0.4f);
    s[nm::kARise] = rng_.nextFloat() < 0.6f ? r(0.0f, 0.15f) : r(0.3f, 0.7f);
    s[nm::kAFall] = r(0.35f, 0.85f);
    s[nm::kAShape] = r(0.3f, 0.7f);
    s[nm::kTMode] = pick(4);
    s[nm::kTPosition] = r(0.2f, 0.8f);
    s[nm::kTSize] = r(0.3f, 0.85f);
    s[nm::kTDensity] = r(0.3f, 0.75f);
    s[nm::kTTexture] = r(0.3f, 0.85f);
    s[nm::kTBlend] = r(0.1f, 0.55f);
    s[nm::kTFeedback] = r(0.0f, 0.5f);
    s[nm::kTReverb] = r(0.2f, 0.7f);
    s[nm::kTFreeze] = 0.0f;
    s[nm::kMTarget] = pick(6);
    s[nm::kMDepth] = rng_.nextFloat() < 0.5f ? 0.0f : r(0.15f, 0.55f);
    s[nm::kMRate] = r(0.1f, 0.6f);
    s[nm::kMShape] = r(0.2f, 0.8f);
    const auto before = snapshot();
    comparing_ = false;
    applySetting(s);
    stored_ = s;
    patchName_ = "random";
    patchCategory_ = "";
    patchIndex_ = -1;
    pushUndo("random", before);
}

juce::String NormalledProcessor::savePatch(const juce::String& rawName, const juce::String& category) {
    const auto name = rawName.trim();
    if (name.isEmpty()) return "the patch needs a name";
    const auto folder = patchFolder();
    if (!folder.createDirectory()) return "could not make the folder " + folder.getFullPathName();
    const auto file = folder.getChildFile(juce::File::createLegalFileName(name) + ".nmpatch");
    juce::XmlElement xml("NORMALLED_PATCH");
    xml.setAttribute("name", name);
    xml.setAttribute("category", category.isEmpty() ? "user" : category);
    xml.setAttribute("route", int(value(nm::kRoute)));
    xml.setAttribute("generate", value(nm::kGRun) > 0.5f);
    xml.setAttribute("version", JucePlugin_VersionString);
    for (int i = 0; i < nm::kNumParams; ++i) xml.setAttribute(nm::kParams[i].id, double(value(i)));
    if (!xml.writeTo(file)) return "could not write " + file.getFullPathName();
    rescanPatches();
    stored_ = currentSetting();
    patchName_ = name;
    patchCategory_ = category;
    patchIndex_ = -1;
    for (size_t i = 0; i < patches_.size(); ++i)
        if (!patches_[i].factory && patches_[i].file == file) patchIndex_ = int(i);
    return {};
}

bool NormalledProcessor::deletePatch(int index) {
    if (index < 0 || index >= int(patches_.size()) || patches_[size_t(index)].factory) return false;
    const bool ok = patches_[size_t(index)].file.deleteFile();
    if (index == patchIndex_) patchIndex_ = -1;
    rescanPatches();
    return ok;
}

// ---------------------------------------------------------------------------------------------
// Compare, undo and redo
void NormalledProcessor::setCompare(bool on) {
    if (on == comparing_) return;
    if (on) {
        compareStash_ = currentSetting();
        auto s = stored_;
        s[nm::kVVolume] = value(nm::kVVolume);
        applySetting(s);
        comparing_ = true;
    } else {
        comparing_ = false;
        applySetting(compareStash_);
    }
}

void NormalledProcessor::restore(const Snapshot& s) {
    comparing_ = false;
    applySetting(s.values);
    stored_ = s.stored;
    patchName_ = s.name;
    patchCategory_ = s.category;
    patchIndex_ = s.index;
}

void NormalledProcessor::pushUndo(const juce::String& what, Snapshot before) {
    undo_.push_back({what, std::move(before), snapshot()});
    if (undo_.size() > 100) undo_.erase(undo_.begin());
    redo_.clear();
}

void NormalledProcessor::beginEdit(const juce::String& what) {
    if (comparing_) {              // an edit while comparing keeps the stored patch as the starting point
        comparing_ = false;
        compareStash_.clear();
    }
    pending_ = snapshot();
    pendingWhat_ = what;
    editing_ = true;
}

void NormalledProcessor::endEdit() {
    if (!editing_) return;
    editing_ = false;
    if (currentSetting() != pending_.values) pushUndo(pendingWhat_, std::move(pending_));
}

bool NormalledProcessor::undo() {
    if (undo_.empty()) return false;
    auto step = undo_.back();
    undo_.pop_back();
    restore(step.before);
    redo_.push_back(std::move(step));
    return true;
}

bool NormalledProcessor::redo() {
    if (redo_.empty()) return false;
    auto step = redo_.back();
    redo_.pop_back();
    restore(step.after);
    undo_.push_back(std::move(step));
    return true;
}

// ---------------------------------------------------------------------------------------------
// The session
void NormalledProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    if (comparing_) {             // save the edits, not the patch being compared against
        for (int i = 0; i < nm::kNumParams && i < int(compareStash_.size()); ++i)
            state.getChildWithProperty("id", nm::kParams[i].id).setProperty("value", compareStash_[size_t(i)], nullptr);
    }
    auto xml = state.createXml();
    xml->setAttribute("patchName", patchName_);
    xml->setAttribute("patchCategory", patchCategory_);
    xml->setAttribute("uiScale", double(uiScale));
    auto* stored = xml->createNewChildElement("STORED");
    for (int i = 0; i < nm::kNumParams && i < int(stored_.size()); ++i) stored->setAttribute(nm::kParams[i].id, double(stored_[size_t(i)]));
    copyXmlToBinary(*xml, destData);
}

void NormalledProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    comparing_ = false;
    patchName_ = xml->getStringAttribute("patchName", "init");
    patchCategory_ = xml->getStringAttribute("patchCategory", "");
    uiScale = juce::jlimit(0.6f, 2.0f, float(xml->getDoubleAttribute("uiScale", 1.0)));
    Setting stored = defaults();
    if (auto* st = xml->getChildByName("STORED")) {
        for (int i = 0; i < nm::kNumParams; ++i) stored[size_t(i)] = float(st->getDoubleAttribute(nm::kParams[i].id, nm::kParams[i].def));
        xml->removeChildElement(st, true);
    }
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    stored_ = stored;
    patchIndex_ = -1;
    for (size_t i = 0; i < patches_.size(); ++i)
        if (patches_[i].name == patchName_) { patchIndex_ = int(i); break; }
    undo_.clear();
    redo_.clear();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NormalledProcessor(); }

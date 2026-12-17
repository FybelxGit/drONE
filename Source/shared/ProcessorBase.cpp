#include "ProcessorBase.h"
#include <cstring>
#include <set>
#include "DroneEditor.h"
#include "LiteEditor.h"

namespace drone
{
juce::String formatValue (const ParamDef& d, float v)
{
    const juce::String u (d.unit);
    if (! d.choices.empty()) return d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, (int) std::lround (v))];
    if (d.isBool) return v > 0.5f ? "On" : "Off";
    if (std::strcmp (d.id, "vowel") == 0)
    {
        static const char* n[] { "A", "E", "I", "O", "U" };
        const int a = juce::jmin (3, (int) v); const float f = v - (float) a;
        if (f < 0.05f) return n[a];
        if (f > 0.95f) return n[a + 1];
        return juce::String (n[a]) + ">" + n[a + 1];
    }
    if (std::strcmp (d.id, "smpRoot") == 0)
    {
        static const char* n[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int k = (int) std::lround (v);
        return juce::String (n[k % 12]) + juce::String (k / 12 - 1);
    }
    if (std::strcmp (d.id, "echoFb") == 0) return juce::String ((int) std::lround (v * 100.0f)) + "%";
    if (std::strcmp (d.id, "ampCurve") == 0 || std::strcmp (d.id, "fCurve") == 0)
        return std::abs (v) < 0.03f ? juce::String ("Linear") : (v > 0 ? "Exp " : "Log ") + juce::String ((int) std::lround (std::abs (v) * 100.0f)) + "%";
    if (std::strncmp (d.id, "wave", 4) == 0)
    {
        static const char* n[] { "Sine", "Tri", "Saw", "Square" };
        const int a = juce::jmin (2, (int) v); const float f = v - (float) a;
        if (f < 0.04f) return n[a];
        if (f > 0.96f) return n[a + 1];
        return juce::String (n[a]) + ">" + n[a + 1];
    }
    if (u == "Hz")  return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz";
    if (u == "s")   return v < 1.0f ? juce::String (v * 1000.0f, 0) + " ms" : juce::String (v, v < 10.0f ? 1 : 0) + " s";
    if (u == "ms")  return juce::String (v, 0) + " ms";
    if (u == "st")  return (v > 0.0f ? "+" : "") + juce::String (v, d.step > 0 ? 0 : 1) + " st";
    if (u == "dB")  return (v > 0.0f && d.min < 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
    if (u == "ct")  return juce::String (v, 0) + " ct";
    if (u == "x")   return juce::String (v, v < 10.0f ? 2 : 0) + "x";
    if (u == "/s")  return juce::String (v, 0) + "/s";
    if (d.step > 0) return (v > 0.0f && d.min < 0.0f ? "+" : "") + juce::String ((int) std::lround (v));
    const bool maxIsOne = std::abs (d.max - 1.0f) < 1e-6f;
    if (maxIsOne && std::abs (d.min) < 1e-6f) return juce::String ((int) std::lround (v * 100.0f)) + "%";
    if (maxIsOne && std::abs (d.min + 1.0f) < 1e-6f) return (v > 0 ? "+" : "") + juce::String ((int) std::lround (v * 100.0f)) + "%";
    return juce::String (v, 2);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ProcessorBase::createLayout (bool isSynth, bool isLite)
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    if (isLite)
    {
        v.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drone", 1 }, "drONE", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return juce::String (juce::roundToInt (x * 100)) + " %"; })));
        return { v.begin(), v.end() };
    }
    const int target = isSynth ? kSynth : kFx;
    for (auto& d : paramDefs())
    {
        if ((d.target & target) == 0) continue;
        const juce::ParameterID pid { d.id, 1 };
        if (d.isBool)
            v.push_back (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
        else if (! d.choices.empty())
        {
            juce::StringArray c; for (auto* s : d.choices) c.add (s);
            v.push_back (std::make_unique<juce::AudioParameterChoice> (pid, d.name, c, (int) d.def));
        }
        else
        {
            juce::NormalisableRange<float> r (d.min, d.max, d.step);
            if (d.centre > 0.0f) r.setSkewForCentre (d.centre);
            const ParamDef* dp = &d;
            v.push_back (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([dp] (float x, int) { return formatValue (*dp, x); })));
        }
    }
    // modulation matrix: 16 slots (source, destination, amount); the first slots hold the macro routing
    juce::StringArray srcNames; for (auto* s : modSourceNames()) srcNames.add (s);
    juce::StringArray dstNames { "None" };
    const auto tg = modTargets (isSynth);
    for (int idx : tg) dstNames.add (paramDefs()[(size_t) idx].name);
    const auto& routes = defaultRoutes();
    for (int i = 0; i < kModSlots; ++i)
    {
        int src = 0, dst = 0; float amt = 0.0f;
        if (i < (int) routes.size())
        {
            const int di = defIndex (routes[(size_t) i].target);
            for (size_t k = 0; k < tg.size(); ++k) if (tg[k] == di) { dst = (int) k + 1; src = routes[(size_t) i].src; amt = routes[(size_t) i].amt; }
        }
        const juce::String n (i + 1);
        v.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "modSrc" + n, 1 }, "Mod " + n + " Source", srcNames, src));
        v.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "modDst" + n, 1 }, "Mod " + n + " Target", dstNames, dst));
        v.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "modAmt" + n, 1 }, "Mod " + n + " Amount",
                                                                  juce::NormalisableRange<float> (-1.0f, 1.0f), amt,
                                                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int)
                                                                  { return (x > 0 ? "+" : "") + juce::String ((int) std::lround (x * 100)) + "%"; })));
    }
    return { v.begin(), v.end() };
}

juce::AudioProcessor::BusesProperties ProcessorBase::makeBuses (bool isSynth)
{
    juce::AudioProcessor::BusesProperties b;
    if (! isSynth) b = b.withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
    return b.withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

ProcessorBase::ProcessorBase (bool isSynth, bool isLite, Series look)
    : AudioProcessor (makeBuses (isSynth)),
      lite (isLite),
      series (look),
      apvts (*this, &undo, "DRONE", createLayout (isSynth, isLite)),
      presets (apvts, isSynth),
      synth (isSynth)
{
    currentSeries() = look;
    const auto& defs = paramDefs();
    numDefs = (int) defs.size();
    rawByDef.assign ((size_t) numDefs, nullptr);
    paramByDef.assign ((size_t) numDefs, nullptr);
    const int target = isSynth ? kSynth : kFx;
    if (lite)
    {   // the Lite versions keep every engine value internally; only the drONE knob is a host parameter
        liteStore = std::vector<std::atomic<float>> ((size_t) numDefs);
        for (int i = 0; i < numDefs; ++i) liteStore[(size_t) i].store (defs[(size_t) i].def);
        for (auto& ch : liteCharacters (isSynth)) liteMorphs.push_back (std::make_unique<LiteMorph> (isSynth, ch.preset, ch.extra));
        liteAmount = apvts.getRawParameterValue ("drone");
        liteMorphs[0]->apply (liteAmount->load(), liteStore);
    }
    for (int i = 0; i < numDefs; ++i)
        if (defs[(size_t) i].target & target)
        {
            rawByDef[(size_t) i] = lite ? &liteStore[(size_t) i] : apvts.getRawParameterValue (defs[(size_t) i].id);
            paramByDef[(size_t) i] = lite ? nullptr : apvts.getParameter (defs[(size_t) i].id);
            idToDef[defs[(size_t) i].id] = i;
        }
    targets = modTargets (isSynth);
    for (int i = 0; i < 4; ++i)
    {
        const std::string k = "lfo" + std::to_string (i + 1);
        lfoIdx[i][0] = defIndex (k + "Shape"); lfoIdx[i][1] = defIndex (k + "Rate"); lfoIdx[i][2] = defIndex (k + "Sync"); lfoIdx[i][3] = defIndex (k + "Div");
        macroIdx[i] = defIndex ("macro" + std::to_string (i + 1));
    }
    rndIdx[0] = defIndex ("rndRate"); rndIdx[1] = defIndex ("rndSmooth");
    for (int i = 0; i < kModSlots; ++i)
    {
        const juce::String n (i + 1);
        modSrc[(size_t) i] = lite ? &liteZero : apvts.getRawParameterValue ("modSrc" + n);
        modDst[(size_t) i] = lite ? &liteZero : apvts.getRawParameterValue ("modDst" + n);
        modAmt[(size_t) i] = lite ? &liteZero : apvts.getRawParameterValue ("modAmt" + n);
    }
    modOffset.assign ((size_t) numDefs, 0.0f);
    uiModOffset.reset (new std::atomic<float>[(size_t) numDefs]);
    for (int i = 0; i < numDefs; ++i) uiModOffset[(size_t) i].store (0.0f);
    for (auto& s : uiSource) s.store (0.0f);
    for (auto& c : ccMap) c.store (-1);
    evIn.reserve (512); evOut.reserve (512);

    apvts.state.setProperty ("padX", 0.35f, nullptr);
    apvts.state.setProperty ("padY", 0.45f, nullptr);
    if (! lite) presets.loadFactory (1);
    undo.clearUndoHistory();
}

float ProcessorBase::value (const char* id) const
{
    auto it = idToDef.find (id);
    if (it == idToDef.end()) return 0.0f;
    const int i = it->second;
    const float base = rawByDef[(size_t) i]->load (std::memory_order_relaxed);
    const float off = modOffset[(size_t) i];
    if (std::abs (off) < 1e-7f) return base;
    const auto& d = paramDefs()[(size_t) i];
    return fromNorm (d, toNorm (d, base) + off);
}

void ProcessorBase::setLiteProgram (int i)
{
    if (! lite) return;
    i = juce::jlimit (0, (int) liteMorphs.size() - 1, i);
    liteProgram.store (i);
    liteProgramChanged.sendChangeMessage();
}

const juce::String ProcessorBase::getProgramName (int i)
{
    if (lite)
    {
        const auto& c = liteCharacters (synth);
        return juce::isPositiveAndBelow (i, (int) c.size()) ? juce::String (c[(size_t) i].name) : juce::String();
    }
    const auto& f = presets.factory();
    return juce::isPositiveAndBelow (i, (int) f.size()) ? juce::String (f[(size_t) i].category) + " - " + f[(size_t) i].name : juce::String();
}

bool ProcessorBase::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (synth) return true;
    if (l.getMainInputChannelSet() != out) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

ProcessorBase::~ProcessorBase()
{
    if (keyThread) keyThread->stopThread (1000);
}

void ProcessorBase::setKeyDetect (bool on)
{
    if (on && ! keyThread) { keyThread = std::make_unique<KeyThread> (keyDet); keyThread->startThread (juce::Thread::Priority::low); }
    keyDet.setMidiMode (false);   // both plug-ins analyse their own output audio
    if (on) keyDet.reset();
    keyDet.setActive (on);
}

int ProcessorBase::pitchmapScaleFor (int s)
{
    static const char* names[] { "Major", "Minor", "Dorian", "Mixolydian", "Lydian", "Phrygian", "Harmonic Minor" };
    const auto& sc = tuneScales();
    for (int i = 0; i < (int) sc.size(); ++i) if (std::strcmp (sc[(size_t) i].name, names[juce::jlimit (0, 6, s)]) == 0) return i;
    return 0;
}

bool ProcessorBase::sendKeyToPitchmap()
{
    const int key = keyDet.resultKey.load();
    if (key < 0) return false;
    auto set = [this] (const char* id, float plain)
    {
        if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (plain)); p->endChangeGesture(); }
    };
    set ("tuneKey", (float) key);
    set ("tuneScale", (float) pitchmapScaleFor (keyDet.resultScale.load()));
    set ("tuneRef", juce::jlimit (415.0f, 466.0f, keyDet.resultRef.load()));
    return true;
}

void ProcessorBase::prepareToPlay (double sr, int block)
{
    keyDet.setSampleRate (sr);
    sampleRateHz = sr;
    maxBlock = juce::jmax (32, block);
    loadMeasurer.reset (sr, block);
    engine.prepare (sr, juce::jmax (maxBlock, 128));
    synthEngine.prepare (sr);
    arp.reset();
    limiter.prepare (sr);
    const int lat = engine.getLatencySamples();
    setLatencySamples (lat + limiter.getLatencySamples()); reportedLatency = lat;
    dryL.assign ((size_t) juce::jmax (maxBlock, 128), 0.0f); dryR = dryL; monoScratch = dryL;
    // two FFT stages can add latency (spectral + pitchmap at the end), each up to 3/4 of the largest FFT
    const size_t maxLat = (size_t) (2 * nw::SpectralProcessor::MaxN * 3 / 4);
    delayL.assign (maxLat, 0.0f); delayR = delayL; delayPos = 0; delayLen = (size_t) lat;
    gateSnapshot.assign ((size_t) nw::SpectralProcessor::MaxHalf, 1.0f);
    levelSnapshot.assign ((size_t) nw::SpectralProcessor::MaxHalf, -120.0f);
    lastOne = -1.0f;
}

//==============================================================================
// Modulation
void ProcessorBase::computeModulation (int n, double ppq, double bpm, bool playing)
{
    const float sr = (float) sampleRateHz;
    float src[kNumSources] {};
    auto raw = [this] (int di) { return rawByDef[(size_t) di]->load (std::memory_order_relaxed); };
    for (int i = 0; i < 4; ++i)
        src[1 + i] = lfos[i].advance (n, sr, (int) raw (lfoIdx[i][0]), raw (lfoIdx[i][1]), raw (lfoIdx[i][2]) > 0.5f, (int) raw (lfoIdx[i][3]), ppq, bpm, playing);
    src[5] = rnd.advance (n, sr, raw (rndIdx[0]), raw (rndIdx[1]));
    for (int m = 0; m < 4; ++m) src[6 + m] = raw (macroIdx[m]);
    src[10] = synthParams.modWheel;
    src[11] = lastVelocity;
    src[12] = engine.getInputEnv();
    src[13] = engine.getSidechainEnv();
    for (int i = 0; i < kNumSources; ++i) uiSource[(size_t) i].store (src[i], std::memory_order_relaxed);

    std::fill (modOffset.begin(), modOffset.end(), 0.0f);
    for (int s = 0; s < kModSlots; ++s)
    {
        const int si = (int) modSrc[(size_t) s]->load(), di = (int) modDst[(size_t) s]->load();
        const float amt = modAmt[(size_t) s]->load();
        if (si <= 0 || di <= 0 || di > (int) targets.size() || std::abs (amt) < 1e-4f) continue;
        modOffset[(size_t) targets[(size_t) di - 1]] += amt * src[si];
    }
    for (int i = 0; i < numDefs; ++i) uiModOffset[(size_t) i].store (modOffset[(size_t) i], std::memory_order_relaxed);
}

float ProcessorBase::getModDepth (int defIdx) const
{
    float d = 0.0f;
    for (int s = 0; s < kModSlots; ++s)
    {
        const int si = (int) modSrc[(size_t) s]->load(), di = (int) modDst[(size_t) s]->load();
        if (si > 0 && di > 0 && di <= (int) targets.size() && targets[(size_t) di - 1] == defIdx) d += std::abs (modAmt[(size_t) s]->load());
    }
    return d;
}

int ProcessorBase::addModRoute (int source, const juce::String& paramId, float amount)
{
    const int di = defIndex (paramId.toStdString());
    int dstChoice = 0;
    for (size_t k = 0; k < targets.size(); ++k) if (targets[k] == di) dstChoice = (int) k + 1;
    if (dstChoice == 0) return -1;
    int slot = -1;
    for (int s = 0; s < kModSlots && slot < 0; ++s)   // same route again → update it
        if ((int) modSrc[(size_t) s]->load() == source && (int) modDst[(size_t) s]->load() == dstChoice) slot = s;
    for (int s = 0; s < kModSlots && slot < 0; ++s)
        if ((int) modSrc[(size_t) s]->load() == 0 || (int) modDst[(size_t) s]->load() == 0) slot = s;
    if (slot < 0) return -1;
    auto set = [this] (const juce::String& id, float plain)
    {
        if (auto* p = apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (plain)); p->endChangeGesture(); }
    };
    const juce::String n (slot + 1);
    set ("modSrc" + n, (float) source); set ("modDst" + n, (float) dstChoice); set ("modAmt" + n, amount);
    return slot;
}

void ProcessorBase::removeModRoutes (const juce::String& paramId)
{
    const int di = defIndex (paramId.toStdString());
    for (int s = 0; s < kModSlots; ++s)
    {
        const int d = (int) modDst[(size_t) s]->load();
        if (d > 0 && d <= (int) targets.size() && targets[(size_t) d - 1] == di)
            if (auto* p = apvts.getParameter ("modSrc" + juce::String (s + 1))) p->setValueNotifyingHost (0.0f);
    }
}

//==============================================================================
// MIDI
void ProcessorBase::handleController (int cc, int val)
{
    const int learn = learnDef.load();
    if (learn >= 0 && cc != 64)
    {
        for (auto& c : ccMap) if (c.load() == learn) c.store (-1);
        ccMap[(size_t) cc].store (learn);
        learnDef.store (-1);
    }
    const int mapped = ccMap[(size_t) cc].load();
    if (mapped >= 0 && paramByDef[(size_t) mapped] != nullptr)
        paramByDef[(size_t) mapped]->setValueNotifyingHost ((float) val / 127.0f);
    if (cc == 1) synthParams.modWheel = (float) val / 127.0f;
    if (cc == 64) synthEngine.setSustain (val >= 64);
    if (cc == 123 || cc == 120) { synthEngine.allNotesOff(); arp.reset(); }
}

int ProcessorBase::getMappedCC (const juce::String& paramId) const
{
    const int di = defIndex (paramId.toStdString());
    for (int c = 0; c < 128; ++c) if (ccMap[(size_t) c].load() == di && di >= 0) return c;
    return -1;
}

void ProcessorBase::clearMidiMapping (const juce::String& paramId)
{
    const int di = defIndex (paramId.toStdString());
    for (auto& c : ccMap) if (c.load() == di) c.store (-1);
}

//==============================================================================
void ProcessorBase::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    juce::AudioProcessLoadMeasurer::ScopedTimer loadTimer (loadMeasurer, total);
    if (panicPending.exchange (false, std::memory_order_acq_rel))
    {   // STOP key: start from silence (same sizes as before, so the buffers are only cleared, not reallocated)
        prepareToPlay (sampleRateHz, maxBlock);
        midi.clear();
    }
    if (lite)
    {   // glide the whole sound along with the drONE knob (about 60 ms)
        const float target = liteAmount->load();
        liteSmoothed = liteSmoothed < 0.0f ? target : liteSmoothed + (target - liteSmoothed) * std::min (1.0f, (float) total / (float) (0.06 * sampleRateHz));
        liteMorphs[(size_t) juce::jlimit (0, (int) liteMorphs.size() - 1, liteProgram.load())]->apply (liteSmoothed, liteStore);
    }

    // host tempo / position
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }

    // main bus / sidechain bus
    auto mainIn = getBusBuffer (buffer, false, 0);
    const float* scL = nullptr; const float* scR = nullptr;
    if (! synth && getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0) { scL = sc.getReadPointer (0); scR = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : scL; }
    }
    const int numCh = mainIn.getNumChannels();
    if (synth) mainIn.clear();
    float* L = mainIn.getWritePointer (0);
    float* R = numCh > 1 ? mainIn.getWritePointer (1) : monoScratch.data();

    // FX: a file dropped onto the editor replaces the capture buffer (handed over lock-free)
    if (auto* pc = pendingCapture.exchange (nullptr)) engine.getGranular().loadSample (pc->data(), (int) pc->size());

    // wheels on the editor (last writer wins)
    if (synth)
    {
        const float up = uiPitch.load(), um = uiMod.load();
        if (std::abs (up - lastUiPitch) > 1e-5f) { synthParams.pitchBend = up * 2.0f; lastUiPitch = up; }
        if (std::abs (um - lastUiMod) > 1e-5f)   { synthParams.modWheel = um; lastUiMod = um; }
        keyboardState.processNextMidiBuffer (midi, 0, total, true);
    }

    // MIDI → controllers (immediately) + note list (sample accurate)
    evIn.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, total - 1, meta.samplePosition);
        if (m.isController()) handleController (m.getControllerNumber(), m.getControllerValue());
        else if (m.isPitchWheel()) synthParams.pitchBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f;
        else if (synth && m.isNoteOn()) evIn.push_back ({ pos, m.getNoteNumber(), m.getFloatVelocity(), true });
        else if (synth && m.isNoteOff()) evIn.push_back ({ pos, m.getNoteNumber(), 0.0f, false });
    }
    if (synth)
    {
        nw::expandChords (evIn, (int) std::lround (value ("chordMode")));
        nw::ArpParams ap;
        ap.on = value ("arpOn") > 0.5f; ap.mode = (int) std::lround (value ("arpMode"));
        ap.stepBeats = nw::Arp::divisionBeats ((int) std::lround (value ("arpRate")));
        ap.octaves = (int) std::lround (value ("arpOct")); ap.gate = juce::jmax (0.05f, value ("arpGate")); ap.latch = value ("arpLatch") > 0.5f;
        arp.process (evIn, evOut, total, sampleRateHz, ppq, bpm, playing, ap);
    }

    const float one = value ("one");
    const float oneStart = lastOne < 0.0f ? one : lastOne;
    lastOne = one;
    size_t ev = 0;
    constexpr int sub = 128;

    for (int off = 0; off < total; off += sub)
    {
        const int n = juce::jmin (sub, total - off);
        const double subPpq = ppq + (double) off / sampleRateHz * bpm / 60.0;
        computeModulation (n, subPpq, bpm, playing);

        const float bend = synthParams.pitchBend, wheel = synthParams.modWheel;
        readParams ([this] (const char* id) { return value (id); }, synth, params, &synthParams, bpm);
        synthParams.pitchBend = bend; synthParams.modWheel = wheel;
        engine.getGranular().setFrozen (value ("freeze") > 0.5f);

        float* l = L + off; float* r = R + off;
        if (synth)
        {
            synthEngine.setMode (synthParams.voiceMode, synthParams.glide);
            int pos = off;
            while (ev < evOut.size() && evOut[ev].pos < off + n)
            {
                const auto& e = evOut[ev++];
                const int t = juce::jlimit (off, off + n, e.pos);
                if (t > pos) { synthEngine.render (L + pos, R + pos, t - pos, synthParams); pos = t; }
                if (e.on) { synthEngine.noteOn (e.note, e.vel); lastVelocity = e.vel; heardNotes[(size_t) (e.note & 127)] = (float) e.vel; }
                else { synthEngine.noteOff (e.note); heardNotes[(size_t) (e.note & 127)] = 0.0f; }
            }
            if (pos < off + n) synthEngine.render (L + pos, R + pos, off + n - pos, synthParams);
        }
        else
        {
            if (numCh == 1) std::copy (l, l + n, r);
            std::copy (l, l + n, dryL.begin()); std::copy (r, r + n, dryR.begin());
        }

        engine.process (l, r, n, params, scL ? scL + off : nullptr, scR ? scR + off : nullptr);

        if (! synth)
        {   // ONE = latency-compensated equal-power dry/wet
            const size_t D = delayLen;
            for (int i = 0; i < n; ++i)
            {
                const float o = oneStart + (one - oneStart) * (float) (off + i) / (float) total;
                const float w = std::sin (o * nw::kPi * 0.5f), d = std::cos (o * nw::kPi * 0.5f);
                float xl = dryL[(size_t) i], xr = dryR[(size_t) i];
                if (D > 0)
                {
                    std::swap (xl, delayL[delayPos]); std::swap (xr, delayR[delayPos]);
                    if (++delayPos >= D) delayPos = 0;
                }
                l[i] = nw::DroneEngine::softClip (l[i] * w + xl * d);
                r[i] = nw::DroneEngine::softClip (r[i] * w + xr * d);
            }
        }
        // output limiter: nothing leaves the plug-in above the fixed ceiling (after dry/wet, so the dry path is caught too)
        limiter.process (l, r, n);
        // the key detector listens to what comes OUT (detune, octaves, harmony, pitch shift, sample root and
        // pitchmap all included), not to the keys pressed: that is the key the sound is really in
        if (keyDet.isActive()) keyDet.push (l, r, n);
    }
    if (synth) activeVoices.store (synthEngine.activeVoices());
    limiterGain.store (std::min (limiterGain.load(), limiter.takeMinGain()));
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, total);

    if (const int lat = engine.getLatencySamples(); lat != reportedLatency)
    {
        reportedLatency = lat;
        delayLen = juce::jmin ((size_t) lat, delayL.size()); delayPos = 0;
        std::fill (delayL.begin(), delayL.end(), 0.0f); std::fill (delayR.begin(), delayR.end(), 0.0f);
        setLatencySamples (lat + limiter.getLatencySamples());   // the dry path only follows the engine
    }
    if (const juce::SpinLock::ScopedTryLockType lock (gateLock); lock.isLocked())
    {
        const auto& g = engine.getSpectral().getGateCurve();
        std::copy (g.begin(), g.end(), gateSnapshot.begin());
        const auto& lv = engine.getSpectral().getLevels();
        std::copy (lv.begin(), lv.end(), levelSnapshot.begin());
    }
}

void ProcessorBase::copyGateCurve (std::vector<float>& dst) const { const juce::SpinLock::ScopedLockType lock (gateLock); dst = gateSnapshot; }
void ProcessorBase::copyLevels (std::vector<float>& dst) const    { const juce::SpinLock::ScopedLockType lock (gateLock); dst = levelSnapshot; }

//==============================================================================
// A/B + randomise
void ProcessorBase::switchAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abCurrent) return;
    abStates[abCurrent] = apvts.copyState();
    if (! abStates[slot].isValid()) abStates[slot] = apvts.copyState();
    apvts.replaceState (abStates[slot].createCopy());
    abCurrent = slot;
    presets.syncFromState();
}

void ProcessorBase::copyABToOther() { abStates[1 - abCurrent] = apvts.copyState(); }

//==============================================================================
// Window locks
void ProcessorBase::setWindowLock (const juce::String& window, const juce::StringArray& ids, bool locked)
{
    auto locks = apvts.state.getOrCreateChildWithName ("LOCKS", nullptr);
    for (int i = locks.getNumChildren(); --i >= 0;)
        if (locks.getChild (i).getProperty ("name").toString() == window) locks.removeChild (i, nullptr);
    if (locked)
    {
        juce::ValueTree w ("W");
        w.setProperty ("name", window, nullptr);
        w.setProperty ("ids", ids.joinIntoString (","), nullptr);
        locks.appendChild (w, nullptr);
    }
}

bool ProcessorBase::isWindowLocked (const juce::String& window) const
{
    const auto locks = apvts.state.getChildWithName ("LOCKS");
    for (int i = 0; i < locks.getNumChildren(); ++i)
        if (locks.getChild (i).getProperty ("name").toString() == window) return true;
    return false;
}

juce::StringArray ProcessorBase::lockedWindows() const
{
    juce::StringArray r;
    const auto locks = apvts.state.getChildWithName ("LOCKS");
    for (int i = 0; i < locks.getNumChildren(); ++i) r.add (locks.getChild (i).getProperty ("name").toString());
    return r;
}

void ProcessorBase::clearLocks()
{
    auto locks = apvts.state.getChildWithName ("LOCKS");
    if (locks.isValid()) locks.removeAllChildren (nullptr);
}

//==============================================================================
// Copy / paste settings
juce::String ProcessorBase::copySettings (const juce::String& window, const juce::StringArray& ids) const
{
    juce::String t;
    t << "drONE settings v1\nplugin=" << (synth ? "drONE" : "drONE FX") << "\nwindow=" << window << "\n";
    for (int i = 0; i < numDefs; ++i)
    {
        const auto& d = paramDefs()[(size_t) i];
        if (paramByDef[(size_t) i] == nullptr) continue;
        if (! ids.isEmpty() && ! ids.contains (d.id)) continue;
        if (ids.isEmpty() && (juce::String (d.id) == "out" || juce::String (d.id) == "quality")) continue;
        t << d.id << "=" << juce::String (paramByDef[(size_t) i]->convertFrom0to1 (paramByDef[(size_t) i]->getValue()), 6) << "\n";
    }
    return t;
}

juce::String ProcessorBase::settingsWindow (const juce::String& text)
{
    if (! text.startsWith ("drONE settings v1")) return {};
    for (auto& line : juce::StringArray::fromLines (text))
        if (line.startsWith ("window=")) return line.fromFirstOccurrenceOf ("=", false, false);
    return {};
}

int ProcessorBase::pasteSettings (const juce::String& text, juce::String& windowOut, const juce::StringArray& onlyIds)
{
    if (! text.startsWith ("drONE settings v1")) return 0;
    int n = 0;
    for (auto& line : juce::StringArray::fromLines (text))
    {
        if (line.startsWith ("window=")) { windowOut = line.fromFirstOccurrenceOf ("=", false, false); continue; }
        if (line.startsWith ("plugin=") || ! line.containsChar ('=')) continue;
        const auto id = line.upToFirstOccurrenceOf ("=", false, false).trim();
        if (! onlyIds.isEmpty() && ! onlyIds.contains (id)) continue;
        if (auto* p = apvts.getParameter (id))
        {
            const float v = line.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
            ++n;
        }
    }
    return n;
}

void ProcessorBase::panic()
{
    keyboardState.allNotesOff (0);
    // done at the start of the next audio block, on the audio thread: not every plug-in wrapper (CLAP)
    // holds the callback lock while processing, so resetting from here could race with the audio
    panicPending.store (true, std::memory_order_release);
}

float ProcessorBase::getOutputLevel() const noexcept
{
    std::array<float, 512> buf {};
    readScope (buf.data(), (int) buf.size());
    double ss = 0.0;
    for (float v : buf) ss += (double) v * (double) v;
    const float db = juce::Decibels::gainToDecibels ((float) std::sqrt (ss / (double) buf.size()), -100.0f);
    return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
}

void ProcessorBase::randomise()
{
    juce::Random r;
    static const std::set<std::string> skip { "out", "one", "freeze", "infinite", "quality", "arpOn", "arpLatch", "chordMode", "voiceMode",
                                              "tuneFormant", "specFreeze", "duckSrc", "echoSync", "smpLoop", "smpRoot", "smpLevel", "glide",
                                              "macro1", "macro2", "macro3", "macro4", "bypGrain", "bypSpec", "bypSpace", "bypTape", "fftSize",
                                              "lfo1Sync", "lfo2Sync", "lfo3Sync", "lfo4Sync", "levelA" };
    auto set = [] (juce::RangedAudioParameter* p, float norm) { p->beginChangeGesture(); p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm)); p->endChangeGesture(); };
    juce::StringArray locked;   // every parameter of a locked window
    const auto locks = apvts.state.getChildWithName ("LOCKS");
    for (int i = 0; i < locks.getNumChildren(); ++i) locked.addTokens (locks.getChild (i).getProperty ("ids").toString(), ",", "");
    for (int i = 0; i < numDefs; ++i)
    {
        auto* p = paramByDef[(size_t) i];
        if (p == nullptr) continue;
        const auto& d = paramDefs()[(size_t) i];
        const std::string id (d.id);
        if (skip.count (id) || locked.contains (d.id)) continue;
        float n = 0.12f + 0.76f * r.nextFloat();
        if (id == "thresh") n = 0.4f * r.nextFloat();
        else if (id == "noise" || id == "tapeHiss" || id == "tapeCrackle") n = 0.0f;   // no noise floor: add it yourself if wanted
        else if (id == "blur" || id == "duck") n = r.nextFloat() < 0.5f ? 0.0f : 0.3f * r.nextFloat();
        else if (id == "tuneAmt" || id == "vowelAmt" || id == "echoMix" || id == "tapeWow" || id == "tapeSat") n = r.nextFloat() < 0.5f ? 0.0f : 0.6f * r.nextFloat();
        else if (id == "shiftHz") n = r.nextFloat() < 0.7f ? 0.5f : 0.4f + 0.2f * r.nextFloat();
        else if (id == "warp") n = r.nextFloat() < 0.7f ? toNorm (d, 1.0f) : n;
        else if (id == "hpf") n = 0.25f * r.nextFloat();
        else if (id == "lpf") n = 0.65f + 0.35f * r.nextFloat();
        else if (id == "transpose") { const int t[] { -12, 0, 0, 0, 7, 12 }; n = toNorm (d, (float) t[r.nextInt (6)]); }
        else if (id == "sustain") n = 0.3f + 0.7f * r.nextFloat();
        else if (id == "attack") n = 0.2f + 0.5f * r.nextFloat();
        else if (! d.choices.empty()) n = (float) r.nextInt ((int) d.choices.size()) / (float) juce::jmax (1, (int) d.choices.size() - 1);
        else if (d.isBool) continue;
        set (p, n);
    }
    apvts.state.setProperty ("presetName", "Random", nullptr);
    apvts.state.setProperty ("presetCategory", "Dice", nullptr);
    presets.sendChangeMessage();
}

//==============================================================================
// Samples
bool ProcessorBase::loadAudioFile (const juce::File& f)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (! reader) return false;
    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0));
    if (len < 64) return false;
    juce::AudioBuffer<float> b ((int) juce::jmax (1u, reader->numChannels), len);
    reader->read (&b, 0, len, 0, true, true);
    float pk = b.getMagnitude (0, len); const float gain = pk > 0 ? 0.8f / pk : 1.0f;

    sampleOverview.assign (400, 0.0f);
    for (int i = 0; i < len; ++i)
    {
        auto& o = sampleOverview[(size_t) ((int64_t) i * 400 / len)];
        o = juce::jmax (o, std::abs (b.getSample (0, i)) * gain);
    }
    sampleName = f.getFileNameWithoutExtension();
    samplePath = f;

    if (synth)
    {
        auto sd = std::make_unique<nw::SampleData>();
        sd->rate = reader->sampleRate; sd->name = sampleName.toStdString();
        sd->L.resize ((size_t) len); sd->R.resize ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            sd->L[(size_t) i] = b.getSample (0, i) * gain;
            sd->R[(size_t) i] = b.getSample (b.getNumChannels() > 1 ? 1 : 0, i) * gain;
        }
        synthEngine.setSample (sd.get());
        samples.push_back (std::move (sd));
        if (auto* p = apvts.getParameter ("smpLevel"); p && p->getValue() < 0.01f) p->setValueNotifyingHost (0.8f);
    }
    else
    {
        // resample to the session rate (linear) and hand the mono capture over to the audio thread
        const double ratio = reader->sampleRate / sampleRateHz;
        const int outLen = juce::jmin ((int) (len / ratio), (int) (sampleRateHz * 12.0));
        auto cap = std::make_unique<std::vector<float>> ((size_t) outLen);
        for (int i = 0; i < outLen; ++i)
        {
            const double sp = i * ratio; const int i0 = juce::jmin (len - 2, (int) sp); const float fr = (float) (sp - i0);
            float v = 0; for (int c = 0; c < b.getNumChannels(); ++c) v += b.getSample (c, i0) + (b.getSample (c, i0 + 1) - b.getSample (c, i0)) * fr;
            (*cap)[(size_t) i] = v / (float) b.getNumChannels() * gain;
        }
        pendingCapture.store (cap.get());
        captures.push_back (std::move (cap));
        if (auto* p = apvts.getParameter ("freeze")) p->setValueNotifyingHost (1.0f);
    }
    apvts.state.setProperty ("samplePath", samplePath.getFullPathName(), nullptr);
    return true;
}

void ProcessorBase::clearSample()
{
    if (synth) synthEngine.setSample (nullptr);
    sampleName = juce::String(); samplePath = juce::File(); sampleOverview.clear();
    apvts.state.removeProperty ("samplePath", nullptr);
}

//==============================================================================
void ProcessorBase::getStateInformation (juce::MemoryBlock& destData)
{
    auto st = apvts.copyState();
    st.setProperty ("version", 2, nullptr);
    if (lite) st.setProperty ("liteProgram", liteProgram.load(), nullptr);
    juce::StringArray map;
    for (int c = 0; c < 128; ++c)
        if (const int d = ccMap[(size_t) c].load(); d >= 0) map.add (juce::String (c) + ":" + paramDefs()[(size_t) d].id);
    st.setProperty ("midiMap", map.joinIntoString (","), nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, destData);
}

void ProcessorBase::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            for (auto& c : ccMap) c.store (-1);
            for (auto& item : juce::StringArray::fromTokens (tree.getProperty ("midiMap").toString(), ",", ""))
            {
                const int cc = item.upToFirstOccurrenceOf (":", false, false).getIntValue();
                const int d = defIndex (item.fromFirstOccurrenceOf (":", false, false).toStdString());
                if (juce::isPositiveAndBelow (cc, 128) && d >= 0) ccMap[(size_t) cc].store (d);
            }
            apvts.replaceState (tree);
            if (lite) setLiteProgram ((int) tree.getProperty ("liteProgram", 0));
            const juce::File sp (tree.getProperty ("samplePath").toString());
            juce::MessageManager::callAsync ([safe = juce::WeakReference<ProcessorBase> (this), sp]
            {
                if (! safe) return;
                safe->presets.syncFromState();
                if (sp.existsAsFile()) safe->loadAudioFile (sp);
            });
        }
}

juce::AudioProcessorEditor* ProcessorBase::createEditor() { if (lite) return new LiteEditor (*this); return new DroneEditor (*this); }
} // namespace drone

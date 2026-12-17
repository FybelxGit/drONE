#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <unordered_map>
#include "ParamDefs.h"
#include "PresetManager.h"
#include "LiteMorph.h"
#include "dsp/KeyDetector.h"
#include "dsp/Limiter.h"
#include "Series.h"

namespace drone
{
/** Shared processor for drONE (instrument) and drONE FX (effect). */
class ProcessorBase : public juce::AudioProcessor
{
public:
    explicit ProcessorBase (bool isSynth, bool isLite = false, Series look = Series::Analog);
    const bool lite;   // drONE Lite / drONE FX Lite: one knob, everything else follows it
    const Series series;   // the look of this binary: Analog, Ink or Mythic (sound and presets are identical)
    ~ProcessorBase() override;

    // ---- AudioProcessor ----
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return productName (series, synth, lite); }
    bool acceptsMidi() const override { return true; }   // FX: MIDI learn / CC control
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 60.0; }

    int getNumPrograms() override { return lite ? (int) liteCharacters (synth).size() : (int) presets.factory().size(); }
    int getCurrentProgram() override { return lite ? liteProgram.load() : juce::jmax (0, presets.getCurrentIndex()); }
    void setCurrentProgram (int i) override { if (lite) setLiteProgram (i); else presets.loadFactory (i); }
    void setLiteProgram (int i);
    std::atomic<int> liteProgram { 0 };
    juce::ChangeBroadcaster liteProgramChanged;
    const juce::String getProgramName (int i) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- shared state ----
    juce::UndoManager undo { 30000, 30 };
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    const bool synth;

    // ---- visual feedback ----
    int readGrains (uint32_t& readIndex, nw::GrainEvt* dst, int maxN) const { return engine.getGranular().readEvents (readIndex, dst, maxN); }
    void readScope (float* dst, int n) const { engine.readScope (dst, n); }
    void copyGateCurve (std::vector<float>& dst) const;
    void copyLevels (std::vector<float>& dst) const;
    int getFftSize() const { return engine.getSpectral().getFftSize(); }
    float getHead() const { return engine.getGranular().getHead(); }
    int getActiveVoices() const { return activeVoices.load(); }
    float getCpuLoad() const { return (float) (loadMeasurer.getLoadAsPercentage()); }

    // ---- keyboard + wheels (instrument) ----
    juce::MidiKeyboardState keyboardState;
    std::atomic<float> uiPitch { 0.0f }, uiMod { 0.0f };

    // ---- modulation ----
    static constexpr int kNumSources = 14;
    const std::vector<int>& getModTargets() const { return targets; }
    /** Current modulation offset (normalised) of a parameter, for the rings on the knobs. */
    float getModOffset (int defIdx) const { return defIdx >= 0 && defIdx < numDefs ? uiModOffset[(size_t) defIdx].load (std::memory_order_relaxed) : 0.0f; }
    /** Sum of |amount| routed to a parameter (ring range). */
    float getModDepth (int defIdx) const;
    float getSourceValue (int src) const { return src >= 0 && src < kNumSources ? uiSource[(size_t) src].load (std::memory_order_relaxed) : 0.0f; }
    /** Adds (or updates) a route source → parameter. Returns slot index or -1 when full. Message thread. */
    int addModRoute (int source, const juce::String& paramId, float amount);
    void removeModRoutes (const juce::String& paramId);

    // ---- MIDI learn ----
    void startMidiLearn (const juce::String& paramId) { learnDef.store (defIndex (paramId.toStdString())); }
    void cancelMidiLearn() { learnDef.store (-1); }
    bool isLearning (const juce::String& paramId) const { const int d = learnDef.load(); return d >= 0 && d == defIndex (paramId.toStdString()); }
    int getMappedCC (const juce::String& paramId) const;
    void clearMidiMapping (const juce::String& paramId);

    // ---- A/B, randomise ----
    int getABSlot() const { return abCurrent; }
    void switchAB (int slot);
    void copyABToOther();
    // ---- per-window dice locks: a locked window keeps its settings when the dice rolls (not when a preset is chosen).
    // Kept in the state as <LOCKS><W name=".." ids="a,b,c"/></LOCKS>, so they survive save/reload of the project.
    void setWindowLock (const juce::String& window, const juce::StringArray& ids, bool locked);
    bool isWindowLocked (const juce::String& window) const;
    juce::StringArray lockedWindows() const;
    void clearLocks();

    // ---- copy / paste settings between drONE instances (through the system clipboard text)
    /** "drONE settings" text with the real values of `ids` (all parameters if empty). */
    juce::String copySettings (const juce::String& window, const juce::StringArray& ids) const;
    /** applies a copied block; returns the number of parameters set (0: not a drONE block or for the other plug-in).
        `windowOut` gets the window name the block was copied from. Only `onlyIds` are applied if not empty. */
    int pasteSettings (const juce::String& text, juce::String& windowOut, const juce::StringArray& onlyIds = {});
    static juce::String settingsWindow (const juce::String& text);
    void randomise();
    /** Silence now: every voice, the arpeggiator, reverb, echo, tape, grain and spectral buffers are cleared,
        held keys are released. For the long drone tails (e.g. before choosing another preset). */
    void panic();
    /** output level for the UI, 0 (silence, -60 dBFS) .. 1 (0 dBFS), smoothed */
    float getOutputLevel() const noexcept;

    // ---- samples ----
    bool loadAudioFile (const juce::File& f);   // instrument: sample oscillator, FX: capture buffer
    juce::String getSampleName() const { return sampleName; }
    const std::vector<float>& getSampleOverview() const { return sampleOverview; }
    void clearSample();

    // ---- key detector (like Auto-Key): listens to the melody, finds key, scale and A4 tuning ----
    nw::KeyDetector& keyDetector() { return keyDet; }
    /** lowest output-limiter gain since the last call (1 = not limiting); for the LIMIT lamp */
    float takeLimiterGain() { return limiterGain.exchange (1.0f); }
    void setKeyDetect (bool on);
    /** sends the detected key, scale and A4 reference to the Pitchmap section */
    bool sendKeyToPitchmap();
    static int pitchmapScaleFor (int detectorScale);

private:
    struct KeyThread : juce::Thread
    {
        explicit KeyThread (nw::KeyDetector& k) : juce::Thread ("drONE key detector"), kd (k) {}
        void run() override { while (! threadShouldExit()) { if (kd.isActive()) kd.analyse(); wait (25); } }
        nw::KeyDetector& kd;
    };
    nw::KeyDetector keyDet;
    std::array<float, 128> heardNotes {};   // instrument: notes sounding now (velocity), for the key detector
    std::unique_ptr<KeyThread> keyThread;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (bool isSynth, bool isLite);
    std::vector<std::atomic<float>> liteStore;
    std::vector<std::unique_ptr<LiteMorph>> liteMorphs;
    std::atomic<float> liteZero { 0.0f };
    std::atomic<float>* liteAmount = nullptr;
    float liteSmoothed = -1.0f;
    static BusesProperties makeBuses (bool isSynth);
    float value (const char* id) const;
    void handleController (int cc, int value);
    void computeModulation (int n, double ppq, double bpm, bool playing);

    nw::DroneEngine engine;
    nw::Limiter limiter;   // fixed -1 dBFS ceiling, last stage of both plug-ins
    std::atomic<float> limiterGain { 1.0f };
    nw::DroneSynth synthEngine;
    nw::DroneParams params;
    nw::SynthParams synthParams;
    nw::Arp arp;

    int numDefs = 0;
    std::vector<std::atomic<float>*> rawByDef;
    std::vector<juce::RangedAudioParameter*> paramByDef;
    std::unordered_map<std::string, int> idToDef;
    std::vector<int> targets;
    std::array<std::atomic<float>*, kModSlots> modSrc {}, modDst {}, modAmt {};
    std::vector<float> modOffset;
    std::unique_ptr<std::atomic<float>[]> uiModOffset;
    std::array<std::atomic<float>, kNumSources> uiSource {};
    juce::AudioProcessLoadMeasurer loadMeasurer;
    nw::Lfo lfos[4];
    nw::RandomSource rnd;
    float lastVelocity = 0.0f;
    int lfoIdx[4][4] {}, macroIdx[4] {}, rndIdx[2] {};

    std::atomic<int> learnDef { -1 };
    std::array<std::atomic<int>, 128> ccMap {};

    std::vector<nw::NoteEvt> evIn, evOut;
    int maxBlock = 512;
    double sampleRateHz = 48000.0;
    std::vector<float> dryL, dryR, delayL, delayR, monoScratch;
    size_t delayPos = 0, delayLen = 0;
    int reportedLatency = -1;
    float lastOne = -1.0f, lastUiPitch = 0.0f, lastUiMod = 0.0f;
    std::atomic<int> activeVoices { 0 };
    std::atomic<bool> panicPending { false };

    mutable juce::SpinLock gateLock;
    std::vector<float> gateSnapshot, levelSnapshot;

    juce::ValueTree abStates[2];
    int abCurrent = 0;

    std::vector<std::unique_ptr<nw::SampleData>> samples;          // kept alive: the audio thread may still read old ones
    std::vector<std::unique_ptr<std::vector<float>>> captures;
    std::atomic<std::vector<float>*> pendingCapture { nullptr };
    juce::String sampleName;
    juce::File samplePath;
    std::vector<float> sampleOverview;

    JUCE_DECLARE_WEAK_REFERENCEABLE (ProcessorBase)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProcessorBase)
};

juce::String formatValue (const ParamDef& d, float v);
} // namespace drone

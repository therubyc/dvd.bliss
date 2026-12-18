#pragma once
#include "Engine.h"
#include "Era.h"
#include "FxRack.h"
#include "Rom.h"
#include "Sparkle.h"
#include "ChordMaps.h"
#include "MatrixPatches.h"
#include "PrintPads.h"
#include <limits>
#include <juce_audio_utils/juce_audio_utils.h>

class BlissProcessor final : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    BlissProcessor();
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "dvd.bliss"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    using State = juce::AudioProcessorValueTreeState;
    State state;
    juce::MidiKeyboardState keyboard;
    std::atomic<int> selectedStep {0};
    std::atomic<bool> hasRound {false};
    std::atomic<bool> hasSample {false};
    std::atomic<bool> readRequested {false};
    std::atomic<int> readStatus {0};
    std::array<std::atomic<float>, 5> resonanceDisplay {};
    std::array<std::atomic<float>, 64> sampleDisplay {};
    std::atomic<float> outputLevel {0.0f};

    static juce::String chordId(int chord, int voice);
    void set(const juce::String&, float);
    float get(const juce::String&) const;
    void loadPreset(int);
    void loadChordMap(int);
    std::array<std::uint64_t, 2> soundingKeys() const;
    std::atomic<int> chordRoot {-1};
    static juce::StringArray presetNames();
    static juce::String modRouteId(int slot, int field);
    static juce::String trackPointId(int point);
    static juce::String sweepId(int, bool laneB = false);
    void loadSweep(int, bool laneB = false);
    std::atomic<float> sweepPlayhead {0.0f};
    std::atomic<float> sweepValue {0.0f};
    std::atomic<float> driftPlayhead {0.0f};
    std::atomic<float> driftValue {.5f};
    std::array<std::atomic<float>, bliss::modRoutes> modMeter {};
    static juce::String presetDescription(int);
    bool print();
    bool printStab(int pad) { return stabPads.capture(pad, get("printWet") > .5f); }
    bool hasPad(int pad) const { return stabPads.has(pad); }
    void auditionPad(int pad) { stabPads.audition(pad); }
    std::atomic<int> arpeggiatedNote {-1};
    std::array<int, 5> heldKeys() const;
    bool importSample(const juce::File&);
    bool exportSample(const juce::File&);
    const bliss::VoiceCard& voiceCard(int i) const { return engine.card(i); }
    int voiceActivity(int i) const { return engine.cardActivity(i); }

    // Patch rom: 10 banks x 100. Bank 9 is the user bank.
    static bliss::Rom& rom();
    bool loadRomPatch(int bank, int number);
    bool burn(int number, const juce::String& name);
    int romBank() const;
    int romNumber() const;
    juce::String romLabel() const;
    juce::String romName() const;
    bliss::RomPatch capture(const juce::String& name) const;
    static bool isGlobal(const juce::String& id);
    void resetToDefaults();

    // COMBI: up to four parts. Part 1 is the edited patch, parts 2-4 play rom patches.
    static juce::String partId(int part, const char* field);
    // SEQ lanes: note (gate + transpose), velocity, mod. Playheads for the editor (-1 = stopped).
    static juce::String seqId(const juce::String& field, int step);
    std::array<std::atomic<int>, 3> seqPlayhead {};
    // Rebuilds the sound of parts 2-4 from their rom patches. Called on the message thread.
    void rebuildCombi();
    int partActivity(int part, int card) const
    {
        return part <= 1 ? engine.cardActivity(card) : partEngines[static_cast<std::size_t>(part - 2)].cardActivity(card);
    }

private:
    struct Sample
    {
        juce::AudioBuffer<float> audio;
        double rate = 48000.0, beats = 16.0;
        int root = 48;
    };
    struct Block
    {
        bliss::Controls c;
        bliss::SweepLane sweepA, sweepB;
        bool driftEnabled;
        float drawDepth, driftPitch, driftFeedback, driftMix;
        double barBeats = 4.0, barStart = 0.0;
        std::array<bliss::Chord, 4> chords;
        std::array<int, 4> pattern;
        std::array<float, 4> slotSweep;
        bliss::PlayMode playMode;
        int mode, fx, sampleMode, slice, arpOctaves;
        double arpBeats;
        float arpGate;
        bool padsOnly;
        double beatsPerSlot, bpm;
        bool bass, autoRead, stabs;
        float sampleLevel, sparkleLevel, sparkleSpan;
        bool sparkleScatter;
        bliss::FxSettings rack;
        struct Part
        {
            bool on = false;
            float level = 1.0f;
            int keyLo = 0, keyHi = 127, velLo = 1, velHi = 127, trans = 0;
        };
        bool seqOn = false;
        double seqBeats = .25;
        float seqGate = .55f, seqModDepth = 0.0f;
        int seqModTarget = 0;
        std::array<int, 3> seqLength {16, 16, 16};
        std::array<bool, bliss::seqSteps> seqStep {};
        std::array<int, bliss::seqSteps> seqNote {};
        std::array<float, bliss::seqSteps> seqVel {}, seqMod {};
        bool combi = false;
        std::array<Part, bliss::combiParts> parts {};
    };
    struct Round
    {
        juce::AudioBuffer<float> audio;
        int frames = 0, root = 48;
        double beats = 16.0;
    };

    static State::ParameterLayout layout();
    Block settings() const;
    void updateNotes(const Block&);
    void midi(const juce::MidiMessage&, const Block&);
    void updateArp(const Block&);
    void advance(int, const Block&);
    void record(float, float, float, float);
    void finishRound();
    void submit(Sample);
    void applyPending();
    void resetCapture();
    std::array<float, 2> effects(std::array<float, 2>, const Block&);
    std::array<float, 2> playback(const Block&);
    void releaseKeys();
    void publishKeys();
    std::array<std::atomic<std::uint64_t>, 2> publishedSounding {};
    std::atomic<unsigned> soundingVersion {0};
    double bChordAge = 1.0e6;

    bliss::Engine engine;
    std::array<bliss::Engine, bliss::combiParts - 1> partEngines;
    struct PartParams
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* patch = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* keyLo = nullptr;
        std::atomic<float>* keyHi = nullptr;
        std::atomic<float>* velLo = nullptr;
        std::atomic<float>* velHi = nullptr;
        std::atomic<float>* trans = nullptr;
    };
    std::array<PartParams, bliss::combiParts> partParams {};
    std::atomic<float>* combiParam = nullptr;
    // Part sounds: built on the message thread, picked up by the audio thread when it can take the lock.
    juce::SpinLock partLock;
    std::array<bliss::Controls, bliss::combiParts - 1> pendingPartControls {}, partControls {};
    std::array<int, bliss::combiParts - 1> builtPartPatch {-1, -1, -1};
    bool partControlsReady = false;
    bool combiWasOn = false;
    void playChord(const std::array<float, 128>& notes);
    void updateSeq(const Block&);
    struct SeqParams
    {
        std::array<std::atomic<float>*, bliss::seqSteps> step {}, note {}, vel {}, mod {};
        std::array<std::atomic<float>*, 3> length {};
        std::atomic<float>* on = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* gate = nullptr;
        std::atomic<float>* target = nullptr;
        std::atomic<float>* depth = nullptr;
    } seqParams;
    long long seqTick = std::numeric_limits<long long>::min();
    int seqNoteStep = 0, seqVelStep = 0, seqModStep = 0;
    bool seqOpen = false;
    float seqModLevel = 0.0f;
    template <typename Read>
    Block settingsWith(Read read) const;
    bool liveCombi = false;
    std::array<Block::Part, bliss::combiParts> liveParts {};
    std::array<int, bliss::combiParts - 1> seenPartPatch {-1, -1, -1};
    int partTail = 0;
    void handleAsyncUpdate() override { rebuildCombi(); }
    bliss::Sparkle sparkle;
    bliss::EraStage eraStage;
    bliss::FxRack fxRack;
    std::atomic<float>* ageParam = nullptr;
    std::atomic<float>* eraParam = nullptr;
    std::atomic<float>* engineParam = nullptr;
    std::array<std::atomic<float>*, 4> engineKnobParams {};
    PrintPads stabPads;
    bool padAudioAccess = false, arpOpened = false;
    unsigned reservedPadNotes = 0;
    long long arpTick = std::numeric_limits<long long>::min();
    int previousPlayMode = -1;
    std::uint64_t arpStep = 0;
    std::array<float, 128> held {};
    std::array<std::atomic<int>, 5> publishedKeys {};
    std::atomic<unsigned> keyVersion {0};
    std::array<unsigned, 128> order {};
    unsigned noteCounter = 0;
    std::array<int, 5> reference {};
    int sampleRoot = 48;
    long long captureCycle = -1;
    int root = -1, step = -1, noteStep = -1, patternMode = -1;
    double stabAge = 0.0, freePhase = 0.0, freeDriftPhase = 0.0, independentBeat = 0.0;
    float driftOutput = 0.0f;
    bool independentClockStarted = false;
    double rate = 48000.0, localBeat = 0.0, noteAge = 0.0, samplePos = 0.0, roundIndex = 0.0;
    float depthWet = 0.0f, fxPhase = 0.0f, fxLowL = 0.0f, fxLowR = 0.0f;
    bool sampleOn = false, oneShot = false, capturing = false, hostClock = false, stabCut = false;
    int delayHead = 0;
    juce::AudioBuffer<float> delay;
    std::array<Round, 2> rounds;
    int writing = 0, finished = 1;
    juce::SpinLock roundLock;
    juce::SpinLock sampleLock;
    Sample sample, pending, published;
    bool pendingReady = false;
    std::array<std::atomic<float>*, 84> params {};
    std::array<std::array<std::atomic<float>*, 3>, bliss::modRoutes> modParams {};
    std::array<std::atomic<float>*, bliss::trackingPoints> trackParams {};
    std::array<std::atomic<float>*, bliss::sweepPoints> sweepParams {}, driftParams {};
    std::array<std::array<std::atomic<float>*, 5>, 4> intervals {};
    std::array<std::atomic<float>*, 4> letters {}, amounts {};
};

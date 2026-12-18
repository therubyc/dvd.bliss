#pragma once
#include "MatrixEditor.h"

class BlissEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BlissEditor(BlissProcessor&);
    ~BlissEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    class Skin final : public juce::LookAndFeel_V4
    {
        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    void timerCallback() override;
    void updateTonePage();
    void showSweepPage(bool);
    void showMatrixPage(bool);
    void paintSweep(juce::Graphics&);
    void editSweep(juce::Point<float>, bool snap);
    void rememberCurve();
    void paintNotes(juce::Graphics&);
    void paintSynth(juce::Graphics&);
    void updateView();
    std::array<bliss::SweepCurve, 2> previousCurves {};
    std::array<bool, 2> curveRecall {};
    juce::Rectangle<float> sweepGraph() const;
    void slider(const char*, const juce::String&, bool horizontal = false);
    void choice(juce::ComboBox&, const char*, const juce::StringArray&);
    void toggle(juce::ToggleButton&, const char*);
    void learnVoicing(const std::array<int, 5>&);
    void chooseFile(bool exportFile);
    juce::Point<float> notePoint(int step, int voice) const;
    juce::Rectangle<float> slotRect(int step) const;
    juce::Rectangle<float> canvas() const;

    BlissProcessor& processor;
    Skin skin;
    juce::MidiKeyboardComponent keys;
    BlissMatrixEditor matrixEditor;
    juce::TextButton matrixTab {"MATRIX"}, synthTab {"SYNTH"}, voicingTab {"VOICING"};
    juce::TextButton chordSwitch {"CHORD OFF"}, extrasButton {"OPEN EXTRAS"};
    bool extrasOpen = false;
    int lastChordMode = 1;
    bool voicingPage = false;
    juce::ComboBox preset, chordMode, length, shape, motion, sweepSource, fx, sampleMode, wavePair, drawClockBox, division, gesture, filterCore, motifs, driftClockBox, driftDivisionBox, driftGesture, playModeBox, arpDivisionBox, arpOctavesBox;
    juce::TextButton read {"READ"}, print {"PRINT"}, load {"LOAD WAV"}, save {"EXPORT"}, audition {"PLAY C"}, learn {"LEARN VOICING"}, rackEdit {"MOD"}, sweepTab {"DRAW SWEEP"};
    juce::ToggleButton autoRead {"Auto Read"}, bass {"Bass"}, stabs {"Stabs"}, wet {"Print FX"}, rackCircuit {"Rack 24"}, drawEnabled {"Drawn curve"};
    juce::ComboBox chordMapBox, sparkleModeBox;
    juce::TextButton undoCurve {"UNDO / REDO"}, flatCurve {"FLAT"};
    juce::TextButton laneA {"A / CUTOFF"}, laneB {"B / MOD"};
    juce::ToggleButton driftEnabled {"Enable B"}, padsOnly {"Pads only"};
    juce::TextButton printStab {"PRINT STAB"};
    // Rack-module style patch rom, ERA and the global AGE knob.
    juce::ComboBox romBankBox, eraBox;
    juce::TextButton romPrevious {"<"}, romNext {">"}, burnButton {"BURN"};
    juce::Label romDisplay;
    juce::Slider ageSlider;
    juce::ToggleButton eraLock {"LOCK"};
    std::unique_ptr<BlissProcessor::State::SliderAttachment> ageAttachment;
    void stepRom(int bank, int number);
    void refreshRom();
    juce::String shownRom;
    std::array<juce::TextButton, 4> stabPads;
    int selectedPad = 0;
    struct Dial
    {
        juce::Slider control;
        juce::Label label;
        std::unique_ptr<BlissProcessor::State::SliderAttachment> attachment;
    };
    std::vector<std::unique_ptr<Dial>> dials;
    std::vector<std::unique_ptr<BlissProcessor::State::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<BlissProcessor::State::ButtonAttachment>> buttonAttachments;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String status;
    int dragVoice = -1, dragStep = -1, startNote = 0, selectedEdit = 0;
    bool auditioning = false, rackPage = false, sweepPage = false, editDrift = false, matrixPage = false;
    int previousDrawPoint = -1;
    float previousDrawValue = 0.0f;
    int learning = -1, stableTicks = 0;
    std::array<int, 5> observedKeys {};
};

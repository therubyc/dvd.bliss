#include "Editor.h"

namespace
{
using namespace juce;
const Colour shell {0xff11151b}, panel {0xff1a2129}, screen {0xff111a1d};
const Colour ink {0xffe6e9df}, soft {0xffa4afa8}, grid {0xff2e3e3d};
const Colour acid {0xffdcff8c}, mineral {0xff95dfd1}, amber {0xfff0a674};

Font mono(float size) { return Font(FontOptions(Font::getDefaultMonospacedFontName(), size, Font::plain)); }
void label(Graphics& g, Colour colour, float size, const String& text, Rectangle<int> area)
{
    g.setColour(colour);
    g.setFont(mono(size));
    g.drawText(text, area, Justification::centredLeft);
}

String intervalName(int value)
{
    if (value == -25)
        return "—";
    if (value == 0)
        return "R";
    return (value > 0 ? "+" : "") + String(value);
}
}

BlissEditor::BlissEditor(BlissProcessor& p)
    : AudioProcessorEditor(p), processor(p), keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard), matrixEditor(p)
{
    skin.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff242e36));
    skin.setColour(juce::ComboBox::outlineColourId, grid);
    skin.setColour(juce::ComboBox::textColourId, ink);
    skin.setColour(juce::ComboBox::arrowColourId, mineral);
    skin.setColour(juce::PopupMenu::backgroundColourId, panel);
    skin.setColour(juce::PopupMenu::textColourId, ink);
    skin.setColour(juce::PopupMenu::highlightedBackgroundColourId, grid);
    skin.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2c3a3b));
    skin.setColour(juce::TextButton::textColourOffId, ink);
    skin.setColour(juce::ToggleButton::textColourId, soft);
    skin.setColour(juce::ToggleButton::tickColourId, acid);
    skin.setColour(juce::ToggleButton::tickDisabledColourId, grid);
    skin.setColour(juce::Slider::textBoxTextColourId, mineral);
    skin.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    skin.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    skin.setColour(juce::Slider::trackColourId, mineral);
    skin.setColour(juce::Slider::thumbColourId, acid);
    setLookAndFeel(&skin);

    const auto names = BlissProcessor::presetNames();
    for (int i = 0; i < names.size(); ++i)
    {
        if (i == 6)
        {
            preset.addSeparator();
            preset.addSectionHeading("RACK 24");
        }
        if (i == 18)
        {
            preset.addSeparator();
            preset.addSectionHeading("SWEEP DECK");
        }
        if (i == 26)
        {
            preset.addSeparator();
            preset.addSectionHeading("DUAL SWEEP");
        }
        constexpr std::array<const char*, 5> categories {"MATRIX / ARPS", "MATRIX / MONO", "MATRIX / TEXTURES",
                                                         "MATRIX / KEYS & BRASS", "MATRIX / PADS"};
        constexpr std::array<int, 5> starts {30, 34, 38, 42, 45};
        for (std::size_t group = 0; group < starts.size(); ++group)
            if (i == starts[group])
            {
                preset.addSeparator();
                preset.addSectionHeading(categories[group]);
            }
        if (i == 48)
        {
            preset.addSeparator();
            preset.addSectionHeading("MATRIX / EXPRESSION");
        }
        if (i == 56)
        {
            preset.addSeparator();
            preset.addSectionHeading("90S / JUNGLE, UKG & PROG");
        }
        if (i == 62)
        {
            preset.addSeparator();
            preset.addSectionHeading("SPARKLE");
        }
        preset.addItem(names[i], i + 1);
    }
    preset.setTextWhenNothingSelected("Choose preset");
    preset.onChange = [this]
    {
        if (preset.getSelectedId() > 0)
        {
            processor.loadPreset(preset.getSelectedItemIndex());
            processor.state.state.removeProperty("romBank", nullptr);
            processor.state.state.removeProperty("romNumber", nullptr);
            refreshRom();
            curveRecall.fill(false);
            const auto description = BlissProcessor::presetDescription(preset.getSelectedItemIndex());
            status = description.isEmpty() ? preset.getText() + " loaded" : description;
            updateTonePage();
            updateView();
        }
    };
    addAndMakeVisible(preset);
    for (int bank = 0; bank < bliss::romBanks; ++bank)
        romBankBox.addItem(juce::String(bank) + " " + bliss::romBankNames[static_cast<std::size_t>(bank)], bank + 1);
    romBankBox.setTextWhenNothingSelected("BANK");
    romBankBox.onChange = [this]
    {
        if (romBankBox.getSelectedId() > 0 && romBankBox.getSelectedId() - 1 != processor.romBank())
            stepRom(romBankBox.getSelectedId() - 1, 0);
    };
    romPrevious.onClick = [this] { stepRom(processor.romBank(), (processor.romNumber() + bliss::romPatches - 1) % bliss::romPatches); };
    romNext.onClick = [this] { stepRom(processor.romBank(), (processor.romNumber() + 1) % bliss::romPatches); };
    burnButton.onClick = [this]
    {
        // Burn into the user bank: the first empty slot, or the current slot when it is already a user patch.
        int slot = processor.romBank() == bliss::userBank ? processor.romNumber() : -1;
        for (int n = 0; slot < 0 && n < bliss::romPatches; ++n)
            if (BlissProcessor::rom().at(bliss::userBank, n).empty())
                slot = n;
        if (slot < 0)
            slot = 0;
        const auto previous = BlissProcessor::rom().at(bliss::userBank, slot);
        auto name = processor.romName();
        if (processor.romBank() != bliss::userBank)
            name = "User " + juce::String(slot).paddedLeft('0', 3);
        status = processor.burn(slot, previous.empty() ? name : previous.name)
            ? "Burned to user bank 9 / " + juce::String(slot).paddedLeft('0', 3)
            : "Could not write the user bank";
        refreshRom();
        repaint();
    };
    romDisplay.setFont(mono(13.0f));
    romDisplay.setColour(juce::Label::textColourId, acid);
    romDisplay.setColour(juce::Label::backgroundColourId, juce::Colour(0xff0b1012));
    romDisplay.setColour(juce::Label::outlineColourId, grid);
    romDisplay.setJustificationType(juce::Justification::centredLeft);
    for (auto* component : std::initializer_list<juce::Component*> {&romBankBox, &romPrevious, &romNext, &burnButton, &romDisplay})
        addAndMakeVisible(component);
    choice(eraBox, "era", {"82", "91", "98"});
    eraBox.setTooltip("ERA: 82 analog board, 91 hybrid rom, 98 workstation");
    toggle(eraLock, "eraLock");
    ageSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    ageSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    ageSlider.setTooltip("AGE: how worn every voice card is (global, not stored in patches)");
    addAndMakeVisible(ageSlider);
    ageAttachment = std::make_unique<BlissProcessor::State::SliderAttachment>(processor.state, "age", ageSlider);
    refreshRom();
    choice(chordMode, "mode", {"Off", "Clock", "Per Note"});
    choice(length, "slotLength", {"1 Beat", "2 Beats", "1 Bar"});
    choice(shape, "filter", {"Open", "Hollow", "Formant"});
    choice(motion, "motionType", {"Slow Drift", "Key-on Bloom", "Offset Pulses"});
    choice(sweepSource, "sweepSource", {"Chord Lane", "Manual", "Envelope", "Tempo LFO"});
    choice(fx, "fx", {"Rack Chorus", "Dub Room", "Glass Bloom"});
    choice(sampleMode, "sampleMode", {"Off", "Loop", "Stab", "Layer"});
    choice(playModeBox, "playMode", {"Poly", "Mono", "Arp up", "Arp down", "Arp pendulum"});
    choice(arpDivisionBox, "arpDivision", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4"});
    choice(arpOctavesBox, "arpOctaves", {"1 oct", "2 oct", "3 oct"});
    toggle(padsOnly, "padsOnly");
    choice(wavePair, "pair", {"Saw + Pulse", "Saw + Saw", "Pulse + Pulse", "Triangle + Pulse",
                              "Saw + Square", "Pulse + Saw", "Drawbar Organ", "Harmonic Scan"});
    choice(drawClockBox, "drawClock", {"MIDI / ms", "MIDI / beats", "Chord step", "Chord round", "Host grid", "Free / Hz", "B onset"});
    choice(division, "drawDivision", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/2", "1 bar", "2 bars", "4 bars"});
    choice(gesture, "drawShape", {"Smooth", "Linear", "Steps", "Reverse", "Ping Pong", "Bounce x3"});
    choice(driftClockBox, "driftClock", {"MIDI / ms", "MIDI / beats", "Chord step", "Chord round", "Host grid", "Free / Hz", "B onset"});
    choice(driftDivisionBox, "driftDivision", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/2", "1 bar", "2 bars", "4 bars"});
    choice(driftGesture, "driftShape", {"Smooth", "Linear", "Steps", "Reverse", "Ping Pong", "Bounce x3"});
    choice(filterCore, "core", {"Legacy", "Low-pass 12 dB", "Low-pass 24 dB", "Band-pass", "High-pass",
                               "Notch", "LP / BP / HP", "Comb +", "Comb -", "Phase 6", "Dual peaks"});
    motifs.addItemList({"Fast Close", "Double Hit", "Ringing Fall", "Open and Dip",
                        "Ratchet", "Swell", "Recoil", "Asymmetric",
                        "Slow Bloom", "Gate Accent", "Prog Tide", "UKG Snap"}, 1);
    motifs.setTextWhenNothingSelected("Load curve");
    motifs.onChange = [this]
    {
        if (motifs.getSelectedId() > 0)
        {
            rememberCurve();
            const auto motif = motifs.getSelectedItemIndex();
            processor.loadSweep(motif, editDrift);
            if (motif == 9)
                processor.set(editDrift ? "driftShape" : "drawShape", static_cast<float>(bliss::SweepShape::steps));
            else if (motif >= 8)
                processor.set(editDrift ? "driftShape" : "drawShape", static_cast<float>(bliss::SweepShape::smooth));
            motifs.setSelectedId(0, juce::dontSendNotification);
        }
    };
    addAndMakeVisible(motifs);
    chordMapBox.setTextWhenNothingSelected("Load chord map");
    for (std::size_t i = 0; i < bliss::chordMaps.size(); ++i)
        chordMapBox.addItem(bliss::chordMaps[i].name, static_cast<int>(i + 1));
    chordMapBox.onChange = [this]
    {
        const auto id = chordMapBox.getSelectedId();
        if (id > 0)
        {
            processor.loadChordMap(id - 1);
            status = bliss::chordMaps[static_cast<std::size_t>(id - 1)].lesson;
            chordMapBox.setSelectedId(0, juce::dontSendNotification);
        }
    };
    addAndMakeVisible(chordMapBox);
    choice(sparkleModeBox, "sparkleMode", {"Octave", "Scatter"});
    addAndMakeVisible(undoCurve);
    addAndMakeVisible(flatCurve);
    undoCurve.setEnabled(false);
    undoCurve.onClick = [this]
    {
        if (!curveRecall[editDrift])
            return;
        auto& snapshot = previousCurves[editDrift];
        for (int i = 0; i < bliss::sweepPoints; ++i)
        {
            const auto id = BlissProcessor::sweepId(i, editDrift);
            const auto current = processor.get(id);
            processor.set(id, snapshot[static_cast<std::size_t>(i)]);
            snapshot[static_cast<std::size_t>(i)] = current;
        }
    };
    flatCurve.onClick = [this]
    {
        rememberCurve();
        for (int i = 0; i < bliss::sweepPoints; ++i)
            processor.set(BlissProcessor::sweepId(i, editDrift), editDrift ? .5f : 0.0f);
    };
    toggle(drawEnabled, "drawOn");
    toggle(driftEnabled, "driftOn");
    drawEnabled.setButtonText("Enable A");
    toggle(rackCircuit, "rack");
    rackCircuit.setButtonText("DCOs");
    toggle(autoRead, "autoRead"); toggle(bass, "bass"); toggle(stabs, "stabs"); toggle(wet, "printWet");

    slider("pulse", "PULSE"); slider("drive", "DRIVE"); slider("drift", "DRIFT"); slider("texture", "TEXTURE");
    slider("attack", "ATTACK"); slider("release", "RELEASE"); slider("motion", "MOTION"); slider("bpm", "BPM");
    slider("sweep", "SWEEP"); slider("cutoff", "CUTOFF"); slider("end", "END");
    slider("res", "RES"); slider("speed", "TIME"); slider("curve", "CURVE");
    slider("readLevel", "LEVEL"); slider("follow", "FOLLOW"); slider("decay", "DECAY");
    slider("depth", "DEPTH"); slider("sampleLevel", "MIX");
    slider("selected", "STEP SWEEP", true);
    slider("balance", "DCO MIX"); slider("tune", "B SEMI"); slider("detune", "B CENT");
    slider("pwm", "LFO>PWM"); slider("lfoRate", "LFO Hz"); slider("filterLfo", "LFO>VCF");
    slider("envAmount", "ENV>VCF"); slider("envTime", "ENV TIME"); slider("keyTrack", "KEY>VCF");

    slider("drawTime", "SPAN ms"); slider("drawRate", "FREE Hz"); slider("drawDepth", "AMOUNT");
    slider("drawSlew", "SLEW ms"); slider("feedback", "FEEDBACK"); slider("filterMix", "FILTER MIX");
    slider("gateMs", "GATE ms");
    slider("driftTime", "SPAN ms"); slider("driftRate", "FREE Hz");
    slider("driftPitch", "COMB st"); slider("driftFeedback", "TO FB"); slider("driftMix", "TO MIX");
    slider("arpGate", "ARP GATE"); slider("noiseMix", "NOISE"); slider("ringMix", "RING");
    slider("sparkleMix", "AMOUNT"); slider("sparkleTime", "SIZE ms");
    slider("ampDecay", "DECAY"); slider("ampSustain", "SUSTAIN");
    for (int i = 0; i < static_cast<int>(stabPads.size()); ++i)
    {
        auto& pad = stabPads[static_cast<std::size_t>(i)];
        pad.onClick = [this, i]
        {
            selectedPad = i;
            processor.auditionPad(i);
            status = "Pad " + juce::String(i + 1) + " selected";
        };
        addAndMakeVisible(pad);
    }
    printStab.onClick = [this]
    {
        if (processor.printStab(selectedPad))
        {
            processor.auditionPad(selectedPad);
            status = "Last hit printed to pad " + juce::String(selectedPad + 1);
        }
        else
            status = "Play a stab first, then print it to the selected pad";
    };
    addAndMakeVisible(printStab);
    laneA.onClick = [this] { editDrift = false; showSweepPage(true); };
    laneB.onClick = [this] { editDrift = true; showSweepPage(true); };
    synthTab.onClick = [this] { showMatrixPage(false); };
    voicingTab.onClick = [this]
    {
        sweepPage = matrixPage = false;
        voicingPage = true;
        updateView();
    };
    sweepTab.onClick = [this] { showSweepPage(true); };
    matrixTab.onClick = [this] { showMatrixPage(true); };
    chordSwitch.onClick = [this]
    {
        const auto mode = static_cast<int>(processor.get("mode"));
        if (mode > 0) lastChordMode = mode;
        processor.set("mode", static_cast<float>(mode > 0 ? 0 : lastChordMode));
        updateView();
    };
    extrasButton.onClick = [this]
    {
        extrasOpen = !extrasOpen;
        setSize(1104, extrasOpen ? 829 : 558);
        updateView();
    };
    for (auto* button : {&synthTab, &voicingTab, &matrixTab, &chordSwitch, &extrasButton})
        addAndMakeVisible(*button);
    addChildComponent(matrixEditor);
    for (auto* button : {&read, &print, &load, &save, &audition, &learn, &rackEdit, &sweepTab, &laneA, &laneB})
        addAndMakeVisible(*button);
    read.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff334832));
    print.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff41382f));
    audition.setClickingTogglesState(true);
    audition.onClick = [this]
    {
        auditioning = audition.getToggleState();
        if (auditioning)
            processor.keyboard.noteOn(1, 48, 0.9f);
        else
            processor.keyboard.noteOff(1, 48, 0.0f);
        audition.setButtonText(auditioning ? "RELEASE C" : "PLAY C");
    };
    read.onClick = [this] { processor.readRequested = true; };
    print.onClick = [this]
    {
        status = processor.print() ? "Round printed to sample memory" : "Play through one complete four-step round";
    };
    learn.onClick = [this]
    {
        if (learning >= 0)
        {
            learning = -1;
            learn.setButtonText("LEARN VOICING");
            status = "Voicing capture cancelled";
            return;
        }
        learning = static_cast<int>(processor.get("slot" + juce::String(selectedEdit + 1)));
        auto held = processor.heldKeys();
        if (held[0] >= 0)
        {
            learnVoicing(held);
            return;
        }
        observedKeys.fill(-1);
        stableTicks = 0;
        learn.setButtonText("CANCEL LEARN");
        status = "Play and hold up to five notes to replace the selected voicing";
    };
    rackEdit.onClick = [this] { rackPage = !rackPage; updateTonePage(); };
    load.onClick = [this] { chooseFile(false); };
    save.onClick = [this] { chooseFile(true); };

    addAndMakeVisible(keys);
    keys.setAvailableRange(36, 84);
    keys.setLowestVisibleKey(36);
    keys.setKeyWidth(23.0f);
    keys.setOctaveForMiddleC(4);
    keys.setColour(juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour(0xffc7ccc1));
    keys.setColour(juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour(0xff222a2e));
    keys.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour(0xa6c8ef75));
    status = "Play C or send MIDI to hear the current patch";
    setSize(1104, 558);
    updateView();
    updateTonePage();
    startTimerHz(30);
}

BlissEditor::~BlissEditor()
{
    if (auditioning)
        processor.keyboard.noteOff(1, 48, 0.0f);
    if (dragVoice >= 0)
    {
        const auto id = BlissProcessor::chordId(dragStep, dragVoice);
        processor.state.getParameter(id)->endChangeGesture();
    }
    setLookAndFeel(nullptr);
}

void BlissEditor::stepRom(int bank, int number)
{
    processor.loadRomPatch(bank, number);
    curveRecall.fill(false);
    preset.setSelectedId(0, juce::dontSendNotification);
    status = processor.romLabel() + "  " + processor.romName();
    refreshRom();
    updateTonePage();
    updateView();
}

void BlissEditor::refreshRom()
{
    const bool used = processor.state.state.hasProperty("romBank");
    const auto text = used ? juce::String(processor.romNumber()).paddedLeft('0', 3) + "  " + processor.romName().toUpperCase()
                           : juce::String("INIT");
    if (text != shownRom)
    {
        shownRom = text;
        romDisplay.setText(text, juce::dontSendNotification);
    }
    romBankBox.setSelectedId(used ? processor.romBank() + 1 : 0, juce::dontSendNotification);
}

void BlissEditor::choice(juce::ComboBox& box, const char* id, const juce::StringArray& items)
{
    box.addItemList(items, 1);
    addAndMakeVisible(box);
    comboAttachments.push_back(std::make_unique<BlissProcessor::State::ComboBoxAttachment>(processor.state, id, box));
}

void BlissEditor::toggle(juce::ToggleButton& button, const char* id)
{
    addAndMakeVisible(button);
    buttonAttachments.push_back(std::make_unique<BlissProcessor::State::ButtonAttachment>(processor.state, id, button));
}

void BlissEditor::slider(const char* id, const juce::String& name, bool horizontal)
{
    auto dial = std::make_unique<Dial>();
    dial->control.setSliderStyle(horizontal ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag);
    dial->control.setTextBoxStyle(horizontal ? juce::Slider::TextBoxRight : juce::Slider::TextBoxBelow, false, 53, 14);
    dial->control.setNumDecimalPlacesToDisplay(name == "BPM" || name == "START" || name == "END" ? 0 : 2);
    if (name == "CUTOFF" || name == "END")
        dial->control.setTextValueSuffix(" Hz");
    if (name == "ATTACK" || name == "RELEASE" || name == "TIME" || name == "DECAY")
        dial->control.setTextValueSuffix(" s");
    dial->label.setText(name, juce::dontSendNotification);
    dial->label.setFont(mono(11.5f));
    dial->label.setColour(juce::Label::textColourId, soft);
    dial->label.setJustificationType(horizontal ? juce::Justification::centredLeft : juce::Justification::centred);
    addAndMakeVisible(dial->control);
    addAndMakeVisible(dial->label);
    const auto parameter = horizontal ? juce::String("sweep1") : juce::String(id);
    dial->attachment = std::make_unique<BlissProcessor::State::SliderAttachment>(processor.state, parameter, dial->control);
    if (name == "CUTOFF" || name == "END")
    {
        dial->control.textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value)) + " Hz"; };
        dial->control.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 16);
    }
    dials.push_back(std::move(dial));
}

void BlissEditor::learnVoicing(const std::array<int, 5>& pitches)
{
    if (learning < 0 || pitches[0] < 0)
        return;
    for (std::size_t i = 0; i < pitches.size(); ++i)
    {
        int interval = pitches[i] < 0 ? -25 : pitches[i] - pitches[0];
        while (interval > 28)
            interval -= 12;
        processor.set(BlissProcessor::chordId(learning, static_cast<int>(i)), static_cast<float>(interval));
    }
    const auto letter = juce::String::charToString(static_cast<juce::juce_wchar>('A' + learning));
    learning = -1;
    learn.setButtonText("LEARN VOICING");
    status = "Voicing " + letter + " learned relative to its lowest note";
}

void BlissEditor::chooseFile(bool exporting)
{
    if (exporting && !processor.hasSample)
    {
        status = "Print or load a WAV before exporting";
        return;
    }
    auto location = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    if (exporting)
        location = location.getChildFile("dvd.bliss-print.wav");
    chooser = std::make_unique<juce::FileChooser>(exporting ? "Export printed audio" : "Load sample (up to 24 seconds)", location, "*.wav");
    const int flags = exporting ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                : juce::FileBrowserComponent::openMode;
    chooser->launchAsync(flags | juce::FileBrowserComponent::canSelectFiles,
        [weak = juce::Component::SafePointer<BlissEditor>(this), exporting](const juce::FileChooser& result)
        {
            if (weak == nullptr || result.getResult() == juce::File())
                return;
            const auto path = exporting ? result.getResult().withFileExtension(".wav") : result.getResult();
            if (exporting)
                weak->status = weak->processor.exportSample(path) ? "WAV exported" : "WAV could not be written";
            else
                weak->status = weak->processor.importSample(path) ? "WAV loaded into sample memory" : "Could not load WAV. Limit is 24 seconds.";
        });
}

void BlissEditor::Skin::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                        float proportion, float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                  static_cast<float>(w), static_cast<float>(h)).reduced(3.0f);
    const auto centre = r.getCentre();
    const float radius = std::min(r.getWidth(), r.getHeight()) * 0.46f;
    const auto dial = juce::Rectangle<float>(radius * 1.65f, radius * 1.65f).withCentre(centre);
    const float angle = bliss::mix(start, end, proportion);
    g.setColour(juce::Colour(0xff0f151c));
    g.fillEllipse(dial);
    g.setColour(juce::Colour(0xff37444a));
    g.drawEllipse(dial, 1.0f);
    juce::Path track, live;
    track.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, start, end, true);
    live.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, start, angle, true);
    g.strokePath(track, juce::PathStrokeType(2.0f));
    g.setColour(mineral);
    g.strokePath(live, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const auto polar = [=](float length) { return centre + juce::Point<float>(std::sin(angle) * length, -std::cos(angle) * length); };
    g.setColour(acid);
    g.drawLine({polar(radius * 0.36f), polar(radius * 0.67f)}, 1.6f);
}

juce::Rectangle<float> BlissEditor::canvas() const { return {264.0f, 115.0f, 562.0f, 291.0f}; }

juce::Rectangle<float> BlissEditor::slotRect(int step) const
{
    return {282.0f + 134.0f * static_cast<float>(step), 129.0f, 122.0f, 36.0f};
}

juce::Point<float> BlissEditor::notePoint(int step, int voice) const
{
    const int letter = static_cast<int>(processor.get("slot" + juce::String(step + 1)));
    const float note = processor.get(BlissProcessor::chordId(letter, voice));
    return {slotRect(step).getCentreX() + 15.0f * static_cast<float>(voice - 2),
            note < -24.0f ? 361.0f : 341.0f - (note + 24.0f) * 2.85f};
}

void BlissEditor::paintNotes(juce::Graphics& g)
{
    const auto notes = processor.soundingKeys();
    juce::StringArray active;
    for (int n = 0; n < 128; ++n)
        if ((notes[static_cast<std::size_t>(n / 64)] & (std::uint64_t {1} << (n % 64))) != 0)
            active.add(juce::MidiMessage::getMidiNoteName(n, false, true, 4));
    juce::String playing = active.isEmpty() ? "PLAY A NOTE" : "NOTES  " + active.joinIntoString("  ");
    label(g, active.isEmpty() ? soft : acid, 13, playing, {194, 9, 196, 21});

    if (processor.get("mode") < .5f || processor.get("playMode") == 1.0f)
        return;

    const int rootInput = processor.chordRoot.load(std::memory_order_relaxed);
    const int tonic = rootInput < 0 ? 60 : rootInput;
    const int step = std::clamp(processor.selectedStep.load(), 0, 3);
    const int next = (step + 1) % 4;
    const auto letterAt = [this](int slot) { return static_cast<int>(processor.get("slot" + juce::String(slot + 1))); };
    const int current = letterAt(step), following = letterAt(next);
    const auto voiceAt = [this](int letter, int voice)
    {
        return static_cast<int>(processor.get(BlissProcessor::chordId(letter, voice)));
    };
    const bliss::ChordMap* match = nullptr;
    for (const auto& map : bliss::chordMaps)
    {
        bool equal = true;
        for (int letter = 0; letter < 2; ++letter)
            for (int voice = 0; voice < 5; ++voice)
                equal = equal && voiceAt(letter, voice)
                    == map.voicings[static_cast<std::size_t>(letter)][static_cast<std::size_t>(voice)];
        if (equal)
        {
            match = &map;
            break;
        }
    }
    const auto chordName = [&](int letter)
    {
        juce::String title = juce::String::charToString(static_cast<juce::juce_wchar>('A' + letter));
        if (match != nullptr && letter < 2)
        {
            const auto idx = static_cast<std::size_t>(letter);
            const int pitch = (tonic + match->roots[idx] + 12) % 12;
            title += " " + juce::MidiMessage::getMidiNoteName(pitch, false, false, 4)
                   + match->qualities[idx];
        }
        return title;
    };
    const bool bassOn = processor.get("bass") > .5f;
    juce::StringArray voices;
    for (int i = bassOn ? 0 : 1; i < 5; ++i)
    {
        const auto start = voiceAt(current, i), finish = voiceAt(following, i);
        const auto noteName = [tonic](int semitones)
        {
            const int midi = tonic + semitones;
            return semitones < -24 || midi < 0 || midi > 127
                ? juce::String("-") : juce::MidiMessage::getMidiNoteName(midi, false, true, 4);
        };
        if (start >= -24 || finish >= -24)
            voices.add(start == finish ? noteName(start) + "=" : noteName(start) + ">" + noteName(finish));
    }
    label(g, ink, 11, chordName(current) + "  >  " + chordName(following)
          + (bassOn ? "" : "   /   BASS OFF") + (rootInput < 0 ? "   /   C REFERENCE" : ""),
          {194, 30, 468, 17});
    label(g, mineral, 11, "VOICES  " + voices.joinIntoString("  "), {194, 47, 468, 18});
    if (match != nullptr && voicingPage)
        label(g, amber, 11, match->lesson, {282, 362, 529, 18});
}

void BlissEditor::paintSynth(juce::Graphics& g)
{
    const juce::Rectangle<int> voice {281, 128, 526, 122};
    g.setColour(panel);
    g.fillRect(voice);
    label(g, ink, 12, "VOICE SIGNAL", {293, 133, 178, 21});
    const auto text = wavePair.isVisible() ? wavePair.getText() : juce::String("Classic saw / pulse");
    label(g, soft, 12, text, {516, 133, 280, 21});
    const int pair = wavePair.isVisible() ? static_cast<int>(processor.get("pair")) : 0;
    const auto pulseWidth = std::clamp(processor.get("pulse"), .12f, .88f);
    const auto waveName = [&](int oscillator)
    {
        if (pair == 6) return juce::String("DRAWBAR");
        if (oscillator == 0)
            return juce::String(pair == 3 ? "TRIANGLE" : pair == 2 || pair == 5 ? "PULSE" : "SAW");
        if (pair == 7) return juce::String("HARMONIC SCAN");
        return juce::String(pair == 1 || pair == 5 ? "SAW" : pair == 4 ? "SQUARE" : "PULSE");
    };
    for (int oscillator = 0; oscillator < 2; ++oscillator)
    {
        const int x = 293 + oscillator * 256;
        const auto wave = waveName(oscillator);
        g.setColour(screen);
        g.fillRect(x, 164, 244, 56);
        g.setColour(grid);
        g.drawHorizontalLine(192, static_cast<float>(x), static_cast<float>(x+244));
        juce::Path trace;
        for (int i = 0; i < 228; ++i)
        {
            const float p = static_cast<float>(i % 76) / 76.0f;
            float y = p * 2.0f - 1.0f;
            if (wave == "TRIANGLE") y = 1.0f - 4.0f * std::abs(p - .5f);
            if (wave == "SQUARE" || wave == "PULSE")
                y = p < (wave == "SQUARE" ? .5f : pulseWidth) ? 1.0f : -1.0f;
            if (wave == "DRAWBAR" || wave == "HARMONIC SCAN")
                y = .68f * std::sin(bliss::circle * p) + .27f * std::sin(3.0f * bliss::circle * p);
            if (i == 0) trace.startNewSubPath(static_cast<float>(x + 8), 192.0f - 18.0f * y);
            else trace.lineTo(static_cast<float>(x + 8 + i), 192.0f - 18.0f * y);
        }
        g.setColour(oscillator == 0 ? ink : mineral);
        g.strokePath(trace, juce::PathStrokeType(1.25f));
        label(g, soft, 10.0f, juce::String(oscillator == 0 ? "DCO A / " : "DCO B / ") + wave, {x, 223, 242, 18});
    }
    label(g, ink, 12, "AMP ENVELOPE", {292, 263, 225, 21});
    const float sustain = processor.get("ampSustain");
    const auto len = [&](const char* id) { return 12.0f + 32.0f * std::sqrt(processor.get(id)); };
    const float rise = 571.0f + len("attack");
    const float fall = rise + len("ampDecay");
    const float level = 282.0f - 21.0f * sustain;
    juce::Path envelope;
    envelope.startNewSubPath(571, 282);
    envelope.lineTo(rise, 261); envelope.lineTo(fall, level);
    envelope.lineTo(fall + 30.0f, level);
    envelope.lineTo(std::min(798.0f, fall + 30.0f + len("release")), 282);
    g.setColour(mineral);
    g.strokePath(envelope, juce::PathStrokeType(1.25f));
    label(g, soft, 10, processor.get("mode") > .5f ? "CHORD VOICING ACTIVE" : "DIRECT MIDI  /  CHORD VOICING OPTIONAL",
          {291, 384, 490, 17});
}

void BlissEditor::paint(juce::Graphics& g)
{
    g.fillAll(shell);
    g.setColour(juce::Colour(0xff202932));
    g.fillRect(0, 0, getWidth(), 74);
    g.setColour(juce::Colour(0xff3d4d53));
    g.drawHorizontalLine(73, 0, static_cast<float>(getWidth()));
    g.setColour(acid);
    g.setFont(juce::Font(juce::FontOptions(31.0f, juce::Font::bold)));
    g.drawText("dvd.bliss", juce::Rectangle<int>(26, 13, 184, 45), juce::Justification::centredLeft);
    paintNotes(g);
    label(g, soft, 11, "PRESET", {824, 12, 118, 15});
    label(g, soft, 11, "AGE", {398, 12, 30, 15});
    label(g, soft, 11, "ERA", {556, 12, 30, 15});

    for (const auto bounds : {juce::Rectangle<float>(22, 94, 224, 341), juce::Rectangle<float>(844, 94, 238, 341),
                              juce::Rectangle<float>(22, 453, 1060, 130)})
    {
        g.setColour(panel);
        g.fillRoundedRectangle(bounds, 6);
        g.setColour(grid);
        g.drawRoundedRectangle(bounds, 6, 1);
    }
    label(g, ink, 15, rackPage ? "VOICE MOD" : "OSCILLATORS", {38, 101, 112, 26});
    label(g, ink, 15, matrixPage ? "MOD MATRIX" : sweepPage ? "SWEEP DECK" : voicingPage ? "CHORD VOICING" : "SYNTH", {268, 82, 144, 30});
    label(g, ink, 15, "FILTER", {859, 101, 204, 27});
    if (!voicingPage && !sweepPage && !matrixPage) label(g, soft, 10, "PLAY MODE", {859, 323, 190, 16});
    if (extrasOpen)
    {
        label(g, ink, 15, "READ", {38, 461, 104, 24});
        label(g, ink, 15, "DEPTH", {463, 461, 103, 24});
        label(g, ink, 15, "PRINT", {741, 461, 103, 24});
    }

    const auto bounds = canvas();
    g.setColour(screen);
    g.fillRoundedRectangle(bounds, 5);
    g.setColour(grid);
    g.drawRoundedRectangle(bounds, 5, 1);
    if (sweepPage)
        paintSweep(g);
    else if (!matrixPage && !voicingPage)
        paintSynth(g);
    else if (voicingPage)
    {
        for (int semitone = -24; semitone <= 28; semitone += 4)
        {
            const float y = 341.0f - static_cast<float>(semitone + 24) * 2.85f;
            g.setColour(semitone == 0 ? mineral.withAlpha(0.20f) : grid.withAlpha(0.63f));
            g.drawHorizontalLine(juce::roundToInt(y), 281.0f, 807.0f);
        }

        const int playing = processor.selectedStep.load();
        const bool chordOff = processor.get("mode") < 0.5f;
        const bool signal = processor.outputLevel.load() > 0.002f;
        for (int s = 0; s < 4; ++s)
        {
            const auto slot = slotRect(s);
            const int letter = static_cast<int>(processor.get("slot" + juce::String(s + 1)));
            g.setColour(s == playing && signal && !chordOff ? acid.withAlpha(0.13f) : panel);
            g.fillRoundedRectangle(slot, 3.0f);
            g.setColour(s == selectedEdit ? mineral : grid);
            g.drawRoundedRectangle(slot, 3.0f, 1.0f);
            label(g, s == playing && signal ? acid : ink, 18, juce::String::charToString(static_cast<juce::juce_wchar>('A' + letter)),
                  slot.toNearestInt().reduced(10, 0));
            label(g, soft, 10, juce::String(s + 1), slot.withTrimmedLeft(99).toNearestInt());
            for (int v = 0; v < 5; ++v)
            {
                const auto note = notePoint(s, v);
                if (s < 3)
                {
                    const auto next = notePoint(s + 1, v);
                    if (note.y < 360.0f && next.y < 360.0f)
                    {
                        juce::Path cable;
                        cable.startNewSubPath(note);
                        cable.cubicTo(note.x + 55.0f, note.y, next.x - 55.0f, next.y, next.x, next.y);
                        g.setColour(std::abs(note.y - next.y) > 0.1f ? amber.withAlpha(0.73f) : mineral.withAlpha(0.34f));
                        g.strokePath(cable, juce::PathStrokeType(1.15f));
                    }
                }
            }
        }
        for (int s = 0; s < 4; ++s)
            for (int v = 0; v < 5; ++v)
            {
                const int letter = static_cast<int>(processor.get("slot" + juce::String(s + 1)));
                const int interval = static_cast<int>(processor.get(BlissProcessor::chordId(letter, v)));
                const auto point = notePoint(s, v);
                const auto colour = interval < -24 || (v == 0 && !bass.getToggleState()) ? soft.withAlpha(0.35f)
                                  : (s == playing && signal && !chordOff ? acid : mineral);
                g.setColour(screen);
                g.fillEllipse(juce::Rectangle<float>(12.0f, 12.0f).withCentre(point));
                g.setColour(colour);
                g.drawEllipse(juce::Rectangle<float>(10.0f, 10.0f).withCentre(point), 1.5f);
                g.fillEllipse(juce::Rectangle<float>(4.0f, 4.0f).withCentre(point));
                if (s == selectedEdit)
                    label(g, colour, 9.0f, intervalName(interval), {juce::roundToInt(point.x) - 6, juce::roundToInt(point.y) + 7, 29, 11});
            }
        label(g, soft, 10, "DRAG NOTE / RIGHT-CLICK TO MUTE", {282, 385, 310, 18});
        label(g, soft, 10, "RIGHT-CLICK STEP TO CYCLE A-D", {614, 385, 200, 18});
    }

    if (!extrasOpen)
    {
        g.setColour(shell);
        g.fillRect(0, 448, getWidth(), getHeight() - 448);
        label(g, soft, 11, status, {188, 452, 585, 25});
        return;
    }
    g.setColour(grid);
    g.drawVerticalLine(437, 468, 567);
    g.drawVerticalLine(716, 468, 567);
    g.setColour(screen);
    g.fillRoundedRectangle(38, 493, 115, 59, 3);
    for (int i = 0; i < 5; ++i)
    {
        const float x = 49.0f + 22.0f * static_cast<float>(i);
        const float intensity = std::min(1.0f, processor.resonanceDisplay[static_cast<std::size_t>(i)].load() * 45.0f);
        const float height = 4.0f + 44.0f * intensity;
        g.setColour(mineral.withAlpha(0.21f + 0.79f * intensity));
        g.fillRoundedRectangle(x, 546.0f - height, 3.0f, height, 1);
    }

    const juce::Rectangle<float> tape {742.0f, 561.0f, 321.0f, 15.0f};
    g.setColour(screen);
    g.fillRoundedRectangle(tape, 2.0f);
    if (processor.hasSample)
    {
        const auto slice = static_cast<int>(processor.get("slice"));
        const float quarter = tape.getWidth() * 0.25f;
        g.setColour(amber.withAlpha(0.13f));
        g.fillRect(tape.withX(tape.getX() + quarter * static_cast<float>(slice)).withWidth(quarter));
        for (int i = 0; i < 64; ++i)
        {
            const float x = tape.getX() + (static_cast<float>(i) + 0.5f) * tape.getWidth() / 64.0f;
            const float amplitude = std::min(6.5f, 40.0f * processor.sampleDisplay[static_cast<std::size_t>(i)].load());
            g.setColour((i / 16 == slice ? amber : mineral).withAlpha(0.8f));
            g.drawVerticalLine(juce::roundToInt(x), tape.getCentreY() - amplitude, tape.getCentreY() + amplitude);
        }
    }
    else
        label(g, soft, 10.0f, "SAMPLE MEMORY", tape.toNearestInt().reduced(6, 0));
    for (const auto strip : {juce::Rectangle<float>(22, 678, 601, 72), juce::Rectangle<float>(636, 678, 444, 72)})
    {
        g.setColour(panel);
        g.fillRoundedRectangle(strip, 6);
        g.setColour(grid);
        g.drawRoundedRectangle(strip, 6, 1);
    }
    const juce::Rectangle<float> sparkleStrip {22, 757, 1060, 60};
    g.setColour(panel);
    g.fillRoundedRectangle(sparkleStrip, 6);
    g.setColour(grid);
    g.drawRoundedRectangle(sparkleStrip, 6, 1);
    label(g, ink, 12, "SPARKLE", {38, 764, 95, 18});
    label(g, soft, 10, "POST FILTER  /  PARALLEL RETURN", {38, 784, 235, 17});
    label(g, soft, 10, "PRINT FX includes the Sparkle return", {657, 780, 391, 18});
    label(g, ink, 12, "PLAY MODE", {38, 684, 120, 17});
    label(g, ink, 12, "HIT PADS", {652, 684, 104, 17});
    label(g, soft, 9.5f, "MIDI CH 16 / 36-39", {745, 685, 164, 16});
    const int arpNote = processor.arpeggiatedNote.load(std::memory_order_relaxed);
    if (arpNote >= 0)
        label(g, acid, 10.0f, juce::MidiMessage::getMidiNoteName(arpNote, true, true, 4), {165, 683, 72, 18});
    label(g, soft, 11, status, {188, 590, 710, 24});
    label(g, processor.hasRound ? acid : soft, 10,
          processor.hasRound ? "ROUND READY" : "AWAITING ROUND", {802, 590, 119, 24});
}

void BlissEditor::resized()
{
    preset.setBounds(824, 29, 254, 31);
    romBankBox.setBounds(194, 33, 104, 27);
    romPrevious.setBounds(302, 33, 26, 27);
    romDisplay.setBounds(331, 33, 214, 27);
    romNext.setBounds(548, 33, 26, 27);
    burnButton.setBounds(578, 33, 92, 27);
    eraBox.setBounds(584, 7, 58, 22);
    ageSlider.setBounds(426, 8, 120, 20);
    eraLock.setBounds(648, 6, 74, 24);
    chordSwitch.setBounds(680, 29, 126, 31);
    matrixEditor.setBounds(270, 116, 550, 313);
    synthTab.setBounds(435, 86, 83, 23);
    voicingTab.setBounds(525, 86, 94, 23);
    sweepTab.setBounds(626, 86, 96, 23);
    matrixTab.setBounds(729, 86, 97, 23);
    sweepTab.setButtonText("SWEEP");
    drawEnabled.setBounds(283, 410, 106, 23);
    driftEnabled.setBounds(drawEnabled.getBounds());
    laneA.setBounds(610, 409, 98, 23);
    laneB.setBounds(714, 409, 94, 23);
    drawClockBox.setBounds(281, 126, 132, 25);
    division.setBounds(420, 126, 93, 25);
    gesture.setBounds(520, 126, 125, 25);
    motifs.setBounds(652, 126, 155, 25);
    chordMapBox.setBounds(270, 411, 187, 22);
    undoCurve.setBounds(395, 410, 99, 22);
    flatCurve.setBounds(500, 410, 48, 22);
    driftClockBox.setBounds(drawClockBox.getBounds());
    driftDivisionBox.setBounds(division.getBounds());
    driftGesture.setBounds(gesture.getBounds());
    filterCore.setBounds(859, 132, 205, 26);
    chordMode.setBounds(857, 372, 112, 26);
    length.setBounds(975, 372, 92, 26);
    motion.setBounds(38, 351, 191, 26);
    wavePair.setBounds(38, 351, 191, 26);
    rackCircuit.setBounds(154, 102, 79, 24);
    bass.setBounds(34, 385, 58, 24);
    stabs.setBounds(94, 385, 72, 24);
    rackEdit.setBounds(171, 385, 58, 24);
    shape.setBounds(859, 285, 205, 26);
    sweepSource.setBounds(859, 385, 205, 26);
    fx.setBounds(464, 494, 136, 27);
    sampleMode.setBounds(741, 532, 106, 25);
    read.setBounds(38, 555, 114, 20);
    autoRead.setBounds(303, 461, 108, 23);
    print.setBounds(741, 492, 105, 31);
    wet.setBounds(852, 495, 80, 24);
    load.setBounds(859, 532, 92, 25);
    save.setBounds(958, 532, 105, 25);
    audition.setBounds(22, extrasOpen ? 590 : 452, 150, 25);
    extrasButton.setBounds(930, extrasOpen ? 590 : 452, 152, 25);
    keys.setBounds(22, extrasOpen ? 622 : 485, 1060, 45);
    playModeBox.setBounds(!voicingPage && !sweepPage && !matrixPage ? juce::Rectangle<int>(859, 343, 205, 26) : juce::Rectangle<int>(38, 710, 134, 26));
    arpDivisionBox.setBounds(179, 710, 72, 26);
    arpOctavesBox.setBounds(257, 710, 75, 26);
    for (int i = 0; i < static_cast<int>(stabPads.size()); ++i)
        stabPads[static_cast<std::size_t>(i)].setBounds(652 + i * 74, 708, 67, 29);
    printStab.setBounds(952, 708, 110, 29);
    padsOnly.setBounds(953, 681, 109, 21);
    auto place = [this](std::size_t i, int x, int y, int w, int h)
    {
        dials[i]->label.setBounds(x, y, w, 15);
        dials[i]->control.setBounds(x, y + 15, w, h - 15);
    };
    for (std::size_t i = 0; i < 8; ++i)
        place(i, 38 + static_cast<int>(i % 3) * 66, 131 + static_cast<int>(i / 3) * 72, 59, 66);
    for (std::size_t i = 0; i < 9; ++i)
        place(i + 20, 38 + static_cast<int>(i % 3) * 66, 131 + static_cast<int>(i / 3) * 72, 59, 66);
    place(9, 865, 171, 90, 99);
    place(11, 965, 171, 90, 99);
    place(8, 859, 287, 62, 79);
    place(10, 929, 287, 62, 79);
    place(12, 999, 287, 62, 79);
    place(13, 862, 285, 90, 75);
    place(4, 292, 291, 113, 90);
    place(46, 426, 291, 107, 90);
    place(47, 558, 291, 107, 90);
    place(5, 689, 291, 107, 90);
    for (std::size_t i = 0; i < 3; ++i)
        place(i + 14, 173 + static_cast<int>(i) * 79, 494, 70, 77);
    place(17, 622, 493, 70, 78);
    place(18, 989, 450, 72, 76);
    dials[19]->label.setBounds(464, 412, 94, 17);
    dials[19]->control.setBounds(549, 409, 108, 23);
    learn.setBounds(669, 410, 139, 23);
    place(29, 281, 339, 65, 60);
    place(30, 281, 339, 65, 60);
    for (std::size_t i = 31; i < 36; ++i)
        place(i, 370 + static_cast<int>(i - 31) * 87, 339, 65, 60);
    place(36, 281, 339, 65, 60);
    place(37, 281, 339, 65, 60);
    place(38, 365, 339, 64, 60);
    place(39, 446, 339, 64, 60);
    place(40, 527, 339, 64, 60);
    place(33, 609, 339, 59, 60);
    place(34, 677, 339, 59, 60);
    place(35, 745, 339, 62, 60);
    place(41, 343, 684, 76, 57);
    place(42, 431, 684, 76, 57);
    place(43, 518, 684, 76, 57);
    sparkleModeBox.setBounds(276, 774, 134, 26);
    place(44, 443, 759, 92, 54);
    place(45, 547, 759, 92, 54);
}

juce::Rectangle<float> BlissEditor::sweepGraph() const { return {283, 164, 524, 165}; }

void BlissEditor::showSweepPage(bool visible)
{
    sweepPage = visible;
    voicingPage = matrixPage = false;
    updateView();
}

void BlissEditor::showMatrixPage(bool visible)
{
    matrixPage = visible;
    voicingPage = sweepPage = false;
    updateView();
}

void BlissEditor::updateView()
{
    const bool visible = sweepPage;
    const bool synth = !voicingPage && !sweepPage && !matrixPage;
    const bool chordsEnabled = processor.get("mode") > .5f;
    const auto on = juce::Colour(0xff982822);
    const auto off = juce::Colour(0xff303b40);
    for (const auto& tab : {std::pair{&synthTab,synth}, std::pair{&voicingTab,voicingPage},
                           std::pair{&sweepTab,sweepPage}, std::pair{&matrixTab,matrixPage}})
        tab.first->setColour(juce::TextButton::buttonColourId, tab.second ? on : off);
    chordSwitch.setButtonText(chordsEnabled ? "CHORD ON" : "CHORD OFF");
    chordSwitch.setColour(juce::TextButton::buttonColourId, chordsEnabled ? on : off);
    matrixEditor.setVisible(matrixPage);
    const auto clock = static_cast<bliss::SweepClock>(static_cast<int>(processor.get(editDrift ? "driftClock" : "drawClock")));
    const bool free = clock == bliss::SweepClock::freeHz;
    const bool beat = clock == bliss::SweepClock::noteBeats || clock == bliss::SweepClock::hostGrid
                     || clock == bliss::SweepClock::chordB;
    drawClockBox.setVisible(visible && !editDrift);
    division.setVisible(visible && !editDrift);
    gesture.setVisible(visible && !editDrift);
    drawEnabled.setVisible(visible && !editDrift);
    driftClockBox.setVisible(visible && editDrift);
    driftDivisionBox.setVisible(visible && editDrift);
    driftGesture.setVisible(visible && editDrift);
    driftEnabled.setVisible(visible && editDrift);
    motifs.setVisible(visible);
    filterCore.setVisible(visible);
    chordMapBox.setVisible(voicingPage);
    undoCurve.setVisible(visible);
    undoCurve.setEnabled(curveRecall[editDrift]);
    flatCurve.setVisible(visible);
    laneA.setVisible(visible);
    laneB.setVisible(visible);
    laneA.setColour(juce::TextButton::buttonColourId, editDrift ? grid : mineral.darker(.55f));
    laneB.setColour(juce::TextButton::buttonColourId, editDrift ? juce::Colour(0xff795cb3) : grid);
    division.setEnabled(beat);
    driftDivisionBox.setEnabled(beat);
    for (int i = 29; i < 41; ++i)
    {
        const bool shared = i >= 33 && i <= 35;
        const bool onPage = editDrift ? i >= 36 || shared : i < 36;
        const bool timing = (i != 29 && i != 36) || !free;
        const bool freeRate = (i != 30 && i != 37) || free;
        const bool show = visible && onPage && timing && freeRate;
        dials[static_cast<std::size_t>(i)]->control.setVisible(show);
        dials[static_cast<std::size_t>(i)]->label.setVisible(show);
    }
    dials[29]->control.setEnabled(clock == bliss::SweepClock::noteMs);
    dials[36]->control.setEnabled(clock == bliss::SweepClock::noteMs);
    chordMode.setVisible(voicingPage);
    length.setVisible(voicingPage);
    shape.setVisible(!sweepPage && processor.get("core") < .5f);
    sweepSource.setVisible(sweepPage);
    filterCore.setVisible(true);
    for (auto* component : {static_cast<juce::Component*>(&learn), static_cast<juce::Component*>(&dials[19]->control),
                            static_cast<juce::Component*>(&dials[19]->label)})
        component->setVisible(voicingPage);
    for (const auto i : {8, 10, 12})
        { dials[i]->control.setVisible(sweepPage); dials[i]->label.setVisible(sweepPage); }
    dials[13]->control.setVisible(false);
    dials[13]->label.setVisible(false);
    extrasButton.setButtonText(extrasOpen ? "CLOSE EXTRAS" : "OPEN EXTRAS");
    playModeBox.setBounds(synth ? juce::Rectangle<int>(859, 343, 205, 26) : juce::Rectangle<int>(38, 710, 134, 26));
    for (auto* component : {static_cast<juce::Component*>(&read), static_cast<juce::Component*>(&print),
                            static_cast<juce::Component*>(&load), static_cast<juce::Component*>(&save),
                            static_cast<juce::Component*>(&autoRead), static_cast<juce::Component*>(&wet),
                            static_cast<juce::Component*>(&fx), static_cast<juce::Component*>(&sampleMode),
                            static_cast<juce::Component*>(&printStab), static_cast<juce::Component*>(&padsOnly),
                            static_cast<juce::Component*>(&sparkleModeBox)})
        component->setVisible(extrasOpen);
    for (auto& pad : stabPads) pad.setVisible(extrasOpen);
    for (const int i : {14, 15, 16, 17, 18, 44, 45})
    {
        dials[i]->control.setVisible(extrasOpen);
        dials[i]->label.setVisible(extrasOpen);
    }
    bass.setVisible(voicingPage);
    stabs.setVisible(voicingPage || sweepPage);
    updateTonePage();
    repaint();
}

void BlissEditor::paintSweep(juce::Graphics& g)
{
    const auto graph = sweepGraph();
    g.setColour(juce::Colour(0xff0c1519));
    g.fillRoundedRectangle(graph, 4.0f);
    for (int i = 0; i <= 16; ++i)
    {
        const float x = graph.getX() + graph.getWidth() * (static_cast<float>(i) / 16.0f);
        g.setColour(i % 4 == 0 ? grid : grid.withAlpha(.44f));
        g.drawVerticalLine(juce::roundToInt(x), graph.getY(), graph.getBottom());
    }
    for (int i = 0; i <= 4; ++i)
    {
        const float y = graph.getY() + graph.getHeight() * static_cast<float>(i) * .25f;
        g.setColour(grid.withAlpha(.7f));
        g.drawHorizontalLine(juce::roundToInt(y), graph.getX(), graph.getRight());
    }
    const auto violet = juce::Colour(0xffcaadff);
    for (const bool isDrift : {!editDrift, editDrift})
    {
        const bool front = isDrift == editDrift;
        const bool enabled = isDrift ? driftEnabled.getToggleState() : drawEnabled.getToggleState();
        if (!front && !enabled)
            continue;
        const auto colour = isDrift ? violet : acid;
        bliss::SweepCurve points;
        juce::Path drawing, result;
        for (int i = 0; i < bliss::sweepPoints; ++i)
        {
            const float value = processor.get(BlissProcessor::sweepId(i, isDrift));
            points[static_cast<std::size_t>(i)] = value;
            const float x = graph.getX() + graph.getWidth() * static_cast<float>(i) / (bliss::sweepPoints - 1);
            const float y = graph.getBottom() - graph.getHeight() * value;
            if (i == 0) drawing.startNewSubPath(x, y); else drawing.lineTo(x, y);
            if (front)
            {
                g.setColour(colour.withAlpha(.52f));
                g.fillEllipse(x - 1.8f, y - 1.8f, 3.6f, 3.6f);
            }
        }
        const auto shape = static_cast<bliss::SweepShape>(static_cast<int>(processor.get(isDrift ? "driftShape" : "drawShape")));
        for (int i = 0; i <= 256; ++i)
        {
            const float t = static_cast<float>(i) / 256.0f;
            const float x = graph.getX() + graph.getWidth() * t;
            const float y = graph.getBottom() - graph.getHeight() * bliss::evaluateSweep(points, t, shape);
            if (i == 0) result.startNewSubPath(x, y); else result.lineTo(x, y);
        }
        if (front)
        {
            g.setColour(colour.withAlpha(.40f));
            g.strokePath(drawing, juce::PathStrokeType(1.0f));
        }
        g.setColour(colour.withAlpha(front ? (enabled ? .90f : .45f) : .24f));
        g.strokePath(result, juce::PathStrokeType(front ? 2.0f : 1.0f));
        if (enabled)
        {
            const auto phase = (isDrift ? processor.driftPlayhead : processor.sweepPlayhead).load(std::memory_order_relaxed);
            const auto value = (isDrift ? processor.driftValue : processor.sweepValue).load(std::memory_order_relaxed);
            const float x = graph.getX() + graph.getWidth() * phase;
            const float y = graph.getBottom() - graph.getHeight() * value;
            g.setColour(colour.withAlpha(front ? .58f : .23f));
            g.drawVerticalLine(juce::roundToInt(x), graph.getY(), graph.getBottom());
            g.setColour(colour);
            g.fillEllipse(x - 3.6f, y - 3.6f, 7.2f, 7.2f);
        }
    }
    label(g, soft, 9.5f, "SHIFT: SNAP LEVEL", {285, 390, 133, 16});
    const auto left = juce::roundToInt(graph.getX()) + 6;
    if (editDrift)
    {
        label(g, soft, 9, "+ MOD", {left, 167, 73, 12});
        label(g, soft, 9, "0", {left, 241, 73, 12});
        label(g, soft, 9, "- MOD", {left, 309, 73, 12});
    }
    else
    {
        label(g, soft, 9, juce::String(juce::roundToInt(processor.get("end"))) + " Hz", {left, 167, 85, 12});
        label(g, soft, 9, juce::String(juce::roundToInt(processor.get("cutoff"))) + " Hz", {left, 309, 85, 12});
    }
}

void BlissEditor::rememberCurve()
{
    auto& snapshot = previousCurves[editDrift];
    for (int i = 0; i < bliss::sweepPoints; ++i)
        snapshot[static_cast<std::size_t>(i)] = processor.get(BlissProcessor::sweepId(i, editDrift));
    curveRecall[editDrift] = true;
    undoCurve.setEnabled(true);
}

void BlissEditor::editSweep(juce::Point<float> point, bool snap)
{
    const auto graph = sweepGraph();
    const float x = std::clamp((point.x - graph.getX()) / graph.getWidth(), 0.0f, 1.0f);
    const float level = std::clamp((graph.getBottom() - point.y) / graph.getHeight(), 0.0f, 1.0f);
    const float y = snap ? std::round(level * 8.0f) / 8.0f : level;
    const int next = juce::roundToInt(x * static_cast<float>(bliss::sweepPoints - 1));
    if (previousDrawPoint < 0 || previousDrawPoint == next)
        processor.set(BlissProcessor::sweepId(next, editDrift), y);
    else
    {
        const int distance = std::abs(next - previousDrawPoint);
        const int direction = next > previousDrawPoint ? 1 : -1;
        for (int i = 1; i <= distance; ++i)
            processor.set(BlissProcessor::sweepId(previousDrawPoint + i * direction, editDrift),
                          bliss::mix(previousDrawValue, y, static_cast<float>(i) / static_cast<float>(distance)));
    }
    previousDrawPoint = next;
    previousDrawValue = y;
    repaint(sweepGraph().getSmallestIntegerContainer().expanded(6));
}

void BlissEditor::mouseDown(const juce::MouseEvent& event)
{
    const auto point = event.position;
    if (extrasOpen && juce::Rectangle<float>(742.0f, 561.0f, 321.0f, 15.0f).contains(point) && processor.hasSample)
    {
        const float index = std::floor((point.x - 742.0f) / (321.0f / 4.0f));
        processor.set("slice", std::clamp(index, 0.0f, 3.0f));
        status = "Stab slice " + juce::String(static_cast<int>(index + 1.0f)) + " selected";
        return;
    }
    if (matrixPage)
        return;
    if (sweepPage)
    {
        if (sweepGraph().contains(point) && event.mods.isLeftButtonDown())
        {
            rememberCurve();
            previousDrawPoint = -1;
            editSweep(point, event.mods.isShiftDown());
            const auto id = editDrift ? "driftOn" : "drawOn";
            if (processor.get(id) < .5f)
                processor.set(id, 1.0f);
        }
        return;
    }
    if (!voicingPage)
        return;
    for (int i = 0; i < 4; ++i)
    {
        if (slotRect(i).contains(point))
        {
            selectedEdit = i;
            const auto id = "slot" + juce::String(i + 1);
            if (event.mods.isPopupMenu())
                processor.set(id, std::fmod(processor.get(id) + 1.0f, 4.0f));
            auto& d = *dials[19];
            d.attachment.reset();
            d.attachment = std::make_unique<BlissProcessor::State::SliderAttachment>(
                processor.state, "sweep" + juce::String(i + 1), d.control);
            return;
        }

        for (int v = 0; v < 5; ++v)
        {
            if (notePoint(i, v).getDistanceFrom(point) >= 9.0f)
                continue;
            const auto id = BlissProcessor::chordId(static_cast<int>(processor.get("slot" + juce::String(i + 1))), v);
            startNote = static_cast<int>(processor.get(id));
            if (event.mods.isPopupMenu())
            {
                processor.set(id, startNote == -25 ? static_cast<float>(bliss::lateRack[0][static_cast<std::size_t>(v)]) : -25.0f);
                return;
            }
            dragVoice = v;
            dragStep = static_cast<int>(processor.get("slot" + juce::String(i + 1)));
            processor.state.getParameter(id)->beginChangeGesture();
            return;
        }
    }
}

void BlissEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (previousDrawPoint >= 0)
    {
        editSweep(event.position, event.mods.isShiftDown());
        return;
    }
    if (dragVoice < 0)
        return;
    auto* p = processor.state.getParameter(BlissProcessor::chordId(dragStep, dragVoice));
    const int value = juce::jlimit(-24, 28, std::max(-24, startNote) - juce::roundToInt(event.getDistanceFromDragStartY() / 2.85f));
    p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
    repaint();
}

void BlissEditor::mouseUp(const juce::MouseEvent&)
{
    previousDrawPoint = -1;
    if (dragVoice >= 0)
        processor.state.getParameter(BlissProcessor::chordId(dragStep, dragVoice))->endChangeGesture();
    dragVoice = dragStep = -1;
}

void BlissEditor::updateTonePage()
{
    const auto show = [&](std::size_t first, std::size_t end, bool visible)
    {
        for (auto i = first; i < end; ++i)
        {
            dials[i]->label.setVisible(visible);
            dials[i]->control.setVisible(visible);
        }
    };
    const bool synth = !voicingPage && !sweepPage && !matrixPage;
    show(0, 8, !rackPage);
    show(4, 6, synth);
    show(46, 48, synth);
    show(20, 29, rackPage);
    const bool rackActive = processor.get("rack") > 0.5f;
    if (!rackActive && rackPage)
    {
        rackPage = false;
        show(0, 8, true);
        show(4, 6, synth);
        show(20, 29, false);
    }
    if (!rackPage && rackActive)
    {
        for (int i = 20; i < 23; ++i)
        {
            const int x = 38 + (i - 20) * 66;
            dials[i]->label.setBounds(x, 203, 59, 15);
            dials[i]->control.setBounds(x, 218, 59, 51);
        }
        show(20, 23, true);
    }
    else
    {
        for (int i = 20; i < 23; ++i)
        {
            const int x = 38 + (i - 20) * 66;
            dials[i]->label.setBounds(x, 131, 59, 15);
            dials[i]->control.setBounds(x, 146, 59, 51);
        }
    }
    if (!rackPage)
    {
        show(6, 8, !rackActive);
        if (rackActive)
        {
            dials[3]->label.setBounds(38, 275, 59, 15);
            dials[3]->control.setBounds(38, 290, 59, 51);
        }
        else
        {
            dials[3]->label.setBounds(38, 203, 59, 15);
            dials[3]->control.setBounds(38, 218, 59, 51);
        }
    }
    const int bpmX = voicingPage ? 960 : 104;
    const int bpmY = voicingPage ? 282 : 275;
    dials[7]->label.setBounds(bpmX, bpmY, 62, 15);
    dials[7]->control.setBounds(bpmX, bpmY + 15, 62, 57);
    show(7, 8, voicingPage || !rackActive);
    motion.setVisible(!rackActive);
    wavePair.setVisible(rackActive);
    rackEdit.setVisible(rackActive);
    rackEdit.setButtonText(rackPage ? "TONE" : "MOD");
}

void BlissEditor::timerCallback()
{
    refreshRom();
    if (matrixPage)
        matrixEditor.repaint();
    const bool arpeggiator = processor.get("playMode") >= static_cast<float>(bliss::PlayMode::up);
    arpDivisionBox.setEnabled(arpeggiator);
    arpOctavesBox.setEnabled(arpeggiator);
    dials[41]->control.setEnabled(arpeggiator);
    for (int i = 0; i < static_cast<int>(stabPads.size()); ++i)
    {
        const bool available = processor.hasPad(i);
        auto& pad = stabPads[static_cast<std::size_t>(i)];
        pad.setButtonText(juce::String(i + 1) + (available ? "  HIT" : "  —"));
        pad.setColour(juce::TextButton::buttonColourId, selectedPad == i ? (available ? amber.darker(.60f) : grid.brighter(.22f)) : grid.darker(.22f));
    }
    if (sweepPage)
    {
        const auto clock = static_cast<bliss::SweepClock>(static_cast<int>(processor.get(editDrift ? "driftClock" : "drawClock")));
        const bool free = clock == bliss::SweepClock::freeHz;
        const bool beat = clock == bliss::SweepClock::noteBeats || clock == bliss::SweepClock::hostGrid
                         || clock == bliss::SweepClock::chordB;
        const int timeIndex = editDrift ? 36 : 29;
        if (dials[static_cast<std::size_t>(timeIndex + 1)]->control.isVisible() != free
            || (editDrift ? driftDivisionBox : division).isEnabled() != beat
            || dials[static_cast<std::size_t>(timeIndex)]->control.isEnabled() != (clock == bliss::SweepClock::noteMs))
            showSweepPage(true);
    }
    const bool chordsEnabled = processor.get("mode") > .5f;
    if (chordSwitch.getButtonText() != (chordsEnabled ? "CHORD ON" : "CHORD OFF"))
        updateView();
    shape.setVisible(!sweepPage && processor.get("core") < .5f);
    if ((processor.get("rack") > 0.5f) != wavePair.isVisible())
        updateTonePage();
    if (learning >= 0)
    {
        auto held = processor.heldKeys();
        if (held == observedKeys && held[0] >= 0)
        {
            if (++stableTicks >= 8)
                learnVoicing(held);
        }
        else
        {
            observedKeys = held;
            stableTicks = 0;
        }
    }
    const int readResult = processor.readStatus.exchange(0);
    if (readResult != 0 && learning < 0)
        status = readResult > 0 ? "Resonance held. Follow controls how it moves." : "Hold a note or chord before Read";
    repaint();
}

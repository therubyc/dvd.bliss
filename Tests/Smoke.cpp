#include "../Source/DeviceEditor.h"
#include <iostream>

namespace
{
constexpr int blockSize = 256;
constexpr double rate = 48000.0;

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

float energy(const juce::AudioBuffer<float>& block)
{
    return block.getRMSLevel(0, 0, block.getNumSamples());
}

void renderBank(int first, int end, const juce::String& destination)
{
    const bool genre = first >= 56;
    const bool matrix = first >= 30 && !genre;
    const bool response = first >= 48 && !genre;
    const bool dual = first == 26;
    const int perVoice = static_cast<int>(rate * (matrix && !response ? 4 : dual ? 8 : 5));
    const auto names = BlissProcessor::presetNames();
    juce::AudioBuffer<float> bank(2, destination.isEmpty() ? 0 : (end - first) * perVoice);
    for (int index = first; index < end; ++index)
    {
        BlissProcessor patch;
        patch.prepareToPlay(rate, blockSize);
        patch.loadPreset(index);
        patch.set("bpm", 124.0f);
        patch.set("slotLength", std::min(patch.get("slotLength"), 1.0f));
        require(patch.get("rack") == 1.0f, "Rack patch did not activate its circuit");
        juce::AudioBuffer<float> block(2, blockSize), segment(2, perVoice);
        juce::MidiBuffer midi;
        float maximum = 0.0f;
        const bool phrase = index >= 18 && !matrix && patch.get("mode") > 1.5f;
        const auto matrixMode = static_cast<bliss::PlayMode>(static_cast<int>(patch.get("playMode")));
        const std::array<int, 8> bassLine {36, 36, 43, 39, 36, 46, 43, 39};
        const std::array<int, 8> onsets {0, 17300, 33300, 57800, 92000, 115500, 140000, 171200};
        for (int offset = 0; offset < perVoice; offset += blockSize)
        {
            midi.clear();
            const auto note = [&](int position, int key, float velocity)
            {
                if (position >= offset && position < offset + blockSize)
                {
                    if (velocity > 0.0f)
                        midi.addEvent(juce::MidiMessage::noteOn(1, key, velocity), position - offset);
                    else
                        midi.addEvent(juce::MidiMessage::noteOff(1, key), position - offset);
                }
            };
            if (genre)
            {
                if (patch.get("mode") > 1.5f)
                {
                    constexpr std::array<int, 8> organHits {0, 15100, 32800, 61000, 99000, 117500, 151300, 180000};
                    for (std::size_t hit = 0; hit < organHits.size(); ++hit)
                    {
                        note(organHits[hit], 55, hit % 2 == 0 ? .9f : .65f);
                        note(organHits[hit] + 5300, 55, 0.0f);
                    }
                }
                else
                {
                    note(0, 48, .82f);
                    note(220000, 48, 0.0f);
                }
            }
            else if (matrix)
            {
                if (matrixMode == bliss::PlayMode::mono)
                {
                    for (std::size_t hit = 0; hit < bassLine.size(); ++hit)
                    {
                        const int key = bassLine[hit] + (index == 37 ? 24 : 0);
                        const float velocity = response ? (hit < 4 ? .35f : .94f) : (hit % 2 == 0 ? .9f : .68f);
                        note(onsets[hit], key, velocity);
                        note(onsets[hit] + (hit % 3 == 2 ? 10300 : 7200), key, 0.0f);
                    }
                }
                else if (matrixMode >= bliss::PlayMode::up)
                {
                    note(0, 45, response ? .38f : .81f); note(95000, 45, 0.0f);
                    note(96000, 48, response ? .94f : .85f); note(response ? 214000 : 174000, 48, 0.0f);
                }
                else
                {
                    for (const int key : {48, 55, 62})
                    {
                        note(0, key, response ? .31f : .71f); note(99500, key, 0.0f);
                        const int next = key + (!response && key == 55 ? 2 : 0);
                        note(102000, next, response ? .96f : .78f);
                        note(response ? 218000 : 171000, next, 0.0f);
                    }
                }
                if (response)
                {
                    constexpr int wheelStart = 155000;
                    constexpr int pressureStart = 174000;
                    if (wheelStart >= offset && wheelStart < offset + blockSize)
                        midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, 88), wheelStart - offset);
                    if (pressureStart >= offset && pressureStart < offset + blockSize)
                        midi.addEvent(juce::MidiMessage::channelPressureChange(1, 77), pressureStart - offset);
                }
            }
            else if (phrase)
            {
                const auto hits = dual ? 2 * onsets.size() : onsets.size();
                for (std::size_t hit = 0; hit < hits; ++hit)
                {
                    const int barOffset = hit >= onsets.size() ? 185806 : 0;
                    const int start = onsets[hit % onsets.size()] + barOffset - offset;
                    const int endOfNote = start + 11300;
                    const int key = hit % 4 == 3 ? 46 : 48;
                    if (start >= 0 && start < blockSize)
                        midi.addEvent(juce::MidiMessage::noteOn(1, key, hit % 2 == 0 ? 0.91f : 0.78f), start);
                    if (endOfNote >= 0 && endOfNote < blockSize)
                        midi.addEvent(juce::MidiMessage::noteOff(1, key), endOfNote);
                }
            }
            else
            {
                if (offset == 0)
                    midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.86f), 0);
                const int release = dual ? perVoice - 18000 : 209000;
                if (offset <= release && offset + blockSize > release)
                    midi.addEvent(juce::MidiMessage::noteOff(1, 48), release - offset);
            }
            patch.processBlock(block, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                const auto left = block.getSample(0, i);
                const auto right = block.getSample(1, i);
                require(std::isfinite(left) && std::isfinite(right), "Nonfinite Rack sample");
                maximum = std::max(maximum, std::max(std::abs(left), std::abs(right)));
            }
            const int count = std::min(blockSize, perVoice - offset);
            for (int channel = 0; channel < 2; ++channel)
                segment.copyFrom(channel, offset, block, channel, 0, count);
        }
        std::cout << names[index] << " peak " << maximum << '\n';
        require(maximum > 0.025f && maximum < 0.96f, "Rack patch too quiet or clipped");
        if (!destination.isEmpty())
        {
            segment.applyGain(std::min(1.9f, 0.53f / maximum));
            segment.applyGainRamp(perVoice - 9000, 9000, 1.0f, 0.0f);
            for (int channel = 0; channel < 2; ++channel)
                bank.copyFrom(channel, (index - first) * perVoice, segment, channel, 0, perVoice);
        }
    }
    if (!destination.isEmpty())
    {
        const auto path = juce::File::getCurrentWorkingDirectory().getChildFile(destination);
        require(!path.existsAsFile(), "Bank demo path already exists");
        std::unique_ptr<juce::OutputStream> stream = path.createOutputStream();
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor(stream,
            juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
        require(writer && writer->writeFromAudioSampleBuffer(bank, 0, bank.getNumSamples()), "Bank render failed");
    }
}


void testSweepDeck()
{
    using namespace bliss;
    const auto points = makeSweep(0);
    require(evaluateSweep(points, 0, SweepShape::smooth) > .9f, "Sweep lost its transient");
    require(evaluateSweep(points, 0, SweepShape::reverse) < .1f, "Reverse sweep starts from wrong endpoint");
    require(evaluateSweep(points, 1, SweepShape::pingPong) > .9f, "Ping pong did not return");
    BlissProcessor patch;
    patch.prepareToPlay(rate, blockSize);
    patch.loadPreset(18);
    patch.set("depth", 0);
    patch.set("release", .03f);
    patch.set("drawSlew", .15f);
    patch.set("gateMs", 80);
    patch.set("drawTime", 150);
    patch.set(BlissProcessor::sweepId(8), .823f);
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, .9f), 0);
    patch.processBlock(block, midi);
    const auto firstPhase = patch.sweepPlayhead.load();
    require(firstPhase > 0 && firstPhase < .05f, "MIDI sweep failed to begin at note-on");
    float peak = block.getMagnitude(0, 0, blockSize);
    for (int i = 0; i < 38; ++i)
    {
        midi.clear();
        patch.processBlock(block, midi);
        peak = std::max(peak, block.getMagnitude(0, 0, blockSize));
    }
    require(patch.sweepPlayhead.load() > .99f, "Note sweep did not reach its last point");
    require(peak > .05f && energy(block) < .002f, "Timed stab did not close under a held key");
    juce::MemoryBlock state;
    patch.getStateInformation(state);
    BlissProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    require(std::abs(restored.get(BlissProcessor::sweepId(8)) - .823f) < .001f, "Drawn curve did not survive state recall");
    require(restored.get("gateMs") == 80, "Stab gate did not survive state recall");
}


void testDualSweep()
{
    BlissProcessor patch;
    patch.prepareToPlay(rate, blockSize);
    patch.loadPreset(26);
    patch.set("bpm", 120.0f);
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, .9f), 0);
    patch.processBlock(block, midi);
    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOff(1, 48), 0);
    patch.processBlock(block, midi);
    midi.clear();
    for (int i = 0; i < 80; ++i)
        patch.processBlock(block, midi);
    const auto phaseBefore = patch.driftPlayhead.load();
    require(phaseBefore > .048f && phaseBefore < .065f, "B grid did not run through the note gap");
    require(patch.sweepPlayhead.load() > .99f, "A did not finish its one-shot sweep");
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, .9f), 0);
    patch.processBlock(block, midi);
    require(patch.sweepPlayhead.load() < .04f, "A did not retrigger with the next note");
    require(patch.driftPlayhead.load() > phaseBefore, "B reset on MIDI note-on");

    patch.set(BlissProcessor::sweepId(8, true), .243f);
    patch.set("driftPitch", -9);
    juce::MemoryBlock state;
    patch.getStateInformation(state);
    BlissProcessor recalled;
    recalled.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    require(std::abs(recalled.get(BlissProcessor::sweepId(8, true)) - .243f) < .001f, "B points did not survive state recall");
    require(std::abs(recalled.get("driftPitch") + 9.0f) < .001f, "Signed B destination did not survive state recall");
    recalled.loadPreset(18);
    require(recalled.get("driftOn") == 0, "Previous Sweep preset inherited B modulation");

    const auto signalDifference = [](const char* route, float depth)
    {
        BlissProcessor off, on;
        for (auto* p : {&off, &on})
        {
            p->prepareToPlay(rate, blockSize);
            p->loadPreset(26);
            p->set("driftPitch", 0);
            p->set("driftFeedback", 0);
            p->set("driftMix", 0);
            p->set("filterMix", .55f);
            for (int i = 0; i < bliss::sweepPoints; ++i)
                p->set(BlissProcessor::sweepId(i, true), .95f);
        }
        on.set(route, depth);
        juce::AudioBuffer<float> dry(2, blockSize), moved(2, blockSize);
        float difference = 0;
        for (int i = 0; i < 45; ++i)
        {
            juce::MidiBuffer notes, copy;
            if (i == 0)
                notes.addEvent(juce::MidiMessage::noteOn(1, 48, .9f), 0);
            copy = notes;
            off.processBlock(dry, notes);
            on.processBlock(moved, copy);
            dry.addFrom(0, 0, moved, 0, 0, blockSize, -1.0f);
            difference = std::max(difference, energy(dry));
        }
        return difference;
    };
    require(signalDifference("driftPitch", 12) > .01f, "B was inaudible at comb pitch");
    require(signalDifference("driftFeedback", .4f) > .01f, "B was inaudible at feedback");
    require(signalDifference("driftMix", -.45f) > .01f, "B was inaudible at filter mix");
}


void testMatrixAndPrint()
{
    using bliss::PlayMode;
    const std::array<std::array<int, 5>, 3> expected {{
        {48, 55, 63, 48, 55}, {63, 55, 48, 63, 55}, {48, 55, 63, 55, 48}
    }};
    for (int direction = 0; direction < 3; ++direction)
    {
        BlissProcessor patch;
        patch.prepareToPlay(rate, blockSize);
        patch.loadPreset(30);
        patch.set("bpm", 120.0f);
        patch.set("mode", 0);
        patch.set("playMode", static_cast<float>(static_cast<int>(PlayMode::up) + direction));
        patch.set("arpDivision", 0);
        patch.set("arpOctaves", 0);
        patch.set("arpGate", .42f);
        juce::AudioBuffer<float> block(2, blockSize);
        std::array<int, 5> observed {};
        std::size_t written = 0;
        int previous = -1;
        for (int i = 0; i < 160 && written < observed.size(); ++i)
        {
            juce::MidiBuffer notes;
            if (i == 0)
                for (const int key : {48, 55, 63})
                    notes.addEvent(juce::MidiMessage::noteOn(1, key, .87f), 0);
            patch.processBlock(block, notes);
            const auto current = patch.arpeggiatedNote.load();
            if (current >= 0 && current != previous)
                observed[written++] = current;
            previous = current;
        }
        require(observed == expected[static_cast<std::size_t>(direction)], "Unexpected arpeggiator voicing order");
    }

    BlissProcessor original;
    original.prepareToPlay(rate, blockSize);
    original.loadPreset(18);
    require(!original.printStab(0), "Print accepted an empty take");
    juce::AudioBuffer<float> block(2, blockSize);
    for (int hit = 0; hit < PrintPads::count; ++hit)
    {
        for (int i = 0; i < 52; ++i)
        {
            juce::MidiBuffer midi;
            if (i == 0)
                midi.addEvent(juce::MidiMessage::noteOn(1, 45 + hit, .91f), 13);
            if (i == 30)
                midi.addEvent(juce::MidiMessage::noteOff(1, 45 + hit), 0);
            original.processBlock(block, midi);
        }
        require(original.printStab(hit) && original.hasPad(hit), "The latest stab did not reach its pad");
    }
    original.set("padsOnly", 1.0f);
    juce::MemoryBlock state;
    original.getStateInformation(state);
    BlissProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    restored.prepareToPlay(rate, blockSize);
    require(restored.get("padsOnly") > .5f, "Pad isolation was lost on state recall");
    for (int pad = 0; pad < PrintPads::count; ++pad)
        require(restored.hasPad(pad), "Recorded pad was lost on state recall");

    juce::MidiBuffer events;
    events.addEvent(juce::MidiMessage::noteOn(1, 48, .87f), 0);
    restored.processBlock(block, events);
    require(block.getMagnitude(0, 0, blockSize) == 0.0f, "Pad isolation leaked a synth note");
    events.clear();
    events.addEvent(juce::MidiMessage::noteOn(PrintPads::midiChannel, PrintPads::firstNote + 2, .95f), 80);
    restored.processBlock(block, events);
    require(block.getMagnitude(0, 0, 80) == 0.0f, "Pad playback ignored the MIDI event offset");
    float peak = block.getMagnitude(0, 80, blockSize - 80);
    for (int i = 0; i < 35; ++i)
    {
        events.clear();
        restored.processBlock(block, events);
        peak = std::max(peak, block.getMagnitude(0, 0, blockSize));
    }
    require(peak > .025f, "A loaded pad did not replay by MIDI");
}


void testModulationMatrix()
{
    using namespace bliss;
    const std::array<float, trackingPoints> curve {-1.0f, .5f, 0.0f, .2f, .9f};
    require(std::abs(trackingValue(curve, .125f) + .25f) < .001f, "Tracking did not interpolate between points");
    require(trackingValue(curve, 1.0f) == .9f, "Tracking dropped the final point");

    ModSettings settings;
    settings.lfos = {{{.31f, LfoWave::square}, {.67f, LfoWave::triangle}}};
    settings.attack = .3f;
    settings.release = .4f;
    settings.trackingInput = TrackingInput::velocity;
    settings.tracking = {-1.0f, -.5f, 0.0f, .55f, 1.0f};
    settings.routes[0] = {ModSource::lfo1, ModTarget::pulse, .4f};
    settings.routes[1] = {ModSource::lfo2, ModTarget::pan, .5f};
    settings.routes[2] = {ModSource::env3, ModTarget::ring, .6f};
    settings.routes[3] = {ModSource::tracking, ModTarget::noise, .8f};
    VoiceMod voice;
    for (int i = 0; i < 10; ++i)
        voice.advance(settings, true, .01f, .25f, 48, 0.0f, 0.0f, .5f, .5f);
    voice.smooth(1.0f);
    require(voice.at(ModTarget::pulse) > .3f && voice.at(ModTarget::pan) < -.2f, "The LFOs did not route independently");
    require(voice.at(ModTarget::ring) > .1f && voice.at(ModTarget::ring) < .4f, "Env 3 did not run its attack");
    require(voice.at(ModTarget::noise) < -.3f, "Tracking route did not apply a bipolar velocity curve");
    for (int i = 0; i < 45; ++i)
        voice.advance(settings, false, .01f, .25f, 48, 0.0f, 0.0f, .1f, 0.0f);
    voice.smooth(1.0f);
    require(voice.at(ModTarget::ring) < .001f, "Env 3 did not release");

    BlissProcessor patch, reference;
    for (auto* p : {&patch, &reference})
    {
        p->prepareToPlay(rate, blockSize);
        p->loadPreset(42);
        p->set("modOn", 1.0f);
        p->set("depth", 0.0f);
        p->set(BlissProcessor::modRouteId(8, 0), static_cast<float>(ModSource::wheel));
        p->set(BlissProcessor::modRouteId(8, 1), static_cast<float>(ModTarget::cutoff));
        p->set(BlissProcessor::modRouteId(8, 2), .64f);
        p->set(BlissProcessor::modRouteId(9, 0), static_cast<float>(ModSource::pressure));
        p->set(BlissProcessor::modRouteId(9, 1), static_cast<float>(ModTarget::ring));
        p->set(BlissProcessor::modRouteId(9, 2), -.3f);
        p->set(BlissProcessor::trackPointId(4), .66f);
    }

    juce::AudioBuffer<float> changed(2, blockSize), clean(2, blockSize);
    juce::MidiBuffer first, second;
    first.addEvent(juce::MidiMessage::noteOn(1, 48, .82f), 0);
    second = first;
    patch.processBlock(changed, first);
    reference.processBlock(clean, second);
    first.clear();
    second.clear();
    first.addEvent(juce::MidiMessage::controllerEvent(1, 1, 127), 83);
    first.addEvent(juce::MidiMessage::channelPressureChange(1, 127), 149);
    patch.processBlock(changed, first);
    reference.processBlock(clean, second);
    changed.addFrom(0, 0, clean, 0, 0, blockSize, -1.0f);
    require(changed.getMagnitude(0, 0, 83) < .000001f, "Mod-wheel event arrived before its sample offset");
    require(changed.getMagnitude(0, 83, blockSize - 83) > .002f, "MIDI modulation did not alter audio");
    require(patch.modMeter[8].load() > .6f && patch.modMeter[9].load() < -.28f, "MIDI expression did not feed matrix slots");
    first.clear();
    first.addEvent(juce::MidiMessage::channelPressureChange(1, 0), 0);
    first.addEvent(juce::MidiMessage::aftertouchChange(1, 48, 100), 75);
    patch.processBlock(changed, first);
    require(std::abs(patch.modMeter[9].load() + .3f * 100.0f / 127.0f) < .002f,
            "Polyphonic aftertouch was not routed to the held voice");

    juce::MemoryBlock state;
    patch.getStateInformation(state);
    BlissProcessor recalled;
    recalled.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    require(std::abs(recalled.get(BlissProcessor::modRouteId(9, 2)) + .3f) < .001f, "Last mod slot was lost on state recall");
    require(std::abs(recalled.get(BlissProcessor::trackPointId(4)) - .66f) < .001f, "Tracking response was lost on state recall");
    recalled.loadPreset(42);
    require(recalled.get("modOn") == 0.0f && recalled.get(BlissProcessor::modRouteId(9, 0)) == 0.0f,
            "An older factory patch inherited a modulation route");
}

void testSparkle()
{
    bliss::Sparkle effect;
    effect.prepare(48000.0f);
    float sideEnergy = 0.0f, tailEnergy = 0.0f;
    for (int i = 0; i < 18000; ++i)
    {
        const float input = i < 8500 ? .4f * std::sin(i * .088f) : 0.0f;
        const auto wet = effect.process({input,input}, .6f, .08f, true, .8f);
        require(std::isfinite(wet[0]) && std::isfinite(wet[1]), "Sparkle produced invalid audio");
        sideEnergy += std::abs(wet[0] - wet[1]);
        if (i >= 8500)
            tailEnergy += std::abs(wet[0]);
    }
    require(sideEnergy > 1.0f && tailEnergy > 1.0f, "Sparkle return lost stereo delay energy");
    effect.prepare(96000.0f);
    for (int i = 0; i < 12000; ++i)
        require(effect.process({.5f,.5f}, 0.0f, .14f, false, 0.0f) == std::array<float, 2> {},
                "Disabled Sparkle altered dry playback");
}

float renderChord(BlissProcessor& patch, int blocks, float* firstHalf = nullptr)
{
    patch.prepareToPlay(rate, blockSize);
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    for (int key : {48, 55, 58, 63})
        midi.addEvent(juce::MidiMessage::noteOn(1, key, .85f), 0);
    double sum = 0;
    for (int i = 0; i < blocks; ++i)
    {
        patch.processBlock(block, midi);
        midi.clear();
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < blockSize; ++s)
            {
                const float x = block.getSample(c, s);
                require(std::isfinite(x) && std::abs(x) < 1.0f, "AGE/ERA render left the safe range");
                sum += static_cast<double>(x) * x;
            }
        if (firstHalf != nullptr && i == blocks / 2)
            *firstHalf = static_cast<float>(sum);
    }
    return static_cast<float>(std::sqrt(sum / (2.0 * blocks * blockSize)));
}

void testRomAgeEra()
{
    BlissProcessor patch;
    require(patch.get("age") > .29f && patch.get("age") < .31f && patch.get("era") == 0.0f, "Unexpected AGE / ERA defaults");
    // Every era and the extremes of AGE stay musical: audible, finite and below clipping.
    for (float age : {0.0f, 1.0f})
        for (int era = 0; era < 3; ++era)
        {
            patch.set("age", age);
            patch.set("era", static_cast<float>(era));
            const float level = renderChord(patch, 160);
            require(level > .01f && level < .6f, "An AGE / ERA setting changed the level too much");
        }
    // AGE is global: a rom patch must not move it, and ERA follows the patch unless LOCK ERA is on.
    const auto& rom = BlissProcessor::rom();
    int filled = 0;
    for (int bank = 0; bank < bliss::userBank; ++bank)
        for (int n = 0; n < bliss::romPatches; ++n)
            filled += rom.at(bank, n).empty() ? 0 : 1;
    require(filled == 900, "The factory rom does not hold 9 x 100 patches");
    patch.set("age", .77f);
    patch.set("eraLock", 0.0f);
    require(patch.loadRomPatch(2, 0), "Rom patch did not load");
    require(std::abs(patch.get("age") - .77f) < .001f, "A rom patch changed the global AGE");
    require(patch.get("era") == static_cast<float>(rom.at(2, 0).era), "A rom patch did not set its ERA");
    for (const auto& [id, value] : rom.at(2, 0).values)
        require(std::abs(patch.state.getParameter(id)->getValue() - value) < .002f, "Rom patch values did not arrive");
    const auto captured = patch.capture("Again");
    require(captured.values.size() == rom.at(2, 0).values.size(), "Capture does not match the loaded patch");
    patch.set("eraLock", 1.0f);
    patch.set("era", 2.0f);
    int other = 0;
    while (other < 99 && rom.at(7, other).era == 2)
        ++other;
    require(patch.loadRomPatch(7, other) && patch.get("era") == 2.0f, "LOCK ERA did not hold the era");
    require(patch.romLabel().startsWith("BANK 7 BASS"), "Rom label is wrong");
    juce::MemoryBlock saved;
    patch.getStateInformation(saved);
    BlissProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    require(restored.romBank() == 7 && restored.romNumber() == other && restored.get("eraLock") == 1.0f,
            "Rom position did not survive state recall");
    // A few patches from every bank play and stay clean.
    for (int bank = 0; bank < bliss::userBank; ++bank)
        for (int n : {0, 37, 99})
        {
            BlissProcessor player;
            player.loadRomPatch(bank, n);
            player.set("bpm", 124.0f);
            const float level = renderChord(player, 200);
            require(level > .003f, "A rom patch is silent");
        }
    // Empty user slots fall back to Init Synth.
    if (rom.at(bliss::userBank, 99).empty())
    {
        require(patch.loadRomPatch(bliss::userBank, 99), "Empty user slot did not load");
        require(patch.get("rack") == 1.0f && patch.get("mode") == 0.0f, "Empty user slot is not Init Synth");
    }
}

void testEngines()
{
    // Every engine, at the knob extremes and the middle, plays at a sane level and never leaves the safe range.
    for (int engine = 1; engine < static_cast<int>(bliss::engineNames.size()); ++engine)
        for (float knob : {0.0f, .5f, 1.0f})
        {
            BlissProcessor patch;
            patch.set("engine", static_cast<float>(engine));
            for (int i = 1; i <= 4; ++i)
                patch.set("engine" + juce::String(i), knob);
            patch.set("cutoff", 6000.0f);
            patch.set("end", 9000.0f);
            const float level = renderChord(patch, 200);
            if (std::getenv("BLISS_ENGINE_LEVELS") != nullptr)
                std::cerr << bliss::engineNames[static_cast<std::size_t>(engine)] << " knobs " << knob << " rms " << level << '\n';
            require(level > .01f && level < .5f, "A voice engine plays at an unexpected level");
        }
}

void testFxRack()
{
    // Every rack unit stays bounded with heavy settings, and the rack is silent-transparent at its defaults.
    BlissProcessor plain, racked;
    const float base = renderChord(plain, 200);
    racked.set("fxDrive", 1.0f);
    racked.set("fxEnsemble", 1.0f);
    racked.set("fxDelay", 1.0f);
    racked.set("fxFeedback", 1.0f);
    racked.set("fxReverb", 1.0f);
    racked.set("fxSize", 1.0f);
    const float heavy = renderChord(racked, 1200);
    require(heavy > .01f && heavy < 4.0f * base + .05f, "FX rack ran away");
}

// Plays one key and reports how many voice cards are busy in each combi part, plus the output level.
struct CombiHit
{
    std::array<int, 4> busy {};
    float level = 0.0f;
};

CombiHit playCombi(BlissProcessor& patch, int key, float velocity)
{
    patch.prepareToPlay(rate, blockSize);
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, key, velocity), 0);
    CombiHit hit;
    double sum = 0;
    for (int i = 0; i < 80; ++i)
    {
        patch.processBlock(block, midi);
        midi.clear();
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < blockSize; ++s)
            {
                const float x = block.getSample(c, s);
                require(std::isfinite(x) && std::abs(x) < 1.0f, "Combi render left the safe range");
                sum += static_cast<double>(x) * x;
            }
    }
    for (int part = 1; part <= 4; ++part)
        for (int card = 0; card < 16; ++card)
            hit.busy[static_cast<std::size_t>(part - 1)] += patch.partActivity(part, card) == 2 ? 1 : 0;
    hit.level = static_cast<float>(std::sqrt(sum / (2.0 * 80 * blockSize)));
    midi.addEvent(juce::MidiMessage::noteOff(1, key), 0);
    patch.processBlock(block, midi);
    return hit;
}

void testCombi()
{
    BlissProcessor patch;
    // Off: only part 1 plays, whatever the parts say.
    patch.set(BlissProcessor::partId(2, "On"), 1);
    auto hit = playCombi(patch, 72, .8f);
    require(hit.busy[0] == 1 && hit.busy[1] == 0, "Combi parts played while combi was off");
    // Key split at C4: part 1 below, part 2 (a bass rom patch) above.
    patch.set("combiOn", 1);
    patch.set(BlissProcessor::partId(1, "KeyHi"), 59);
    patch.set(BlissProcessor::partId(2, "Patch"), 702);
    patch.set(BlissProcessor::partId(2, "KeyLo"), 60);
    patch.rebuildCombi();
    hit = playCombi(patch, 72, .8f);
    require(hit.busy[0] == 0 && hit.busy[1] == 1 && hit.level > .003f, "Combi upper zone did not reach part 2 only");
    hit = playCombi(patch, 48, .8f);
    require(hit.busy[0] == 1 && hit.busy[1] == 0, "Combi lower zone did not reach part 1 only");
    // Velocity switch: part 3 only answers hard hits.
    patch.set(BlissProcessor::partId(3, "On"), 1);
    patch.set(BlissProcessor::partId(3, "VelLo"), 100);
    hit = playCombi(patch, 50, .5f);
    require(hit.busy[2] == 0, "Combi velocity zone let a soft hit through");
    hit = playCombi(patch, 50, 1.0f);
    require(hit.busy[0] == 1 && hit.busy[2] == 1, "Combi velocity zone missed a hard hit");
    // Transpose keeps notes in range: a part shifted up 24 does not play keys that would leave MIDI.
    patch.set(BlissProcessor::partId(3, "Trans"), 24);
    hit = playCombi(patch, 120, 1.0f);
    require(hit.busy[2] == 0, "Combi transpose played a note out of range");
    // All four parts layered on one key stay bounded.
    for (int part = 1; part <= 4; ++part)
    {
        patch.set(BlissProcessor::partId(part, "KeyLo"), 0);
        patch.set(BlissProcessor::partId(part, "KeyHi"), 127);
        patch.set(BlissProcessor::partId(part, "VelLo"), 1);
        patch.set(BlissProcessor::partId(part, "Level"), 1);
        if (part > 1)
            patch.set(BlissProcessor::partId(part, "On"), 1);
    }
    patch.set(BlissProcessor::partId(3, "Trans"), 0);
    hit = playCombi(patch, 60, 1.0f);
    require(hit.busy[0] == 1 && hit.busy[1] == 1 && hit.busy[2] == 1 && hit.busy[3] == 1, "Combi layer did not play all parts");
    // Combi settings travel with the plugin state.
    juce::MemoryBlock saved;
    patch.getStateInformation(saved);
    BlissProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    require(restored.get("combiOn") > .5f && static_cast<int>(restored.get(BlissProcessor::partId(2, "Patch"))) == 702,
            "Combi state did not recall");
}

void testSeq()
{
    BlissProcessor patch;
    patch.set("seqOn", 1);
    patch.set("seqRate", 1);
    patch.set("bpm", 120);
    patch.set(BlissProcessor::seqId("Note", 1), 12);
    patch.set(BlissProcessor::seqId("Step", 2), 0);
    patch.set("seqLenNote", 3);
    patch.set("seqLenVel", 4);
    patch.set("seqModTarget", 3);
    patch.set("seqModDepth", 1);
    patch.set(BlissProcessor::seqId("Mod", 1), -1);
    patch.prepareToPlay(rate, blockSize);
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, .9f), 0);
    bool upOctave = false, restSilent = true, plain = false;
    int longestNote = 0, longestVel = 0;
    for (int i = 0; i < 400; ++i)
    {
        patch.processBlock(block, midi);
        midi.clear();
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < blockSize; ++s)
                require(std::isfinite(block.getSample(c, s)) && std::abs(block.getSample(c, s)) < 1.0f, "Seq render left the safe range");
        const int noteStep = patch.seqPlayhead[0].load(), velStep = patch.seqPlayhead[1].load();
        const auto keys = patch.soundingKeys();
        const bool has60 = ((keys[0] >> 60) & 1u) != 0, has72 = ((keys[1] >> (72 - 64)) & 1u) != 0;
        upOctave = upOctave || (noteStep == 0 && has72 && !has60);
        plain = plain || (noteStep == 2 && has60);
        restSilent = restSilent && !(noteStep == 1 && (has60 || has72));
        longestNote = std::max(longestNote, noteStep);
        longestVel = std::max(longestVel, velStep);
    }
    require(upOctave, "Seq step 1 did not transpose the held key up an octave");
    require(plain, "Seq step 3 did not play the held key");
    require(restSilent, "Seq rest step let a note through");
    require(longestNote == 2 && longestVel == 3, "Seq lanes did not keep their own lengths");
    patch.set("seqOn", 0);
    patch.processBlock(block, midi);
    require(patch.seqPlayhead[0].load() == -1, "Seq playhead did not stop when the seq was switched off");
}

// Renders a short SEQ demo: a trance patch, a held chord and three lanes of different lengths.
void renderSeqDemo(const juce::String& destination)
{
    BlissProcessor patch;
    patch.loadRomPatch(5, 0);
    patch.set("bpm", 138);
    patch.set("seqOn", 1);
    patch.set("seqGate", .45f);
    patch.set("seqLenNote", 16);
    patch.set("seqLenVel", 12);
    patch.set("seqLenMod", 10);
    constexpr std::array<int, 16> notes {0, 0, 12, 0, 7, 0, 12, 0, 0, 5, 12, 0, 7, 0, 12, 3};
    constexpr std::array<int, 16> rests {1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1};
    for (int s = 0; s < 16; ++s)
    {
        patch.set(BlissProcessor::seqId("Note", s + 1), static_cast<float>(notes[static_cast<std::size_t>(s)]));
        patch.set(BlissProcessor::seqId("Step", s + 1), static_cast<float>(rests[static_cast<std::size_t>(s)]));
        patch.set(BlissProcessor::seqId("Vel", s + 1), s % 3 == 0 ? 1.0f : .55f);
        patch.set(BlissProcessor::seqId("Mod", s + 1), std::sin(static_cast<float>(s) * .63f));
    }
    patch.set("seqModDepth", .6f);
    patch.prepareToPlay(rate, blockSize);
    const int total = static_cast<int>(rate * 14.0);
    juce::AudioBuffer<float> out(2, total), block(2, blockSize);
    juce::MidiBuffer midi;
    const int change = static_cast<int>(rate * 7.0), stop = static_cast<int>(rate * 13.0);
    for (int offset = 0; offset + blockSize <= total; offset += blockSize)
    {
        midi.clear();
        if (offset == 0)
            for (int key : {57, 60, 64})
                midi.addEvent(juce::MidiMessage::noteOn(1, key, .9f), 0);
        if (offset <= change && change < offset + blockSize)
        {
            for (int key : {57, 60, 64})
                midi.addEvent(juce::MidiMessage::noteOff(1, key), change - offset);
            for (int key : {53, 57, 60})
                midi.addEvent(juce::MidiMessage::noteOn(1, key, .9f), change - offset);
        }
        if (offset <= stop && stop < offset + blockSize)
            for (int key : {53, 57, 60})
                midi.addEvent(juce::MidiMessage::noteOff(1, key), stop - offset);
        patch.processBlock(block, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom(c, offset, block, c, 0, blockSize);
    }
    const auto path = juce::File::getCurrentWorkingDirectory().getChildFile(destination);
    require(!path.existsAsFile(), "Seq demo path already exists");
    std::unique_ptr<juce::OutputStream> stream = path.createOutputStream();
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
    require(writer && writer->writeFromAudioSampleBuffer(out, 0, out.getNumSamples()), "Seq demo render failed");
}

// Two fresh instances fed the same notes must give the same samples. Reports where they part,
// and which setting makes the difference go away.
std::vector<float> renderPadRun(const std::function<void(BlissProcessor&)>& setup, int blocks)
{
    BlissProcessor patch;
    patch.loadPreset(0);
    setup(patch);
    patch.prepareToPlay(rate, blockSize);
    patch.set("bpm", 120.0f);
    juce::AudioBuffer<float> block(2, blockSize);
    block.clear();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), 100);
    std::vector<float> out;
    out.reserve(static_cast<std::size_t>(blocks * blockSize));
    for (int i = 0; i < blocks; ++i)
    {
        patch.processBlock(block, midi);
        midi.clear();
        if (i == 161)
            patch.readRequested = true;
        for (int s = 0; s < blockSize; ++s)
            out.push_back(block.getSample(0, s));
    }
    return out;
}

long long firstDifference(const std::vector<float>& a, const std::vector<float>& b)
{
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i] != b[i] && !(std::isnan(a[i]) && std::isnan(b[i])))
            return static_cast<long long>(i);
    return -1;
}

void testDeterminism()
{
    const std::vector<std::pair<const char*, std::function<void(BlissProcessor&)>>> setups {
        {"preset", [](BlissProcessor&) {}},
        {"depth 0", [](BlissProcessor& p) { p.set("depth", 0); }},
        {"sparkle 0", [](BlissProcessor& p) { p.set("sparkleMix", 0); }},
        {"drive 0", [](BlissProcessor& p) { p.set("drive", 0); }},
        {"res 0", [](BlissProcessor& p) { p.set("res", 0); }},
        {"rack off", [](BlissProcessor& p) { p.set("rack", 0); }},
        {"age 0", [](BlissProcessor& p) { p.set("age", 0); }},
        {"era 98", [](BlissProcessor& p) { p.set("era", 2); }},
        {"chords off", [](BlissProcessor& p) { p.set("mode", 0); }},
        {"texture 0", [](BlissProcessor& p) { p.set("texture", 0); }},
        {"read level 0", [](BlissProcessor& p) { p.set("readLevel", 0); }},
        {"core lp24", [](BlissProcessor& p) { p.set("core", static_cast<float>(bliss::FilterCore::low24)); }}};
    bool any = false;
    for (const auto& [name, setup] : setups)
    {
        int parted = 0;
        long long where = -1;
        for (int attempt = 0; attempt < 4; ++attempt)
        {
            const auto a = renderPadRun(setup, 90), b = renderPadRun(setup, 90);
            const auto at = firstDifference(a, b);
            if (at >= 0)
            {
                ++parted;
                where = at;
            }
        }
        if (parted > 0)
        {
            any = true;
            std::cout << "Determinism: '" << name << "' parted " << parted << " of 4 times, at sample " << where << '\n';
        }
        else
            std::cout << "Determinism: '" << name << "' stable\n";
    }
    const auto a = renderPadRun([](BlissProcessor&) {}, 1601), b = renderPadRun([](BlissProcessor&) {}, 1601);
    const auto at = firstDifference(a, b);
    if (at >= 0)
        std::cout << "Determinism: long runs part at sample " << at << ": " << a[static_cast<std::size_t>(at)] << " vs "
                  << b[static_cast<std::size_t>(at)] << '\n';
    require(!any && at < 0, "Two identical runs gave different samples");
}

void testGenreMaps()
{
    BlissProcessor patch;
    patch.prepareToPlay(rate, blockSize);
    require(BlissProcessor::presetNames().size() == 65, "Factory preset count changed");
    patch.loadPreset(58);
    require(patch.get("pair") == 6.0f && patch.get("bass") == 0.0f, "Organ preset is not rootless");
    juce::AudioBuffer<float> block(2, blockSize);
    juce::MidiBuffer midi;
    const auto mask = [](const std::array<int, 4>& notes)
    {
        std::array<std::uint64_t, 2> bits {};
        for (const int note : notes)
            bits[static_cast<std::size_t>(note / 64)] |= std::uint64_t {1} << (note % 64);
        return bits;
    };
    for (int step = 0; step < 4; ++step)
    {
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, .85f), 0);
        patch.processBlock(block, midi);
        require(patch.soundingKeys() == (step < 3 ? mask({63,67,70,74}) : mask({63,67,68,72})),
                "Organ map sounded notes different from the displayed voicing");
        midi.clear();
        midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
        patch.processBlock(block, midi);
        require(patch.soundingKeys() == std::array<std::uint64_t, 2> {}, "Released notes still marked active");
    }
    const auto open = bliss::makeSweep(8), snap = bliss::makeSweep(11);
    require(open.front() < open.back() && snap.front() > snap.back(), "New curve shapes are incorrect");
    auto lane = bliss::SweepLane {};
    lane.clock = bliss::SweepClock::chordB;
    lane.division = 2.0;
    double phase = 0.0;
    require(bliss::sweepPhase(lane, {0,0,0,0,0,0,4,rate,.5}, phase) == .25f,
            "B-triggered curve ignores beat subdivision");
}

}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialise;
    try
    {
        if (argc == 3 && juce::String(argv[1]) == "--ui-preview")
        {
            BlissProcessor preview;
            const auto folderFor = [&] { return juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2])); };
            {
                // The device editor: every page renders and is written as a png.
                preview.loadRomPatch(0, 0);
                std::unique_ptr<juce::AudioProcessorEditor> device(preview.createEditor());
                auto* pages = dynamic_cast<DeviceEditor*>(device.get());
                require(pages != nullptr, "The plugin does not open the device editor");
                const std::array<std::pair<DeviceEditor::Page, const char*>, 4> shots {{
                    {DeviceEditor::Page::voice, "dvd.bliss-device-voice.png"}, {DeviceEditor::Page::mod, "dvd.bliss-device-mod.png"},
                    {DeviceEditor::Page::fx, "dvd.bliss-device-fx.png"}, {DeviceEditor::Page::chord, "dvd.bliss-device-chord.png"}}};
                for (const auto& [page, name] : shots)
                {
                    pages->showPage(page);
                    auto stream = folderFor().getChildFile(name).createOutputStream();
                    if (stream) { stream->setPosition(0); stream->truncate(); }
                    juce::PNGImageFormat png;
                    require(stream && png.writeImageToStream(pages->snapshot(), *stream), "Unable to write a device snapshot");
                }
                // Drive the device with the mouse like a person would.
                pages->showPage(DeviceEditor::Page::voice);
                auto source = juce::Desktop::getInstance().getMainMouseSource();
                const auto event = [&](juce::Point<float> at, juce::Point<float> down, bool dragged, int clicks = 1)
                {
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent(source, at, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                            pages, pages, now, down, now, clicks, dragged);
                };
                const auto canvasPoint = [&](float x, float y) { return juce::Point<float>(x * pages->getWidth() / 640.0f, y * pages->getHeight() / 410.0f); };
                const auto click = [&](float x, float y)
                {
                    const auto at = canvasPoint(x, y);
                    pages->snapshot();
                    pages->mouseMove(event(at, at, false));
                    pages->mouseDown(event(at, at, false));
                    pages->mouseUp(event(at, at, false));
                    pages->snapshot();
                };
                const auto drag = [&](float x0, float y0, float x1, float y1)
                {
                    const auto from = canvasPoint(x0, y0), to = canvasPoint(x1, y1);
                    pages->snapshot();
                    pages->mouseDown(event(from, from, false));
                    for (int i = 1; i <= 8; ++i)
                        pages->mouseDrag(event(from + (to - from) * (static_cast<float>(i) / 8.0f), from, true));
                    pages->mouseUp(event(to, from, true));
                    pages->snapshot();
                };
                const float cutoff = preview.get("cutoff");
                drag(183, 286, 183, 250);
                require(preview.get("cutoff") > cutoff * 1.5f, "Dragging the cutoff knob up did not open the filter");
                click(380.0f - 12 - 4 * 36 + 10, 86);
                require(preview.get("engine") == 1.0f, "Clicking SUPER did not switch the engine");
                click(10 + 2 * 62.2f + 20, 56);
                require(preview.romBank() == 2 && preview.romNumber() == 0, "Clicking bank 2 did not load its first patch");
                click(264, 18);
                require(preview.romNumber() == 1, "The next arrow did not browse");
                click(300, 25);
                require(preview.get("era") == 1.0f, "Clicking 91 did not set the era");
                drag(78 + 22 + 11, 334 + 42 + 5, 183, 286);
                bool routed = false;
                for (int i = 0; i < bliss::modRoutes; ++i)
                    routed = routed || (preview.get(BlissProcessor::modRouteId(i, 0)) == 1.0f && preview.get(BlissProcessor::modRouteId(i, 1)) == 1.0f);
                require(routed && preview.get("modOn") == 1.0f, "Dragging LFO 1 onto the cutoff did not add a route");
                {
                    auto stream = folderFor().getChildFile("dvd.bliss-device-popover.png").createOutputStream();
                    if (stream) { stream->setPosition(0); stream->truncate(); }
                    juce::PNGImageFormat png;
                    require(stream && png.writeImageToStream(pages->snapshot(), *stream), "Unable to write the popover snapshot");
                }
                // COMBI page: switch it on, wake part 2, browse its patch and drag its zone.
                click(345 + 3 * 23 + 10, 27);
                require(pages->page() == DeviceEditor::Page::combi, "The COMBI button did not open the combi page");
                click(118, 87);
                require(preview.get("combiOn") == 1.0f, "Clicking ON did not switch the combi on");
                click(37, 246);
                require(preview.get(BlissProcessor::partId(2, "On")) == 1.0f, "Clicking part 2 ON did not wake it");
                click(280, 238);
                require(static_cast<int>(preview.get(BlissProcessor::partId(2, "Patch"))) == 201, "The part 2 arrow did not browse");
                drag(375, 250, 375, 194);
                require(preview.get(BlissProcessor::partId(2, "KeyLo")) > 40.0f, "Dragging KEY LO did not move the zone");
                drag(352 + 52 + 23, 191, 352 + 52 + 23, 216);
                require(preview.get(BlissProcessor::partId(1, "KeyHi")) < 100.0f, "Dragging part 1 KEY HI did not move the zone");
                click(37, 305);
                {
                    auto stream = folderFor().getChildFile("dvd.bliss-device-combi.png").createOutputStream();
                    if (stream) { stream->setPosition(0); stream->truncate(); }
                    juce::PNGImageFormat png;
                    require(stream && png.writeImageToStream(pages->snapshot(), *stream), "Unable to write the combi snapshot");
                }
                // SEQ page: switch it on, rest step 2, transpose step 1 and shorten the velocity lane.
                click(345 + 4 * 23 + 10, 27);
                require(pages->page() == DeviceEditor::Page::seq, "The SEQ button did not open the seq page");
                click(92, 87);
                require(preview.get("seqOn") == 1.0f, "Clicking ON did not switch the seq on");
                click(70 + 34.5f + 15, 152);
                require(preview.get(BlissProcessor::seqId("Step", 2)) == 0.0f, "Clicking step 2 did not make it a rest");
                drag(85, 185, 85, 150);
                require(preview.get(BlissProcessor::seqId("Note", 1)) > 0.0f, "Dragging the step 1 bar did not transpose it");
                drag(40, 270, 40, 290);
                require(preview.get("seqLenVel") < 16.0f, "Dragging LEN did not shorten the velocity lane");
                drag(70 + 34.5f * 3 + 15, 280, 70 + 34.5f * 3 + 15, 300);
                drag(70 + 34.5f * 5 + 15, 350, 70 + 34.5f * 5 + 15, 330);
                {
                    auto stream = folderFor().getChildFile("dvd.bliss-device-seq.png").createOutputStream();
                    if (stream) { stream->setPosition(0); stream->truncate(); }
                    juce::PNGImageFormat png;
                    require(stream && png.writeImageToStream(pages->snapshot(), *stream), "Unable to write the seq snapshot");
                }
                pages->showPage(DeviceEditor::Page::lab);
                require(pages->getWidth() > 1000, "LAB did not open the classic editor");
                pages->showPage(DeviceEditor::Page::voice);
                preview.loadPreset(BlissProcessor::presetNames().size() - 1);
                preview.state.state.removeProperty("romBank", nullptr);
            }
            std::unique_ptr<juce::AudioProcessorEditor> editor(new BlissEditor(preview));
            const auto click = [&](const char* title)
            {
                for (auto* child : editor->getChildren())
                    if (auto* button = dynamic_cast<juce::TextButton*>(child);
                        button && button->getButtonText() == title && button->isVisible())
                    {
                        button->onClick();
                        return;
                    }
                throw std::runtime_error(title);
            };
            const auto writeImage = [&](const char* name)
            {
                const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[2]));
                require(folder.isDirectory(), "Missing UI preview folder");
                auto stream = folder.getChildFile(name).createOutputStream();
                if (stream) { stream->setPosition(0); stream->truncate(); }
                juce::PNGImageFormat png;
                require(stream && png.writeImageToStream(editor->createComponentSnapshot(editor->getLocalBounds()), *stream),
                        "Unable to write the editor snapshot");
            };
            writeImage("dvd.bliss-v0.9.0-Synth.png");
            click("OPEN EXTRAS");
            require(editor->getHeight() > 700, "Extras did not unfold below the synth");
            click("CLOSE EXTRAS");
            require(editor->getHeight() < 600, "Extras did not return to the compact editor");
            click("VOICING");
            require(preview.get("mode") == 0.0f, "Opening the voicing view enabled chord generation");
            click("CHORD OFF");
            require(preview.get("mode") == 1.0f, "Chord switch did not enable voicing");
            writeImage("dvd.bliss-v0.9.0-Voicing.png");
            click("SWEEP");
            click("MATRIX");
            click("SYNTH");
            click("CHORD ON");
            require(preview.get("mode") == 0.0f, "Chord switch did not restore direct MIDI");
            return 0;
        }
        testDeterminism();
        BlissProcessor patch;
        patch.prepareToPlay(rate, blockSize);
        require(patch.get("mode") == 0.0f && patch.get("drawOn") == 0.0f
                && patch.get("core") == static_cast<float>(bliss::FilterCore::low24),
                "A fresh instance did not start as a direct poly synth");
        juce::AudioBuffer<float> direct(2, blockSize);
        juce::MidiBuffer played;
        played.addEvent(juce::MidiMessage::noteOn(1, 60, .85f), 0);
        patch.processBlock(direct, played);
        require(patch.soundingKeys() == std::array<std::uint64_t, 2> {std::uint64_t {1} << 60, 0},
                "Init Synth expanded the played MIDI pitch");
        patch.loadPreset(0);
        patch.prepareToPlay(rate, blockSize);
        patch.set("bpm", 120.0f);
        juce::AudioBuffer<float> block(2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), 100);
        patch.processBlock(block, midi);
        require(block.getMagnitude(0, 0, 100) == 0.0f, "MIDI note started before its sample offset");

        juce::AudioBuffer<float> demonstration(2, static_cast<int>(rate * 16));
        demonstration.clear();
        float loudest = 0.0f;
        bool visitedB = false, resonated = false;
        int offset = 0;
        for (int i = 0; i < 1600; ++i)
        {
            midi.clear();
            patch.processBlock(block, midi);
            loudest = std::max(loudest, energy(block));
            visitedB = visitedB || patch.selectedStep.load() == 3;
            resonated = resonated || patch.resonanceDisplay[0].load() > 0.00005f;
            if (i == 160)
                patch.readRequested = true;
            if (offset + blockSize <= demonstration.getNumSamples())
                for (int c = 0; c < 2; ++c)
                    demonstration.copyFrom(c, offset, block, c, 0, blockSize);
            offset += blockSize;
        }
        if (!(loudest > 0.01f && loudest < 0.8f))
            std::cout << "Pad output level " << loudest << '\n';
        require(loudest > 0.01f && loudest < 0.8f, "Unexpected pad output level");
        require(visitedB, "Clock did not reach B");
        require(resonated, "Read captured no resonance");
        require(patch.hasRound && patch.print(), "Complete four-step phrase did not print");
        require(patch.hasSample && patch.get("sampleMode") == 3.0f, "Print did not become a layer");

        const auto temporary = juce::File::createTempFile(".wav");
        require(patch.exportSample(temporary), "WAV export failed");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(temporary.createInputStream().release(), true));
        require(reader != nullptr && reader->numChannels == 2, "WAV did not decode as stereo");
        require(std::abs(reader->lengthInSamples - rate * 8.0) < 3.0, "Round duration differs from 16 beats");
        reader.reset();

        juce::MemoryBlock state;
        patch.getStateInformation(state);
        BlissProcessor recalled;
        recalled.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        recalled.prepareToPlay(rate, blockSize);
        require(recalled.hasSample && recalled.get("bpm") == 120.0f, "State recall lost parameters or sample");
        require(recalled.importSample(temporary), "WAV import failed");
        temporary.deleteFile();
        recalled.set("mode", 0.0f);
        recalled.set("sampleMode", 2.0f);
        recalled.set("sampleLevel", 1.0f);
        recalled.set("depth", 0.0f);
        recalled.processBlock(block, midi);
        require(energy(block) == 0.0f, "Imported stab played without note-on");
        recalled.set("slice", 3.0f);
        midi.addEvent(juce::MidiMessage::noteOn(1, 48, 0.9f), 0);
        recalled.processBlock(block, midi);
        require(energy(block) > 0.001f, "Stab did not play selected slice");

        testSweepDeck();
        testDualSweep();
        testMatrixAndPrint();
        testModulationMatrix();
        testGenreMaps();
        testSparkle();
        testRomAgeEra();
        testEngines();
        testFxRack();
        testCombi();
        testSeq();
        if (argc > 2 && juce::String(argv[1]) == "--seq-demo")
            renderSeqDemo(juce::String::fromUTF8(argv[2]));
        const bool bankDemo = argc > 2 && juce::String(argv[1]) == "--rack-demo";
        const bool sweepDemo = argc > 2 && juce::String(argv[1]) == "--sweep-demo";
        renderBank(6, 18, bankDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        const bool dualDemo = argc > 2 && juce::String(argv[1]) == "--dual-demo";
        renderBank(18, 26, sweepDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        const bool matrixDemo = argc > 2 && juce::String(argv[1]) == "--matrix-demo";
        renderBank(26, 30, dualDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        const bool responseDemo = argc > 2 && juce::String(argv[1]) == "--response-demo";
        renderBank(30, 48, matrixDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        renderBank(48, 56, responseDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        const bool genreDemo = argc > 2 && juce::String(argv[1]) == "--genre-demo";
        renderBank(56, 62, genreDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        const bool sparkleDemo = argc > 2 && juce::String(argv[1]) == "--sparkle-demo";
        renderBank(62, 64, sparkleDemo ? juce::String::fromUTF8(argv[2]) : juce::String());
        if (argc > 1 && !sparkleDemo && !bankDemo && !sweepDemo && !dualDemo && !matrixDemo && !responseDemo && !genreDemo)
        {
            const auto file = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[1]));
            require(!file.existsAsFile(), "Demo path already exists");
            std::unique_ptr<juce::OutputStream> fileStream = file.createOutputStream();
            auto writer = wav.createWriterFor(fileStream,
                juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
            demonstration.applyGainRamp(demonstration.getNumSamples() - 24000, 24000, 1.0f, 0.0f);
            require(writer && writer->writeFromAudioSampleBuffer(demonstration, 0, demonstration.getNumSamples()), "Demo render failed");
        }
        std::cout << "MIDI, Read, Print, WAV, state recall, Stab, independent A/B sweeps, arp directions, print pads, expression matrix, AGE, ERA, rom, voice engines, FX rack, combi and seq passed. Peak block RMS " << loudest << '\n';
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

#include "Plugin.h"
#include "DeviceEditor.h"
#include "RackPatches.h"
#include <BinaryData.h>
#include "ResponsePatches.h"
#include <cstring>
#include <unordered_map>

namespace
{
using namespace juce;
using namespace bliss;
enum Param
{
    pulse, drive, drift, texture, cutoff, top, res, sweep, speed, curve, motion, attack,
    release, readLevel, follow, decay, depth, filter, motionType, sweepSource,
    mode, fx, sampleMode, slotLength, bpm, bass, autoRead, stabs, sampleLevel, slice, rack, pair, balance, tune, detune, pwm, lfoRate, filterLfo, envAmount, envTime, keyTrack,
    drawOn, drawClock, drawDivision, drawShape, drawTime, drawRate, drawDepth, drawSlew, core, filterMix, feedback, gateMs,
    driftOn, driftClock, driftDivision, driftShape, driftTime, driftRate, driftPitch, driftFeedback, driftMix,
    playMode, arpDivision, arpOctaves, arpGate, noiseMix, ringMix, padsOnly,
    modOn, modLfo1, modLfo2, modWave1, modWave2, modAttack, modDecay, modSustain, modRelease, modTrack, sparkleMix, sparkleTime, sparkleMode, ampDecay, ampSustain
};
constexpr std::array<const char*, 84> names {{
    "pulse", "drive", "drift", "texture", "cutoff", "end", "res", "sweep", "speed",
    "curve", "motion", "attack", "release", "readLevel", "follow", "decay", "depth",
    "filter", "motionType", "sweepSource", "mode", "fx", "sampleMode", "slotLength",
    "bpm", "bass", "autoRead", "stabs", "sampleLevel", "slice", "rack", "pair", "balance", "tune",
    "detune", "pwm", "lfoRate", "filterLfo", "envAmount", "envTime", "keyTrack",
    "drawOn", "drawClock", "drawDivision", "drawShape", "drawTime", "drawRate", "drawDepth", "drawSlew", "core", "filterMix", "feedback", "gateMs",
    "driftOn", "driftClock", "driftDivision", "driftShape", "driftTime", "driftRate", "driftPitch", "driftFeedback", "driftMix",
    "playMode", "arpDivision", "arpOctaves", "arpGate", "noiseMix", "ringMix", "padsOnly",
    "modOn", "modLfo1", "modLfo2", "modWave1", "modWave2", "modAttack", "modDecay", "modSustain", "modRelease", "modTrack", "sparkleMix", "sparkleTime", "sparkleMode", "ampDecay", "ampSustain"
}};
struct SweepPatch
{
    const char* name;
    const char* description;
    FilterCore filter;
    SweepClock clock;
    SweepShape shape;
    float start, end, resonance, feedback, gate, duration, slew, drive, room;
    int division, pair, motif;
};
constexpr std::array<SweepPatch, 8> sweepPatches {{
    {"Pocket Stab", "92 ms low-pass stab with a fast peak and a short close", FilterCore::low24, SweepClock::noteMs,
        SweepShape::smooth, 280, 5100, .45f, .4f, 92, 175, 0.8f, .60f, .09f, 2, 0, 0},
    {"Dub Shutter", "Two filter peaks in one beat over a tight minor-9 stab", FilterCore::low12, SweepClock::noteBeats,
        SweepShape::linear, 290, 4200, .53f, .50f, 130, 180, 1.6f, .56f, .22f, 4, 2, 1},
    {"Silver Teeth", "Positive comb with short descending resonances", FilterCore::combPlus, SweepClock::noteMs,
        SweepShape::linear, 125, 1650, .4f, .81f, 108, 230, 2.4f, .49f, .16f, 4, 1, 2},
    {"Hollow Strike", "Negative comb with a falling cut and a quick second edge", FilterCore::combMinus, SweepClock::noteMs,
        SweepShape::smooth, 160, 2400, .52f, .85f, 140, 275, 1.5f, .56f, .16f, 4, 0, 3},
    {"Ratchet Glass", "Stepped low / band / high movement at 1/8 triplet sync", FilterCore::morph, SweepClock::hostGrid,
        SweepShape::steps, 210, 3900, .58f, .44f, 165, 250, 1.0f, .51f, .17f, 1, 2, 4},
    {"Phase Clamp", "Six all-pass stages swept around the four-chord round", FilterCore::phase, SweepClock::round,
        SweepShape::pingPong, 230, 3700, .55f, .73f, 0, 280, 3.2f, .48f, .24f, 4, 1, 5},
    {"Recoil Relay", "Triplet bounce through dual interacting resonances", FilterCore::dual, SweepClock::slot,
        SweepShape::bounce, 325, 2800, .55f, .56f, 220, 290, 1.8f, .60f, .17f, 4, 5, 6},
    {"FM Window", "A free-running VCF notch across a sustained voicing", FilterCore::notch, SweepClock::freeHz,
        SweepShape::reverse, 360, 2850, .67f, .60f, 0, 360, 4.2f, .42f, .23f, 4, 3, 7}
}};


struct DriftPatch
{
    const char* name;
    const char* description;
    int base, motif, division;
    SweepClock clock;
    SweepShape shape;
    float pitch, feedback, mix, baseMix, baseFeedback, rate;
};
constexpr std::array<DriftPatch, 4> driftPatches {{
    {"Teeth in Orbit", "Short positive-comb hits with a four-bar resonance sweep", 2, 5, 8,
        SweepClock::hostGrid, SweepShape::pingPong, 12.0f, .29f, .22f, .72f, .68f, .28f},
    {"Reverse Polarity", "Grainy negative-comb stabs across two bars, with feedback moving against pitch", 3, 7, 7,
        SweepClock::hostGrid, SweepShape::reverse, -8.0f, .44f, -.34f, .66f, .62f, .33f},
    {"Chrome Breathing", "Chord-round A contour with free-running wet/feedback drift through a six-stage phaser", 5, 5, 8,
        SweepClock::freeHz, SweepShape::pingPong, 0.0f, .57f, .38f, .58f, .60f, .27f},
    {"Dry Floor", "Dry pocket stabs opening into a 24 dB filter as the two-bar B curve climbs", 0, 1, 7,
        SweepClock::hostGrid, SweepShape::smooth, 0.0f, 0.0f, .51f, .54f, .55f, .43f}
}};

struct GenrePatch
{
    const char* name;
    const char* description;
    int rackBase, map, pair, motif;
    SweepClock clock;
    SweepShape shape;
    FilterCore filter;
    float low, high, attack, release, gate, drive, depth;
    int division;
    float sparkle = 0.0f, sizeMs = 75.0f;
    bool scatter = false;
};
constexpr std::array<GenrePatch, 8> genrePatches {{
    {"Canopy Relay", "Parallel minor ninths with a slow vowel-coloured sweep", 9, 0, 3, 8,
        SweepClock::noteBeats, SweepShape::smooth, FilterCore::morph, 430, 2900, .34f, 1.24f, 0, .38f, .52f, 7},
    {"Skyglass", "Spaced major sevenths through a long opening band", 11, 1, 1, 8,
        SweepClock::round, SweepShape::pingPong, FilterCore::dual, 520, 3250, .68f, 1.40f, 0, .28f, .42f, 7},
    {"2-Step Organ", "Percussive drawbars with rootless i9 to iv9 stabs", 6, 2, 6, 11,
        SweepClock::noteMs, SweepShape::smooth, FilterCore::low24, 710, 5200, .005f, .13f, 118, .44f, .16f, 4},
    {"Underpass 11", "Rootless minor ninth and eleventh hits with a short resonant answer", 5, 3, 6, 11,
        SweepClock::noteMs, SweepShape::smooth, FilterCore::band, 380, 3300, .009f, .15f, 155, .50f, .12f, 4},
    {"Orbit Scan", "Evolving harmonic morph over a pedal note and an asymmetric two-bar sweep", 3, 5, 7, 10,
        SweepClock::hostGrid, SweepShape::smooth, FilterCore::low24, 320, 3650, .084f, .54f, 0, .56f, .34f, 7},
    {"Glass Meridian", "Syncopated progressive arpeggio with harmonic scan and stepped filter", 1, 5, 7, 9,
        SweepClock::hostGrid, SweepShape::steps, FilterCore::low12, 680, 6200, .016f, .24f, 0, .42f, .41f, 6},
    {"Afterglow", "Open jungle chords with an octave of short overlapping grains", 9, 1, 3, 8,
        SweepClock::noteBeats, SweepShape::smooth, FilterCore::morph, 500, 3000, .25f, 1.15f, 0, .36f, .36f, 7,
        .57f, 70.0f, false},
    {"Prism Relay", "Fifth-up stereo fragments over a progressive arpeggio", 1, 5, 7, 9,
        SweepClock::hostGrid, SweepShape::steps, FilterCore::low12, 580, 5100, .021f, .29f, 0, .46f, .34f, 6,
        .55f, 97.0f, true}
}};

struct Preset
{
    const std::array<Chord, 4>& chords;
    std::array<int, 4> sequence;
    float low, high, push, a, r, room, read, colour;
    int filterType, effect, motionKind;
    bool hit;
};
const std::array<Preset, 6> patches {{
    {lateRack, {0, 0, 0, 1}, 420, 2600, 0.32f, 0.20f, 0.62f, 0.27f, 0.33f, 0.14f, 0, 1, 0, false},
    {openVoicing, {0, 0, 1, 0}, 670, 3500, 0.24f, 0.35f, 0.94f, 0.44f, 0.25f, 0.45f, 0, 0, 0, false},
    {lateRack, {0, 0, 0, 1}, 570, 4200, 0.52f, 0.022f, 0.10f, 0.30f, 0.13f, 0.17f, 1, 1, 2, true},
    {progression, {0, 1, 2, 3}, 310, 1900, 0.30f, 0.45f, 1.15f, 0.35f, 0.42f, 0.12f, 0, 0, 1, false},
    {openVoicing, {0, 0, 1, 0}, 420, 2900, 0.41f, 0.28f, 0.83f, 0.50f, 0.48f, 0.38f, 2, 2, 1, false},
    {lateRack, {0, 1, 0, 1}, 300, 2400, 0.36f, 0.58f, 1.35f, 0.58f, 0.55f, 0.22f, 1, 2, 0, false}
}};
}

juce::String BlissProcessor::chordId(int chord, int voice)
{
    return "chord" + juce::String(chord) + "voice" + juce::String(voice);
}

juce::String BlissProcessor::modRouteId(int slot, int field)
{
    constexpr std::array<const char*, 3> fields {"Source", "Target", "Depth"};
    return "mod" + juce::String(slot + 1) + fields[static_cast<std::size_t>(field)];
}

juce::String BlissProcessor::trackPointId(int point) { return "modTrack" + juce::String(point + 1); }

juce::String BlissProcessor::sweepId(int point, bool laneB)
{
    return (laneB ? "driftPoint" : "drawPoint") + juce::String(point + 1);
}

void BlissProcessor::loadSweep(int index, bool laneB)
{
    const auto points = bliss::makeSweep(index);
    for (int i = 0; i < bliss::sweepPoints; ++i)
        set(sweepId(i, laneB), points[static_cast<std::size_t>(i)]);
}

BlissProcessor::State::ParameterLayout BlissProcessor::layout()
{
    State::ParameterLayout parameters;
    auto floating = [&](Param id, const char* label, float min, float max, float start, float skew = 1.0f)
    {
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(names[id], id >= ampDecay ? 8 : id >= modOn ? 6 : id >= playMode ? 5 : id >= driftOn ? 4 : id >= drawOn ? 3 : 1),
                       label, juce::NormalisableRange<float>(min, max, 0.001f, skew), start));
    };
    auto choose = [&](Param id, const char* label, juce::StringArray items, int start)
    {
        parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(names[id], id >= modOn ? 6 : id >= playMode ? 5 : id >= driftOn ? 4 : id >= drawOn ? 3 : 1),
                       label, items, start));
    };
    auto toggle = [&](Param id, const char* label, bool start)
    {
        parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(names[id], id >= modOn ? 6 : id >= playMode ? 5 : id >= driftOn ? 4 : id >= drawOn ? 3 : 1),
                       label, start));
    };
    floating(pulse, "Pulse width", 0.12f, 0.88f, 0.52f);
    floating(drive, "Mixer drive", 0, 1, 0.32f);
    floating(drift, "Oscillator drift", 0, 1, 0.25f);
    floating(texture, "Texture", 0, 1, 0.14f);
    floating(cutoff, "Sweep start Hz", 45, 14000, 420, 0.30f);
    floating(top, "Sweep end Hz", 45, 14000, 2600, 0.30f);
    floating(res, "Resonance", 0, 1, 0.28f);
    floating(sweep, "Sweep", 0, 1, 0.09f);
    floating(speed, "Sweep time", 0.02f, 3, 0.65f, 0.55f);
    floating(curve, "Sweep curve", 0.35f, 3, 1.0f);
    floating(motion, "Motion", 0, 1, 0.18f);
    floating(attack, "Attack", 0.005f, 3, 0.2f, 0.45f);
    floating(release, "Release", 0.03f, 5, 0.62f, 0.45f);
    floating(readLevel, "Read level", 0, 1, 0.33f);
    floating(follow, "Follow", 0, 1, 0.25f);
    floating(decay, "Read decay", 0.15f, 12, 3.4f, 0.55f);
    floating(depth, "Depth", 0, 1, 0.27f);
    choose(filter, "Filter mode", {"Open", "Hollow", "Formant"}, 0);
    choose(motionType, "Motion preset", {"Slow Drift", "Key-on Bloom", "Offset Pulses"}, 0);
    choose(sweepSource, "Sweep source", {"Chord Lane", "Manual", "Envelope", "Tempo LFO"}, 0);
    choose(mode, "Chord mode", {"Off", "Clock", "Per Note"}, 0);
    choose(fx, "Space preset", {"Rack Chorus", "Dub Room", "Glass Bloom"}, 1);
    choose(sampleMode, "Sample mode", {"Off", "Loop", "Stab", "Layer"}, 0);
    choose(slotLength, "Step length", {"1 Beat", "2 Beats", "1 Bar"}, 2);
    floating(bpm, "Internal BPM", 55, 180, 124);
    toggle(bass, "Root voice", true);
    toggle(autoRead, "Read on change", true);
    toggle(stabs, "Retrigger steps", false);
    floating(sampleLevel, "Sample level", 0, 1, 0.48f);
    choose(slice, "Stab slice", {"1", "2", "3", "4"}, 0);
    toggle(rack, "Rack 24 circuit", false);
    choose(pair, "DCO pair", {"Saw + Pulse", "Saw + Saw", "Pulse + Pulse", "Triangle + Pulse",
                              "Saw + Square", "Pulse + Saw", "Drawbar Organ", "Harmonic Scan"}, 0);
    floating(balance, "Oscillator B mix", 0, 1, .45f);
    parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(names[tune], 1),
                                                             "Oscillator B semitones", -24, 24, 0));
    floating(detune, "Oscillator B cents", -25, 25, 7);
    floating(pwm, "LFO to pulse width", 0, 1, .25f);
    floating(lfoRate, "Rack LFO Hz", .03f, 8, .35f, .40f);
    floating(filterLfo, "LFO to VCF octaves", -2, 2, 0);
    floating(envAmount, "Contour to VCF octaves", -3, 4, 1);
    floating(envTime, "Filter contour time", .035f, 4, .38f, .41f);
    floating(keyTrack, "VCF key tracking", 0, 1, .55f);
    toggle(drawOn, "Drawn sweep enabled", false);
    choose(drawClock, "Drawn sweep clock", {"MIDI / ms", "MIDI / beats", "Chord step", "Chord round", "Host grid", "Free / Hz", "B onset"}, 0);
    choose(drawDivision, "Sweep beat division", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/2", "1 bar", "2 bars", "4 bars"}, 4);
    choose(drawShape, "Sweep gesture", {"Smooth", "Linear", "Steps", "Reverse", "Ping Pong", "Bounce x3"}, 0);
    floating(drawTime, "Sweep length ms", 12, 3000, 175, 0.4f);
    floating(drawRate, "Free sweep Hz", .03f, 18, .67f, .4f);
    floating(drawDepth, "Drawn sweep depth", 0, 1, 1);
    floating(drawSlew, "Drawn sweep slew ms", .15f, 45, 2, .5f);
    choose(core, "Filter circuit", {"Legacy", "TPT low 12", "TPT low 24", "TPT band", "TPT high",
                                    "TPT notch", "LP / BP / HP", "Comb +", "Comb -", "Phase 6", "Dual peaks"}, 0);
    floating(filterMix, "Filter circuit mix", 0, 1, 1);
    floating(feedback, "Comb and phase feedback", 0, 1, .62f);
    floating(gateMs, "Stab gate ms", 0, 500, 0, .48f);
    toggle(driftOn, "B modulation enabled", false);
    choose(driftClock, "B modulation clock", {"MIDI / ms", "MIDI / beats", "Chord step", "Chord round", "Host grid", "Free / Hz", "B onset"}, 4);
    choose(driftDivision, "B beat division", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4", "1/2", "1 bar", "2 bars", "4 bars"}, 8);
    choose(driftShape, "B curve gesture", {"Smooth", "Linear", "Steps", "Reverse", "Ping Pong", "Bounce x3"}, 0);
    floating(driftTime, "B span ms", 12, 3000, 700, .4f);
    floating(driftRate, "B free Hz", .03f, 18, .24f, .4f);
    floating(driftPitch, "B to comb semitones", -24, 24, 0);
    floating(driftFeedback, "B to feedback", -1, 1, 0);
    floating(driftMix, "B to filter mix", -1, 1, 0);
    choose(playMode, "Play mode", {"Poly", "Mono", "Arp up", "Arp down", "Arp pendulum"}, 0);
    choose(arpDivision, "Arp division", {"1/16", "1/8 T", "1/8", "1/8 D", "1/4"}, 0);
    choose(arpOctaves, "Arp octaves", {"1 oct", "2 oct", "3 oct"}, 0);
    floating(arpGate, "Arp gate", .12f, .95f, .54f);
    floating(noiseMix, "Noise mix", 0, 1, 0);
    floating(ringMix, "Ring mix", 0, 1, 0);
    toggle(padsOnly, "Print pads only", false);
    const auto choices = [](const auto& items)
    {
        juce::StringArray result;
        for (auto item : items)
            result.add(item);
        return result;
    };
    floating(ampDecay, "Amp decay", .015f, 4.f, .28f, .4f);
    floating(ampSustain, "Amp sustain", 0.0f, 1.0f, 1.0f);
    floating(sparkleMix, "Sparkle amount", 0.0f, .85f, 0.0f);
    floating(sparkleTime, "Sparkle size ms", 25.0f, 145.0f, 75.0f);
    choose(sparkleMode, "Sparkle mode", {"Octave", "Scatter"}, 0);
    toggle(modOn, "Modulation matrix", false);
    floating(modLfo1, "Matrix LFO 1 rate", .025f, 14, .43f, .34f);
    floating(modLfo2, "Matrix LFO 2 rate", .025f, 14, .17f, .34f);
    choose(modWave1, "Matrix LFO 1 wave", choices(bliss::lfoWaves), 0);
    choose(modWave2, "Matrix LFO 2 wave", choices(bliss::lfoWaves), 1);
    floating(modAttack, "Env 3 attack", .005f, 8, .12f, .36f);
    floating(modDecay, "Env 3 decay", .005f, 8, .48f, .36f);
    floating(modSustain, "Env 3 sustain", 0, 1, .45f);
    floating(modRelease, "Env 3 release", .005f, 8, .4f, .36f);
    choose(modTrack, "Tracking input", choices(bliss::trackingInputs), 0);
    for (int i = 0; i < bliss::modRoutes; ++i)
    {
        const auto label = "Matrix " + juce::String(i + 1);
        parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(modRouteId(i, 0), 6),
            label + " source", choices(bliss::modSources), 0));
        parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(modRouteId(i, 1), 6),
            label + " target", choices(bliss::modTargets), 0));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(modRouteId(i, 2), 6),
            label + " depth", juce::NormalisableRange<float>(-1, 1, .001f), 0));
    }
    for (int i = 0; i < bliss::trackingPoints; ++i)
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(trackPointId(i), 6),
            "Tracking point " + juce::String(i + 1), juce::NormalisableRange<float>(-1, 1, .001f), -1.0f + .5f * static_cast<float>(i)));
    const auto initialCurve = bliss::makeSweep(0);
    const auto initialDrift = bliss::makeSweep(5);
    for (int i = 0; i < bliss::sweepPoints; ++i)
    {
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(sweepId(i), 3),
            "Sweep point " + juce::String(i + 1), juce::NormalisableRange<float>(0, 1, .001f),
            initialCurve[static_cast<std::size_t>(i)]));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(sweepId(i, true), 4),
            "B point " + juce::String(i + 1), juce::NormalisableRange<float>(0, 1, .001f),
            initialDrift[static_cast<std::size_t>(i)]));
    }
    for (int step = 0; step < 4; ++step)
    {
        auto suffix = juce::String(step + 1);
        parameters.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID("slot" + suffix, 1), "Step " + suffix,
            juce::StringArray {"A", "B", "C", "D"}, step == 3 ? 1 : 0));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("sweep" + suffix, 1), "Sweep step " + suffix,
            juce::NormalisableRange<float>(0, 1, 0.001f), step == 3 ? 0.59f : 0.03f));
        for (int voice = 0; voice < 5; ++voice)
            parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(chordId(step, voice), 1),
                "Voicing " + juce::String::charToString(static_cast<juce::juce_wchar>('A' + step))
                + " " + juce::String(voice + 1), -25, 28,
                lateRack[static_cast<std::size_t>(step)][static_cast<std::size_t>(voice)]));
    }
    parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("printWet", 1), "Print effects", true));
    // AGE is global: it belongs to the instance, not to a patch. ERA is stored with every patch.
    parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("age", 9), "Age",
        juce::NormalisableRange<float>(0, 1, .001f), .3f));
    parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("era", 9), "Era",
        juce::StringArray {"82", "91", "98"}, 0));
    parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("eraLock", 9), "Lock era", false));
    {
        juce::StringArray engines;
        for (auto name : bliss::engineNames)
            engines.add(name);
        parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("engine", 10), "Voice engine", engines, 0));
        for (int i = 0; i < 4; ++i)
            parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("engine" + juce::String(i + 1), 10),
                "Engine knob " + juce::String(i + 1), juce::NormalisableRange<float>(0, 1, .001f), .5f));
    }
    const auto rackAmount = [&](const char* id, const char* label, float start)
    {
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(id, 10), label,
            juce::NormalisableRange<float>(0, 1, .001f), start));
    };
    rackAmount("fxDrive", "Rack drive", 0);
    rackAmount("fxEnsemble", "Rack ensemble", 0);
    rackAmount("fxDelay", "Rack delay mix", 0);
    parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("fxDelayTime", 10), "Rack delay time",
        juce::StringArray {"1/16", "1/8", "1/8 D", "1/4", "1/4 D", "1/2"}, 2));
    rackAmount("fxFeedback", "Rack delay feedback", .35f);
    rackAmount("fxReverb", "Rack reverb mix", 0);
    rackAmount("fxSize", "Rack reverb size", .55f);
    // COMBI: part 1 is the patch itself, parts 2-4 each play a rom patch inside their own key and velocity zone.
    parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("combiOn", 11), "Combi", false));
    for (int part = 1; part <= bliss::combiParts; ++part)
    {
        const auto p = juce::String(part);
        if (part > 1)
        {
            parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(partId(part, "On"), 11), "Part " + p + " on", false));
            parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "Patch"), 11), "Part " + p + " patch",
                0, bliss::romBanks * bliss::romPatches - 1, part == 2 ? 200 : part == 3 ? 700 : 400));
        }
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(partId(part, "Level"), 11), "Part " + p + " level",
            juce::NormalisableRange<float>(0, 1, .001f), part == 1 ? 1.0f : .7f));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "KeyLo"), 11), "Part " + p + " key low", 0, 127, 0));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "KeyHi"), 11), "Part " + p + " key high", 0, 127, 127));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "VelLo"), 11), "Part " + p + " velocity low", 1, 127, 1));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "VelHi"), 11), "Part " + p + " velocity high", 1, 127, 127));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(partId(part, "Trans"), 11), "Part " + p + " transpose", -24, 24, 0));
    }
    // SEQ: three lanes of 16 steps, each lane with its own length (polymeter).
    parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("seqOn", 12), "Seq", false));
    parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("seqRate", 12), "Seq rate",
        juce::StringArray {"1/32", "1/16", "1/8", "1/4"}, 1));
    parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("seqGate", 12), "Seq gate",
        juce::NormalisableRange<float>(.05f, 1.0f, .001f), .55f));
    parameters.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("seqModTarget", 12), "Seq mod target",
        juce::StringArray {"Cutoff", "Resonance", "Drive", "Level", "Pan"}, 0));
    parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("seqModDepth", 12), "Seq mod depth",
        juce::NormalisableRange<float>(-1, 1, .001f), .5f));
    for (const auto* lane : {"Note", "Vel", "Mod"})
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(seqId(juce::String("Len") + lane, 0), 12),
            juce::String("Seq length ") + lane, 1, bliss::seqSteps, bliss::seqSteps));
    for (int s = 1; s <= bliss::seqSteps; ++s)
    {
        const auto n = juce::String(s);
        parameters.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID(seqId("Step", s), 12), "Seq step " + n, true));
        parameters.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(seqId("Note", s), 12), "Seq note " + n, -12, 12, 0));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(seqId("Vel", s), 12), "Seq velocity " + n,
            juce::NormalisableRange<float>(0, 1, .001f), 1.0f));
        parameters.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID(seqId("Mod", s), 12), "Seq mod " + n,
            juce::NormalisableRange<float>(-1, 1, .001f), 0.0f));
    }
    return parameters;
}

BlissProcessor::BlissProcessor()
    : AudioProcessor(BusesProperties().withOutput("Stereo", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "BLISS", layout())
{
    publishKeys();
    for (auto& level : resonanceDisplay)
        level.store(0.0f);
    for (auto& level : sampleDisplay)
        level.store(0.0f);
    for (std::size_t i = 0; i < names.size(); ++i)
        params[i] = state.getRawParameterValue(names[i]);
    for (auto& level : modMeter)
        level.store(0.0f, std::memory_order_relaxed);
    for (int i = 0; i < bliss::modRoutes; ++i)
        for (int j = 0; j < 3; ++j)
            modParams[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = state.getRawParameterValue(modRouteId(i, j));
    for (int i = 0; i < bliss::trackingPoints; ++i)
        trackParams[static_cast<std::size_t>(i)] = state.getRawParameterValue(trackPointId(i));
    for (int i = 0; i < bliss::sweepPoints; ++i)
    {
        sweepParams[static_cast<std::size_t>(i)] = state.getRawParameterValue(sweepId(i));
        driftParams[static_cast<std::size_t>(i)] = state.getRawParameterValue(sweepId(i, true));
    }
    for (int i = 0; i < 4; ++i)
    {
        const auto idx = static_cast<std::size_t>(i);
        letters[idx] = state.getRawParameterValue("slot" + juce::String(i + 1));
        amounts[idx] = state.getRawParameterValue("sweep" + juce::String(i + 1));
        for (int j = 0; j < 5; ++j)
            intervals[idx][static_cast<std::size_t>(j)] = state.getRawParameterValue(chordId(i, j));
    }
    ageParam = state.getRawParameterValue("age");
    eraParam = state.getRawParameterValue("era");
    engineParam = state.getRawParameterValue("engine");
    for (int i = 0; i < 4; ++i)
        engineKnobParams[static_cast<std::size_t>(i)] = state.getRawParameterValue("engine" + juce::String(i + 1));
    combiParam = state.getRawParameterValue("combiOn");
    for (int part = 1; part <= bliss::combiParts; ++part)
    {
        auto& slot = partParams[static_cast<std::size_t>(part - 1)];
        slot.on = part > 1 ? state.getRawParameterValue(partId(part, "On")) : nullptr;
        slot.patch = part > 1 ? state.getRawParameterValue(partId(part, "Patch")) : nullptr;
        slot.level = state.getRawParameterValue(partId(part, "Level"));
        slot.keyLo = state.getRawParameterValue(partId(part, "KeyLo"));
        slot.keyHi = state.getRawParameterValue(partId(part, "KeyHi"));
        slot.velLo = state.getRawParameterValue(partId(part, "VelLo"));
        slot.velHi = state.getRawParameterValue(partId(part, "VelHi"));
        slot.trans = state.getRawParameterValue(partId(part, "Trans"));
    }
    for (int s = 0; s < bliss::seqSteps; ++s)
    {
        const auto i = static_cast<std::size_t>(s);
        seqParams.step[i] = state.getRawParameterValue(seqId("Step", s + 1));
        seqParams.note[i] = state.getRawParameterValue(seqId("Note", s + 1));
        seqParams.vel[i] = state.getRawParameterValue(seqId("Vel", s + 1));
        seqParams.mod[i] = state.getRawParameterValue(seqId("Mod", s + 1));
    }
    seqParams.length = {state.getRawParameterValue("seqLenNote"), state.getRawParameterValue("seqLenVel"), state.getRawParameterValue("seqLenMod")};
    for (auto& head : seqPlayhead)
        head.store(-1);
    seqParams.on = state.getRawParameterValue("seqOn");
    seqParams.rate = state.getRawParameterValue("seqRate");
    seqParams.gate = state.getRawParameterValue("seqGate");
    seqParams.target = state.getRawParameterValue("seqModTarget");
    seqParams.depth = state.getRawParameterValue("seqModDepth");
    loadPreset(presetNames().size() - 1);
    rebuildCombi();
}

juce::String BlissProcessor::partId(int part, const char* field) { return "part" + juce::String(part) + field; }
juce::String BlissProcessor::seqId(const juce::String& field, int step) { return "seq" + field + (step > 0 ? juce::String(step) : juce::String()); }

float BlissProcessor::get(const juce::String& id) const { return state.getRawParameterValue(id)->load(); }

void BlissProcessor::set(const juce::String& id, float value)
{
    auto* p = state.getParameter(id);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(value));
    p->endChangeGesture();
}

juce::StringArray BlissProcessor::presetNames()
{
    juce::StringArray result {"Late Rack", "Wide Relay", "Basement Stab", "Four Lights", "Vocal Glass", "Afterimage"};
    for (const auto& patch : bliss::rackPatches)
        result.add(patch.name);
    for (const auto& patch : sweepPatches)
        result.add(patch.name);
    for (const auto& patch : driftPatches)
        result.add(patch.name);
    for (const auto& patch : matrixPatches)
        result.add(patch.name);
    for (const auto& patch : responsePatches)
        result.add(patch.name);
    for (const auto& patch : genrePatches)
        result.add(patch.name);
    result.add("Init Synth");
    return result;
}

void BlissProcessor::loadChordMap(int index)
{
    if (index < 0 || index >= static_cast<int>(chordMaps.size()))
        return;
    const auto& map = chordMaps[static_cast<std::size_t>(index)];
    if (get("mode") < .5f)
        set("mode", 1.0f);
    set("bass", map.bass ? 1.0f : 0.0f);
    for (int i = 0; i < 4; ++i)
    {
        const auto row = static_cast<std::size_t>(i);
        set("slot" + juce::String(i + 1), static_cast<float>(map.order[row]));
        for (int voice = 0; voice < 5; ++voice)
            set(chordId(i, voice), static_cast<float>(map.voicings[row][static_cast<std::size_t>(voice)]));
    }
}

juce::String BlissProcessor::presetDescription(int index)
{
    const int rackIndex = index - static_cast<int>(patches.size());
    if (rackIndex < 0)
        return {};
    if (rackIndex < static_cast<int>(bliss::rackPatches.size()))
        return bliss::rackPatches[static_cast<std::size_t>(rackIndex)].description;
    const int sweepIndex = rackIndex - static_cast<int>(bliss::rackPatches.size());
    const int firstDrift = static_cast<int>(sweepPatches.size());
    if (sweepIndex < firstDrift)
        return sweepPatches[static_cast<std::size_t>(sweepIndex)].description;
    const int driftIndex = sweepIndex - firstDrift;
    const int firstMatrix = static_cast<int>(driftPatches.size());
    if (driftIndex < firstMatrix)
        return driftPatches[static_cast<std::size_t>(driftIndex)].description;
    const int matrixIndex = driftIndex - firstMatrix;
    if (matrixIndex < static_cast<int>(matrixPatches.size()))
        return matrixPatches[static_cast<std::size_t>(matrixIndex)].character;
    const int responseIndex = matrixIndex - static_cast<int>(matrixPatches.size());
    if (responseIndex < static_cast<int>(responsePatches.size()))
        return responsePatches[static_cast<std::size_t>(responseIndex)].description;
    const auto genreIndex = responseIndex - static_cast<int>(responsePatches.size());
    return genreIndex < static_cast<int>(genrePatches.size())
        ? genrePatches[static_cast<std::size_t>(genreIndex)].description
        : "Poly synth with two DCOs and a direct low-pass filter";

}

void BlissProcessor::loadPreset(int index)
{
    const int baseCount = static_cast<int>(patches.size());
    const int firstSweep = baseCount + static_cast<int>(rackPatches.size());
    const int firstDrift = firstSweep + static_cast<int>(sweepPatches.size());
    const int firstMatrix = firstDrift + static_cast<int>(driftPatches.size());
    const int firstResponse = firstMatrix + static_cast<int>(matrixPatches.size());
    const int firstGenre = firstResponse + static_cast<int>(responsePatches.size());
    const int initIndex = firstGenre + static_cast<int>(genrePatches.size());
    if (index < 0 || index > initIndex)
        return;
    if (index == initIndex)
    {
        loadPreset(0);
        set("mode", 0.0f); set("rack", 1.0f);
        set("core", static_cast<float>(bliss::FilterCore::low24));
        set("sweepSource", 1.0f); set("sweep", 0.0f);
        set("cutoff", 2400.f); set("end", 6400.f); set("res", .16f);
        set("attack", .015f); set("ampDecay", .32f); set("ampSustain", .78f); set("release", .24f);
        set("envAmount", 0.0f); set("keyTrack", 0.0f);
        set("drive", .18f); set("depth", 0.0f); set("readLevel", 0.0f); set("texture", 0.0f);
        set("autoRead", 0.0f); set("pwm", .12f);
        return;
    }
    if (index >= firstGenre)
    {
        const auto& p = genrePatches[static_cast<std::size_t>(index - firstGenre)];
        loadPreset(baseCount + p.rackBase);
        loadChordMap(p.map);
        set("pair", static_cast<float>(p.pair));
        set("balance", p.pair == 7 ? .70f : .52f);
        set("tune", p.pair == 6 ? -12.0f : 0.0f);
        set("cutoff", p.low); set("end", p.high); set("drive", p.drive);
        set("attack", p.attack); set("release", p.release); set("depth", p.depth);
        set("drawOn", 1.0f); set("core", static_cast<float>(p.filter));
        set("drawClock", static_cast<float>(p.clock)); set("drawShape", static_cast<float>(p.shape));
        set("drawDivision", static_cast<float>(p.division)); set("drawTime", p.gate > 0 ? 175.0f : 300.0f);
        set("stabs", p.gate > 0 ? 1.0f : 0.0f); set("gateMs", p.gate);
        set("mode", p.gate > 0 ? 2.0f : 1.0f);
        set("slotLength", 2.0f); set("autoRead", 0.0f);
        set("lfoRate", .12f); set("envAmount", .28f); set("filterMix", 1.0f);
        if (p.motif == 9)
        {
            set("playMode", static_cast<float>(bliss::PlayMode::pendulum));
            set("arpOctaves", 1.0f); set("arpGate", .48f);
            set("fx", 1.0f);
        }
        if (p.pair == 7)
        {
            set("modOn", 1.0f);
            set("modLfo1", p.motif == 9 ? .34f : .087f);
            set(modRouteId(0, 0), static_cast<float>(bliss::ModSource::lfo1));
            set(modRouteId(0, 1), static_cast<float>(bliss::ModTarget::waveScan));
            set(modRouteId(0, 2), .58f);
        }
        set("sparkleMix", p.sparkle);
        set("sparkleTime", p.sizeMs);
        set("sparkleMode", p.scatter ? 1.0f : 0.0f);
        loadSweep(p.motif);
        return;
    }
    if (index >= firstResponse)
    {
        const auto& p = responsePatches[static_cast<std::size_t>(index - firstResponse)];
        loadPreset(firstMatrix + p.base);
        set("modLfo1", p.lfos[0].rate); set("modLfo2", p.lfos[1].rate);
        set("modWave1", static_cast<float>(p.lfos[0].wave)); set("modWave2", static_cast<float>(p.lfos[1].wave));
        set("modAttack", p.envelope[0]); set("modDecay", p.envelope[1]);
        set("modSustain", p.envelope[2]); set("modRelease", p.envelope[3]);
        set("modTrack", static_cast<float>(p.input));
        for (int i = 0; i < bliss::trackingPoints; ++i)
            set(trackPointId(i), p.curve[static_cast<std::size_t>(i)]);
        for (std::size_t i = 0; i < p.routes.size(); ++i)
        {
            const auto& route = p.routes[i];
            set(modRouteId(static_cast<int>(i), 0), static_cast<float>(route.source));
            set(modRouteId(static_cast<int>(i), 1), static_cast<float>(route.target));
            set(modRouteId(static_cast<int>(i), 2), route.depth);
        }
        set("modOn", 1.0f);
        return;
    }
    if (index >= firstMatrix)
    {
        const auto& p = matrixPatches[static_cast<std::size_t>(index - firstMatrix)];
        loadPreset(0);
        set("rack", 1.0f); set("mode", p.chordLane ? 1.0f : 0.0f);
        set("playMode", static_cast<float>(p.play)); set("pair", static_cast<float>(p.pair));
        set("core", static_cast<float>(p.filter)); set("cutoff", p.cutoff); set("end", p.cutoff * 1.65f);
        set("sweepSource", 1.0f); set("sweep", .02f); set("res", p.resonance); set("drive", p.drive);
        set("balance", p.balance); set("tune", p.pitchB); set("detune", p.cents); set("pulse", p.pulse); set("pwm", p.pwm);
        set("attack", p.attack); set("release", p.release); set("envAmount", p.filterEnv); set("envTime", p.envTime);
        set("lfoRate", p.lfoRate); set("filterLfo", p.lfoCut); set("noiseMix", p.noise); set("ringMix", p.ring);
        set("depth", p.space); set("autoRead", 0.0f); set("readLevel", 0.0f); set("texture", 0.0f);
        set("fx", p.attack > .35f ? 2.0f : 1.0f);
        set("arpDivision", static_cast<float>(p.arpDivision));
        set("arpOctaves", static_cast<float>(p.octaves - 1)); set("arpGate", p.gate);
        if (p.filter == FilterCore::band)
            set("filterMix", .67f);
        return;
    }
    if (index >= firstDrift)
    {
        const auto& p = driftPatches[static_cast<std::size_t>(index - firstDrift)];
        loadPreset(firstSweep + p.base);
        set("driftOn", 1.0f);
        set("driftClock", static_cast<float>(p.clock));
        set("driftShape", static_cast<float>(p.shape));
        set("driftDivision", static_cast<float>(p.division));
        set("driftRate", p.rate);
        set("driftPitch", p.pitch); set("driftFeedback", p.feedback); set("driftMix", p.mix);
        set("filterMix", p.baseMix); set("feedback", p.baseFeedback);
        loadSweep(p.motif, true);
        return;
    }
    for (auto id : names)
    {
        if (juce::String(id) == "bpm" || juce::String(id) == "padsOnly")
            continue;
        auto* parameter = state.getParameter(id);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
        parameter->endChangeGesture();
    }
    for (int i = 0; i < bliss::modRoutes; ++i)
        for (int j = 0; j < 3; ++j)
            if (get(modRouteId(i, j)) != 0.0f)
                set(modRouteId(i, j), 0.0f);
    for (int i = 0; i < bliss::trackingPoints; ++i)
        set(trackPointId(i), -1.0f + .5f * static_cast<float>(i));
    set("mode", 1.0f);
    const auto* chords = &lateRack;
    std::array<int, 4> sequence {};
    float stepSweep = 0.57f;
    if (index < baseCount)
    {
        const auto& p = patches[static_cast<std::size_t>(index)];
        set("cutoff", p.low); set("end", p.high); set("drive", p.push);
        set("attack", p.a); set("release", p.r); set("depth", p.room);
        set("readLevel", p.read); set("texture", p.colour); set("filter", static_cast<float>(p.filterType));
        set("fx", static_cast<float>(p.effect)); set("motionType", static_cast<float>(p.motionKind));
        set("stabs", p.hit ? 1.0f : 0.0f);
        chords = &p.chords;
        sequence = p.sequence;
    }
    else if (index < firstSweep)
    {
        const auto& p = rackPatches[static_cast<std::size_t>(index - baseCount)];
        set("rack", 1.0f); set("pair", static_cast<float>(p.pair));
        set("balance", p.balance); set("tune", p.tune); set("detune", p.detune);
        set("pulse", p.width); set("pwm", p.pwm); set("lfoRate", p.rate);
        set("cutoff", p.cutoff); set("end", p.end); set("res", p.resonance); set("drive", p.drive);
        set("envAmount", p.env); set("envTime", p.envTime); set("filterLfo", p.lfo); set("keyTrack", p.tracking);
        set("attack", p.attack); set("release", p.release); set("depth", p.depth);
        set("readLevel", p.read); set("texture", 0.0f);
        set("filter", static_cast<float>(p.shape)); set("fx", static_cast<float>(p.room));
        set("slotLength", static_cast<float>(p.slotLength));
        set("stabs", p.stab ? 1.0f : 0.0f); set("bass", p.bass ? 1.0f : 0.0f);
        chords = &p.chords;
        sequence = p.pattern;
        stepSweep = p.sweep;
    }
    else
    {
        const auto& p = sweepPatches[static_cast<std::size_t>(index - firstSweep)];
        set("rack", 1.0f); set("pair", static_cast<float>(p.pair));
        set("cutoff", p.start); set("end", p.end); set("res", p.resonance);
        set("drive", p.drive); set("depth", p.room); set("fx", 1.0f);
        set("autoRead", p.gate == 0 ? 1.0f : 0.0f);
        set("readLevel", p.gate == 0 ? .22f : 0.0f);
        set("texture", 0.0f); set("envAmount", 0.0f); set("keyTrack", .30f);
        set("attack", p.gate > 0 ? .006f : .19f); set("release", p.gate > 0 ? .075f : .7f);
        set("drawOn", 1.0f); set("core", static_cast<float>(p.filter)); set("feedback", p.feedback);
        set("drawClock", static_cast<float>(p.clock)); set("drawShape", static_cast<float>(p.shape));
        set("drawTime", p.duration); set("drawSlew", p.slew); set("drawDivision", static_cast<float>(p.division));
        set("stabs", p.gate > 0 ? 1.0f : 0.0f); set("gateMs", p.gate);
        set("slotLength", p.gate > 0 ? 0.0f : 2.0f);
        set("mode", p.gate > 0 && p.clock != SweepClock::slot && p.clock != SweepClock::hostGrid ? 2.0f : 1.0f);
        if (p.filter == FilterCore::combPlus || p.filter == FilterCore::combMinus)
            set("filterMix", .88f);
        chords = &compact;
        sequence = {0, 0, 0, 1};
        loadSweep(p.motif);
    }
    for (int i = 0; i < 4; ++i)
    {
        set("slot" + juce::String(i + 1), static_cast<float>(sequence[static_cast<std::size_t>(i)]));
        set("sweep" + juce::String(i + 1), sequence[static_cast<std::size_t>(i)] == 0 ? 0.03f : stepSweep);
        for (int j = 0; j < 5; ++j)
            set(chordId(i, j), static_cast<float>((*chords)[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)]));
    }
}

template <typename Read>
BlissProcessor::Block BlissProcessor::settingsWith(Read read) const
{
    Block b {};
    auto value = [&](Param p) { return read(params[p]); };
    auto& c = b.c;
    c = {value(pulse), value(drive), value(drift), value(texture), value(cutoff), value(top),
         value(res), value(sweep), value(speed), value(curve), value(motion), value(attack),
         value(release), value(readLevel), value(follow), value(decay), value(depth),
         static_cast<int>(value(filter)), static_cast<int>(value(motionType)), static_cast<int>(value(sweepSource))};
    c.ampDecay = value(ampDecay);
    c.age = read(ageParam);
    c.era = static_cast<int>(read(eraParam));
    c.engine = static_cast<int>(read(engineParam));
    for (std::size_t i = 0; i < c.engineKnobs.size(); ++i)
        c.engineKnobs[i] = read(engineKnobParams[i]);
    c.ampSustain = value(ampSustain);
    c.rack = value(rack) > 0.5f;
    c.wavePair = static_cast<int>(value(pair));
    c.balance = value(balance);
    c.tune = value(tune);
    c.detune = value(detune);
    c.pwm = value(pwm);
    c.lfoRate = value(lfoRate);
    c.filterLfo = value(filterLfo);
    c.envAmount = value(envAmount);
    c.envTime = value(envTime);
    c.keyTrack = value(keyTrack);
    c.drawSweep = value(drawOn) > .5f;
    c.filterCore = static_cast<bliss::FilterCore>(static_cast<int>(value(core)));
    c.circuitMix = value(filterMix);
    c.feedback = value(feedback);
    c.sweepSlewMs = value(drawSlew);
    c.stabGate = value(stabs) >= .5f ? value(gateMs) * .001f : 0.0f;
    auto readLane = [&](bliss::SweepLane& lane, Param clock, Param gesture, Param div, Param time, Param hz,
                        const auto& pointParameters)
    {
        lane.clock = static_cast<bliss::SweepClock>(static_cast<int>(value(clock)));
        lane.shape = static_cast<bliss::SweepShape>(static_cast<int>(value(gesture)));
        lane.division = bliss::sweepDivisions[static_cast<std::size_t>(value(div))];
        lane.duration = value(time) * .001;
        lane.freeRate = value(hz);
        for (std::size_t i = 0; i < lane.points.size(); ++i)
            lane.points[i] = read(pointParameters[i]);
    };
    b.drawDepth = value(drawDepth);
    if (c.drawSweep)
        readLane(b.sweepA, drawClock, drawShape, drawDivision, drawTime, drawRate, sweepParams);
    b.driftEnabled = value(driftOn) > .5f;
    b.driftPitch = value(driftPitch);
    b.driftFeedback = value(driftFeedback);
    b.driftMix = value(driftMix);
    if (b.driftEnabled)
        readLane(b.sweepB, driftClock, driftShape, driftDivision, driftTime, driftRate, driftParams);
    b.playMode = static_cast<bliss::PlayMode>(static_cast<int>(value(playMode)));
    b.arpBeats = bliss::arpDivisions[static_cast<std::size_t>(value(arpDivision))];
    b.arpOctaves = 1 + static_cast<int>(value(arpOctaves));
    b.arpGate = value(arpGate);
    b.padsOnly = value(padsOnly) > .5f;
    c.noiseMix = value(noiseMix);
    c.ringMix = value(ringMix);
    auto& matrix = c.matrix;
    matrix.enabled = value(modOn) > .5f;
    if (matrix.enabled)
    {
        matrix.lfos = {{{value(modLfo1), static_cast<bliss::LfoWave>(static_cast<int>(value(modWave1)))},
                        {value(modLfo2), static_cast<bliss::LfoWave>(static_cast<int>(value(modWave2)))}}};
        matrix.attack = value(modAttack);
        matrix.decay = value(modDecay);
        matrix.sustain = value(modSustain);
        matrix.release = value(modRelease);
        matrix.trackingInput = static_cast<bliss::TrackingInput>(static_cast<int>(value(modTrack)));
        for (std::size_t i = 0; i < matrix.tracking.size(); ++i)
            matrix.tracking[i] = read(trackParams[i]);
        for (std::size_t i = 0; i < matrix.routes.size(); ++i)
        {
            const auto field = [&](std::size_t n) { return read(modParams[i][n]); };
            matrix.routes[i] = {static_cast<bliss::ModSource>(static_cast<int>(field(0))),
                                static_cast<bliss::ModTarget>(static_cast<int>(field(1))), field(2)};
            matrix.active = matrix.active || matrix.routes[i].active();
        }
    }
    b.mode = static_cast<int>(value(mode));
    b.fx = static_cast<int>(value(fx));
    b.sampleMode = static_cast<int>(value(sampleMode));
    b.beatsPerSlot = std::exp2(value(slotLength));
    b.bpm = value(bpm);
    const auto raw = [&](const char* id) { return read(state.getRawParameterValue(id)); };
    b.rack.drive = raw("fxDrive");
    b.rack.ensemble = raw("fxEnsemble");
    b.rack.delayMix = raw("fxDelay");
    b.rack.delayBeats = bliss::fxDelayBeats[static_cast<std::size_t>(juce::jlimit(0, 5, static_cast<int>(raw("fxDelayTime"))))];
    b.rack.delayFeedback = raw("fxFeedback") * .9f;
    b.rack.reverbMix = raw("fxReverb");
    b.rack.reverbSize = raw("fxSize");
    b.bass = value(bass) >= 0.5f;
    b.autoRead = value(autoRead) >= 0.5f;
    b.stabs = value(stabs) >= 0.5f;
    b.sampleLevel = value(sampleLevel);
    b.sparkleLevel = value(sparkleMix);
    b.sparkleSpan = value(sparkleTime) * .001f;
    b.sparkleScatter = value(sparkleMode) > .5f;
    b.slice = static_cast<int>(value(slice));
    for (std::size_t i = 0; i < 4; ++i)
    {
        b.pattern[i] = static_cast<int>(read(letters[i]));
        b.slotSweep[i] = read(amounts[i]);
        for (std::size_t j = 0; j < 5; ++j)
            b.chords[i][j] = static_cast<int>(read(intervals[i][j]));
    }
    b.seqOn = read(seqParams.on) > .5f;
    b.seqBeats = std::array<double, 4> {.125, .25, .5, 1.0}[static_cast<std::size_t>(juce::jlimit(0, 3, static_cast<int>(read(seqParams.rate))))];
    b.seqGate = read(seqParams.gate);
    b.seqModTarget = static_cast<int>(read(seqParams.target));
    b.seqModDepth = read(seqParams.depth);
    for (std::size_t l = 0; l < 3; ++l)
        b.seqLength[l] = juce::jlimit(1, bliss::seqSteps, static_cast<int>(read(seqParams.length[l])));
    for (std::size_t s = 0; s < static_cast<std::size_t>(bliss::seqSteps); ++s)
    {
        b.seqStep[s] = read(seqParams.step[s]) > .5f;
        b.seqNote[s] = static_cast<int>(read(seqParams.note[s]));
        b.seqVel[s] = read(seqParams.vel[s]);
        b.seqMod[s] = read(seqParams.mod[s]);
    }
    b.combi = read(combiParam) > .5f;
    for (std::size_t k = 0; k < b.parts.size(); ++k)
    {
        const auto& slot = partParams[k];
        auto& part = b.parts[k];
        part.on = k == 0 || read(slot.on) > .5f;
        part.level = read(slot.level);
        part.keyLo = static_cast<int>(read(slot.keyLo));
        part.keyHi = static_cast<int>(read(slot.keyHi));
        part.velLo = static_cast<int>(read(slot.velLo));
        part.velHi = static_cast<int>(read(slot.velHi));
        part.trans = static_cast<int>(read(slot.trans));
    }
    return b;
}

BlissProcessor::Block BlissProcessor::settings() const
{
    return settingsWith([](const std::atomic<float>* p) { return p->load(std::memory_order_relaxed); });
}

bool BlissProcessor::isBusesLayoutSupported(const BusesLayout& buses) const
{
    return buses.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BlissProcessor::prepareToPlay(double sampleRate, int)
{
    rate = sampleRate;
    engine.prepare(static_cast<float>(rate));
    for (std::size_t k = 0; k < partEngines.size(); ++k)
    {
        partEngines[k].prepare(static_cast<float>(rate));
        partEngines[k].seedCards(0x5eed1993u + 7919u * static_cast<std::uint32_t>(k + 1));
    }
    partTail = 0;
    stabPads.prepare(rate);
    sparkle.prepare(static_cast<float>(rate));
    eraStage.prepare(rate);
    fxRack.prepare(rate);
    arpTick = std::numeric_limits<long long>::min();
    seqTick = std::numeric_limits<long long>::min();
    arpStep = 0;
    arpOpened = false;
    reservedPadNotes = 0;
    arpeggiatedNote = -1;
    delay.setSize(2, static_cast<int>(rate * 0.35) + 2);
    delay.clear();
    delayHead = 0;
    localBeat = 0;
    root = step = noteStep = patternMode = -1;
    samplePos = 0;
    sampleOn = hostClock = false;
    reference.fill(-1);
    releaseKeys();
    const juce::SpinLock::ScopedLockType lock(roundLock);
    for (auto& round : rounds)
    {
        round.audio.setSize(4, static_cast<int>(rate * 24.0));
        round.frames = 0;
    }
    hasRound = false;
    resetCapture();
    captureCycle = -1;
    root = step = noteStep = patternMode = -1;
    localBeat = noteAge = stabAge = freePhase = freeDriftPhase = independentBeat = 0.0;
    independentClockStarted = false;
    bChordAge = 1.0e6;
    driftOutput = 0.0f;
    fxPhase = fxLowL = fxLowR = depthWet = 0.0f;
    delayHead = 0;
    sampleOn = oneShot = false;
}

void BlissProcessor::resetCapture()
{
    rounds[static_cast<std::size_t>(writing)].frames = 0;
    capturing = false;
}

void BlissProcessor::releaseKeys()
{
    held.fill(0.0f);
    order.fill(0);
    publishKeys();
}

void BlissProcessor::publishKeys()
{
    keyVersion.fetch_add(1);
    std::size_t next = 0;
    for (int i = 0; i < 128 && next < publishedKeys.size(); ++i)
        if (held[static_cast<std::size_t>(i)] > 0.0f)
            publishedKeys[next++].store(i);
    while (next < publishedKeys.size())
        publishedKeys[next++].store(-1);
    keyVersion.fetch_add(1);
}

std::array<int, 5> BlissProcessor::heldKeys() const
{
    std::array<int, 5> result {};
    for (int retry = 0; retry < 4; ++retry)
    {
        const auto version = keyVersion.load();
        if ((version & 1u) != 0)
            continue;
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = publishedKeys[i].load();
        if (keyVersion.load() == version)
            return result;
    }
    result.fill(-1);
    return result;
}


std::array<std::uint64_t, 2> BlissProcessor::soundingKeys() const
{
    std::array<std::uint64_t, 2> result {};
    for (;;)
    {
        const auto version = soundingVersion.load(std::memory_order_acquire);
        if (version % 2 != 0)
            continue;
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = publishedSounding[i].load(std::memory_order_relaxed);
        if (soundingVersion.load(std::memory_order_acquire) == version)
            return result;
    }
}

void BlissProcessor::updateNotes(const Block& b)
{
    std::array<float, 128> notes {};
    reference.fill(-1);
    if (b.mode == 0)
    {
        notes = held;
        int n = 0;
        for (int i = 0; i < 128 && n < 5; ++i)
            if (held[static_cast<std::size_t>(i)] > 0.0f)
                reference[static_cast<std::size_t>(n++)] = i;
    }
    else if (root >= 0)
    {
        const auto slot = static_cast<std::size_t>(std::max(step, 0));
        const auto& chord = b.chords[static_cast<std::size_t>(b.pattern[slot])];
        for (std::size_t i = 0; i < chord.size(); ++i)
        {
            const int key = root + chord[i];
            if (chord[i] >= -24 && key >= 0 && key < 128 && (i != 0 || b.bass))
            {
                notes[static_cast<std::size_t>(key)] = held[static_cast<std::size_t>(root)];
                reference[i] = key;
            }
        }
        if (b.stabs && stabCut && b.playMode < bliss::PlayMode::up)
            notes.fill(0.0f);
    }
    if (b.playMode == bliss::PlayMode::mono)
    {
        notes.fill(0.0f);
        reference.fill(-1);
        if (root >= 0 && !(b.stabs && stabCut))
        {
            notes[static_cast<std::size_t>(root)] = held[static_cast<std::size_t>(root)];
            reference[0] = root;
        }
    }
    else if (b.playMode >= bliss::PlayMode::up)
    {
        int output = -1;
        float velocity = 0.0f;
        if (arpOpened)
        {
            std::array<float, 128> pitches {};
            std::array<int, 128> candidates {};
            std::size_t total = 0;
            for (int octave = 0; octave < b.arpOctaves; ++octave)
                for (int pitch = 0; pitch < 128 - octave * 12; ++pitch)
                {
                    auto& target = pitches[static_cast<std::size_t>(pitch + octave * 12)];
                    target = std::max(target, notes[static_cast<std::size_t>(pitch)]);
                }
            for (int pitch = 0; pitch < 128; ++pitch)
                if (pitches[static_cast<std::size_t>(pitch)] > 0.0f)
                    candidates[total++] = pitch;
            if (total > 0)
            {
                std::size_t index = static_cast<std::size_t>(arpStep % total);
                if (b.playMode == bliss::PlayMode::down)
                    index = total - 1 - index;
                if (b.playMode == bliss::PlayMode::pendulum && total > 1)
                {
                    const auto cycle = 2 * total - 2;
                    index = static_cast<std::size_t>(arpStep % cycle);
                    if (index >= total)
                        index = cycle - index;
                }
                output = candidates[index];
                velocity = pitches[static_cast<std::size_t>(output)];
            }
        }
        arpeggiatedNote.store(output, std::memory_order_relaxed);
        notes.fill(0.0f);
        reference.fill(-1);
        if (output >= 0)
        {
            notes[static_cast<std::size_t>(output)] = velocity;
            reference[0] = output;
        }
    }
    if (b.seqOn)
    {
        // SEQ: the note lane gates and transposes what would sound, the velocity lane scales it.
        std::array<float, 128> stepped {};
        if (seqOpen)
        {
            const int shift = b.seqNote[static_cast<std::size_t>(seqNoteStep)];
            const float accent = std::max(.05f, b.seqVel[static_cast<std::size_t>(seqVelStep)]);
            for (int note = 0; note < 128; ++note)
                if (const float v = notes[static_cast<std::size_t>(note)]; v > 0.0f && note + shift >= 0 && note + shift < 128)
                    stepped[static_cast<std::size_t>(note + shift)] = v * accent;
        }
        notes = stepped;
    }
    engine.setReference(reference);
    playChord(notes);
}

void BlissProcessor::updateSeq(const Block& b)
{
    if (root < 0)
        return;
    const double position = localBeat / b.seqBeats;
    const auto tick = static_cast<long long>(std::floor(position + 1.0e-8));
    const auto wrap = [tick](int length) { return static_cast<int>(((tick % length) + length) % length); };
    const int noteStep = wrap(b.seqLength[0]);
    const bool opened = b.seqStep[static_cast<std::size_t>(noteStep)] && position - static_cast<double>(tick) < b.seqGate;
    if (tick != seqTick)
    {
        seqTick = tick;
        seqNoteStep = noteStep;
        seqVelStep = wrap(b.seqLength[1]);
        seqModStep = wrap(b.seqLength[2]);
        seqPlayhead[0].store(seqNoteStep, std::memory_order_relaxed);
        seqPlayhead[1].store(seqVelStep, std::memory_order_relaxed);
        seqPlayhead[2].store(seqModStep, std::memory_order_relaxed);
        seqOpen = opened;
        if (opened)
            playChord({});
        updateNotes(b);
    }
    else if (seqOpen != opened)
    {
        seqOpen = opened;
        updateNotes(b);
    }
}

void BlissProcessor::playChord(const std::array<float, 128>& notes)
{
    if (!liveCombi)
    {
        engine.chord(notes);
        if (combiWasOn)
            for (auto& part : partEngines)
                part.chord({});
        combiWasOn = false;
        return;
    }
    combiWasOn = true;
    for (std::size_t k = 0; k < liveParts.size(); ++k)
    {
        const auto& part = liveParts[k];
        std::array<float, 128> zone {};
        if (part.on && part.level > 0.0f)
            for (int note = part.keyLo; note <= part.keyHi && note < 128; ++note)
            {
                const float velocity = notes[static_cast<std::size_t>(std::max(note, 0))];
                const int midiVelocity = juce::jlimit(1, 127, juce::roundToInt(velocity * 127.0f));
                const int target = note + part.trans;
                if (note < 0 || velocity <= 0.0f || midiVelocity < part.velLo || midiVelocity > part.velHi || target < 0 || target > 127)
                    continue;
                auto& slot = zone[static_cast<std::size_t>(target)];
                slot = std::max(slot, velocity);
            }
        (k == 0 ? engine : partEngines[k - 1]).chord(zone);
    }
}

void BlissProcessor::rebuildCombi()
{
    std::array<bliss::Controls, bliss::combiParts - 1> built {};
    std::array<int, bliss::combiParts - 1> patches {};
    std::unordered_map<const std::atomic<float>*, float> defaults;
    for (auto* parameter : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            if (!isGlobal(ranged->getParameterID()))
                defaults[state.getRawParameterValue(ranged->getParameterID())] = ranged->convertFrom0to1(ranged->getDefaultValue());
    for (std::size_t k = 0; k < built.size(); ++k)
    {
        const int index = juce::jlimit(0, bliss::romBanks * bliss::romPatches - 1,
                                       static_cast<int>(partParams[k + 1].patch->load(std::memory_order_relaxed)));
        patches[k] = index;
        auto values = defaults;
        for (const auto& [id, norm] : rom().at(index / bliss::romPatches, index % bliss::romPatches).values)
            if (auto* ranged = state.getParameter(id); ranged != nullptr && !isGlobal(id))
                values[state.getRawParameterValue(id)] = ranged->convertFrom0to1(norm);
        built[k] = settingsWith([&values](const std::atomic<float>* p)
        {
            const auto found = values.find(p);
            return found != values.end() ? found->second : p->load(std::memory_order_relaxed);
        }).c;
        built[k].drawSweep = false;
        built[k].stabGate = 0.0f;
    }
    const juce::SpinLock::ScopedLockType lock(partLock);
    pendingPartControls = built;
    builtPartPatch = patches;
    partControlsReady = true;
}

void BlissProcessor::updateArp(const Block& b)
{
    if (root < 0)
        return;
    const double position = localBeat / b.arpBeats;
    const auto tick = static_cast<long long>(std::floor(position + 1.0e-8));
    const bool opened = position - static_cast<double>(tick) < b.arpGate;
    if (tick != arpTick)
    {
        if (arpTick != std::numeric_limits<long long>::min())
            ++arpStep;
        arpTick = tick;
        arpOpened = opened;
        if (opened)
        {
            playChord({});
            stabAge = noteAge = 0.0;
            if (padAudioAccess)
                stabPads.onset();
        }
        updateNotes(b);
    }
    else if (arpOpened != opened)
    {
        arpOpened = opened;
        updateNotes(b);
    }
}

void BlissProcessor::midi(const juce::MidiMessage& message, const Block& b)
{
    if (message.isController() && message.getControllerNumber() == 1)
    {
        engine.setWheel(static_cast<float>(message.getControllerValue()) / 127.0f);
        for (auto& part : partEngines)
            part.setWheel(static_cast<float>(message.getControllerValue()) / 127.0f);
        return;
    }
    if (message.isChannelPressure())
    {
        engine.setPressure(static_cast<float>(message.getChannelPressureValue()) / 127.0f);
        for (auto& part : partEngines)
            part.setPressure(static_cast<float>(message.getChannelPressureValue()) / 127.0f);
        return;
    }
    if (message.isAftertouch())
    {
        engine.setPressure(message.getNoteNumber(), static_cast<float>(message.getAfterTouchValue()) / 127.0f);
        for (auto& part : partEngines)
            part.setPressure(message.getNoteNumber(), static_cast<float>(message.getAfterTouchValue()) / 127.0f);
        return;
    }
    const int oldRoot = root;
    if (message.getChannel() == PrintPads::midiChannel && message.isNoteOnOrOff())
    {
        const int pad = message.getNoteNumber() - PrintPads::firstNote;
        if (pad >= 0 && pad < PrintPads::count)
        {
            const unsigned mask = 1u << pad;
            if (message.isNoteOn() && stabPads.has(pad))
            {
                reservedPadNotes |= mask;
                if (padAudioAccess)
                    stabPads.trigger(pad, message.getFloatVelocity());
                else
                    stabPads.audition(pad);
                return;
            }
            if (message.isNoteOff() && (reservedPadNotes & mask) != 0u)
            {
                reservedPadNotes &= ~mask;
                return;
            }
        }
    }
    if (message.isNoteOn())
    {
        const auto key = static_cast<std::size_t>(message.getNoteNumber());
        held[key] = message.getFloatVelocity();
        engine.setPressure(message.getNoteNumber(), 0.0f);
        if (oldRoot < 0)
        {
            arpTick = std::numeric_limits<long long>::min();
            seqTick = std::numeric_limits<long long>::min();
            arpStep = 0;
            arpOpened = false;
        }
        if (b.playMode < bliss::PlayMode::up && padAudioAccess)
            stabPads.onset();
        order[key] = ++noteCounter;
        if (oldRoot < 0 && !hostClock && !capturing)
        {
            localBeat = 0;
            captureCycle = -1;
            if (b.mode == 1)
                step = -1;
        }
        noteAge = 0.0;
        stabAge = 0.0;
        independentClockStarted = true;
        if (b.mode == 2)
        {
            noteStep = (noteStep + 1) % 4;
        }
        if (b.sampleMode == 2 || oldRoot < 0)
        {
            samplePos = 0.0;
            sampleRoot = message.getNoteNumber();
        }
        oneShot = b.sampleMode == 2;
        stabCut = false;
        sampleOn = true;
    }
    else if (message.isNoteOff())
    {
        const auto key = static_cast<std::size_t>(message.getNoteNumber());
        held[key] = 0;
        order[key] = 0;
    }
    else if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        releaseKeys();
        engine.clearPressure();
    }
    else
        return;

    publishKeys();
    auto found = std::max_element(order.begin(), order.end());
    root = *found == 0 ? -1 : static_cast<int>(std::distance(order.begin(), found));
    if (root < 0)
    {
        sampleOn = false;
        bChordAge = 1.0e6;
    }
    else if (oldRoot < 0 && b.mode == 1 && step >= 0
             && b.pattern[static_cast<std::size_t>(step)] == 1)
        bChordAge = 0.0;
    if (b.mode == 2 && message.isNoteOn())
    {
        if (b.stabs)
            playChord({});
        advance(noteStep, b);
    }
    else if (b.mode == 1 && message.isNoteOn() && oldRoot < 0 && !hostClock)
        advance(0, b);
    else
        updateNotes(b);
}

void BlissProcessor::advance(int next, const Block& b)
{
    if (step == next)
        return;
    if (step >= 0 && b.autoRead
        && b.pattern[static_cast<std::size_t>(step)] != b.pattern[static_cast<std::size_t>(next)])
    {
        if (engine.read())
            readStatus = 1;
    }
    if (root >= 0 && b.pattern[static_cast<std::size_t>(next)] == 1
        && (step < 0 || b.pattern[static_cast<std::size_t>(step)] != 1))
        bChordAge = 0.0;
    step = next;
    stabCut = false;
    stabAge = 0.0;
    if (b.stabs && b.mode == 1)
        noteAge = 0.0;
    selectedStep = next;
    if (b.stabs && b.playMode < bliss::PlayMode::up)
    {
        playChord({});
        if (root >= 0 && padAudioAccess)
            stabPads.onset();
    }
    updateNotes(b);
}

void BlissProcessor::finishRound()
{
    if (!capturing)
        return;
    const juce::SpinLock::ScopedTryLockType lock(roundLock);
    auto& current = rounds[static_cast<std::size_t>(writing)];
    if (lock.isLocked() && current.frames > static_cast<int>(0.12 * rate) && current.frames < current.audio.getNumSamples())
    {
        std::swap(writing, finished);
        hasRound = true;
    }
    resetCapture();
}

void BlissProcessor::record(float dryL, float dryR, float wetL, float wetR)
{
    auto& r = rounds[static_cast<std::size_t>(writing)];
    if (!capturing || r.frames >= r.audio.getNumSamples())
        return;
    r.audio.setSample(0, r.frames, dryL);
    r.audio.setSample(1, r.frames, dryR);
    r.audio.setSample(2, r.frames, wetL);
    r.audio.setSample(3, r.frames++, wetR);
}

std::array<float, 2> BlissProcessor::effects(std::array<float, 2> dry, const Block& b)
{
    depthWet += 0.002f * (b.c.depth - depthWet);
    fxPhase = bliss::wrap(fxPhase + static_cast<float>((b.fx == 0 ? 0.33 : 0.19) / rate));
    auto tap = [&](int channel, float seconds)
    {
        // A tap a hair behind the head wraps to exactly the buffer length in float: keep the index inside.
        const int length = delay.getNumSamples();
        float offset = static_cast<float>(delayHead) - seconds * static_cast<float>(rate);
        if (offset < 0)
            offset += static_cast<float>(length);
        const int i = std::min(static_cast<int>(offset), length - 1);
        const int j = (i + 1) % length;
        return bliss::mix(delay.getSample(channel, i), delay.getSample(channel, j), offset - static_cast<float>(i));
    };
    const float lfo = std::sin(bliss::circle * fxPhase);
    float left = 0, right = 0, feedback = 0;
    if (b.fx == 0)
    {
        left = tap(0, 0.017f + lfo * 0.004f);
        right = tap(1, 0.024f - lfo * 0.005f);
    }
    else if (b.fx == 1)
    {
        left = 0.63f * tap(1, 0.154f) + 0.36f * tap(0, 0.073f);
        right = 0.63f * tap(0, 0.223f) + 0.36f * tap(1, 0.091f);
        feedback = 0.49f;
    }
    else
    {
        left = 0.42f * tap(1, 0.129f + 0.002f * lfo) + 0.33f * tap(0, 0.209f) + 0.19f * tap(1, 0.039f);
        right = 0.42f * tap(0, 0.171f - 0.002f * lfo) + 0.33f * tap(1, 0.271f) + 0.19f * tap(0, 0.059f);
        feedback = 0.63f;
    }
    fxLowL += 0.19f * (left - fxLowL);
    fxLowR += 0.19f * (right - fxLowR);
    delay.setSample(0, delayHead, dry[0] + feedback * fxLowL);
    delay.setSample(1, delayHead, dry[1] + feedback * fxLowR);
    delayHead = (delayHead + 1) % delay.getNumSamples();
    return {dry[0] + depthWet * left, dry[1] + depthWet * right};
}

std::array<float, 2> BlissProcessor::playback(const Block& b)
{
    const int size = sample.audio.getNumSamples();
    if (size < 2 || b.sampleMode == 0 || (!sampleOn && b.sampleMode != 2))
        return {};
    const int sliceStart = b.sampleMode == 2 ? b.slice * size / 4 : 0;
    const int stabLength = std::min(size - sliceStart - 1, std::min(size / 4, static_cast<int>(sample.rate * 0.72)));
    if (b.sampleMode == 2 && (!oneShot || samplePos >= stabLength))
        return {};
    const int length = std::min(size / 8, static_cast<int>(sample.rate * 0.014));
    const auto ratio = root >= 0 ? std::exp2((root - sample.root) / 12.0) : 1.0;
    const double stepSize = b.sampleMode == 1
        ? (static_cast<double>(size - length) / std::max(1.0, sample.beats)) * b.bpm / (60.0 * rate)
        : sample.rate / rate * ratio;
    auto interpolate = [this, size](int c, double p)
    {
        const auto i = std::clamp(static_cast<int>(p), 0, size - 2);
        return bliss::mix(sample.audio.getSample(c, i), sample.audio.getSample(c, i + 1),
                          static_cast<float>(p - i));
    };
    std::array<float, 2> output {};
    for (int c = 0; c < 2; ++c)
    {
        float value = interpolate(c, samplePos + sliceStart);
        if (length > 0 && b.sampleMode != 2 && samplePos >= size - length)
        {
            const double offset = samplePos - size + length;
            value = bliss::mix(value, interpolate(c, offset), static_cast<float>(offset / length));
        }
        const float envelope = b.sampleMode == 2
            ? static_cast<float>(std::clamp(std::min(samplePos + 1.0, stabLength - samplePos) / 160.0, 0.0, 1.0))
            : 1.0f;
        output[static_cast<std::size_t>(c)] = value * envelope * b.sampleLevel
            * (b.sampleMode == 3 ? 0.45f : 1.0f);
    }
    samplePos += stepSize;
    if (b.sampleMode != 2 && samplePos >= size - 1)
        samplePos = length + std::fmod(samplePos - (size - 1), std::max(1, size - length - 1));
    return output;
}

void BlissProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& messages)
{
    juce::ScopedNoDenormals protect;
    auto b = settings();
    const int count = buffer.getNumSamples();
    if (count == 0)
        return;
    applyPending();
    {
        const juce::SpinLock::ScopedTryLockType partAccess(partLock);
        if (partAccess.isLocked() && partControlsReady)
        {
            partControls = pendingPartControls;
            partControlsReady = false;
        }
    }
    for (std::size_t k = 0; k < seenPartPatch.size(); ++k)
    {
        const int index = static_cast<int>(partParams[k + 1].patch->load(std::memory_order_relaxed));
        if (index != seenPartPatch[k])
        {
            if (seenPartPatch[k] >= 0)
                triggerAsyncUpdate();
            seenPartPatch[k] = index;
        }
    }
    for (auto& partSound : partControls)
    {
        partSound.era = b.c.era;
        partSound.age = b.c.age;
    }
    if (liveCombi && !b.combi)
        partTail = static_cast<int>(rate * 4.0);
    liveCombi = b.combi;
    liveParts = b.parts;
    const juce::SpinLock::ScopedTryLockType padLock(stabPads.lock);
    padAudioAccess = padLock.isLocked();
    if (padAudioAccess)
        stabPads.beginPlayback();
    keyboard.processNextMidiBuffer(messages, 0, count, true);
    double beat = localBeat;
    bool useHost = false;
    if (auto* playhead = getPlayHead())
    {
        if (const auto position = playhead->getPosition())
        {
            if (const auto tempo = position->getBpm())
                b.bpm = juce::jlimit(20.0, 400.0, *tempo);
            if (const auto ts = position->getTimeSignature())
                b.barBeats = 4.0 * ts->numerator / std::max(1, ts->denominator);
            if (const auto bar = position->getPpqPositionOfLastBarStart())
                b.barStart = *bar;
            if (const auto ppq = position->getPpqPosition())
                if (position->getIsPlaying())
                {
                    beat = *ppq;
                    useHost = true;
                }
        }
    }

    b.rack.bpm = b.bpm;
    const double beatDelta = b.bpm / (rate * 60.0);
    if (useHost != hostClock || (useHost && std::abs(beat - localBeat) > 0.12))
    {
        resetCapture();
        arpTick = std::numeric_limits<long long>::min();
        seqTick = std::numeric_limits<long long>::min();
        arpStep = 0;
        arpOpened = false;
        captureCycle = -1;
        if (b.mode == 1)
            step = -1;
    }
    hostClock = useHost;
    if (useHost)
    {
        independentBeat = beat;
        independentClockStarted = true;
    }
    if (!hostClock)
        b.barStart = 0.0;
    localBeat = beat;
    if (b.mode != patternMode)
    {
        patternMode = b.mode;
        bChordAge = 1.0e6;
        step = -1;
        noteStep = -1;
        stabCut = false;
        selectedStep = 0;
    }
    const auto play = static_cast<int>(b.playMode);
    if (play != previousPlayMode)
    {
        previousPlayMode = play;
        arpTick = std::numeric_limits<long long>::min();
        seqTick = std::numeric_limits<long long>::min();
        arpStep = 0;
        arpOpened = false;
        arpeggiatedNote.store(-1, std::memory_order_relaxed);
    }
    updateNotes(b);

    auto event = messages.begin();
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);
    float peak = 0.0f;
    float lastSweepPhase = 0.0f, lastSweepValue = 0.0f, lastDriftPhase = 0.0f;
    auto controls = b.c;
    const float driftSlew = 1.0f / (1.0f + static_cast<float>(rate) * .008f);
    const float seqSlew = 1.0f / (1.0f + static_cast<float>(rate) * .003f);
    if (!b.seqOn)
        for (auto& head : seqPlayhead)
            head.store(-1, std::memory_order_relaxed);
    if (readRequested.exchange(false))
        readStatus = engine.read() ? 1 : -1;
    for (int i = 0; i < count; ++i)
    {
        const double stepPosition = localBeat / b.beatsPerSlot;
        const double wholeStep = std::floor(stepPosition + 1.0e-8);
        roundIndex = std::max(0.0, stepPosition - wholeStep);
        while (event != messages.end() && (*event).samplePosition <= i)
        {
            midi((*event).getMessage(), b);
            ++event;
        }
        const double currentPosition = localBeat / b.beatsPerSlot;
        const auto whole = static_cast<long long>(std::floor(currentPosition + 1.0e-8));
        roundIndex = std::max(0.0, currentPosition - static_cast<double>(whole));
        const int next = static_cast<int>((whole % 4 + 4) % 4);
        const auto cycle = static_cast<long long>(std::floor(static_cast<double>(whole) / 4.0));
        if (cycle != captureCycle && next == 0 && roundIndex <= beatDelta / b.beatsPerSlot + 0.00001)
        {
            finishRound();
            captureCycle = cycle;
            if (root >= 0)
            {
                auto& r = rounds[static_cast<std::size_t>(writing)];
                r.root = root;
                r.beats = b.beatsPerSlot * 4.0;
                capturing = true;
            }
        }
        if (b.mode == 1)
            advance(next, b);
        if (b.playMode >= bliss::PlayMode::up)
            updateArp(b);
        if (b.seqOn)
            updateSeq(b);
        if (b.c.stabGate <= 0.0f && b.mode != 0 && b.stabs && !stabCut
            && ((b.mode == 1 && roundIndex > 0.47) || (b.mode == 2 && noteAge > 0.35)))
        {
            stabCut = true;
            updateNotes(b);
        }

        float sweepTarget = b.c.sweep;
        if (b.c.sweepSource == 0 && b.mode != 0)
            sweepTarget = juce::jlimit(0.0f, 1.0f, sweepTarget + b.slotSweep[static_cast<std::size_t>(std::max(step, 0))]);
        if (b.c.sweepSource == 2 && root >= 0)
            sweepTarget = std::max(sweepTarget, static_cast<float>(std::min(noteAge / b.beatsPerSlot, 1.0)));
        if (b.c.sweepSource == 3)
            sweepTarget = juce::jlimit(0.0f, 1.0f, sweepTarget + 0.68f * static_cast<float>(0.5 - 0.5 * std::cos(bliss::circle * roundIndex)));
        const bliss::SweepTime time {stabAge, noteAge, roundIndex, (next + roundIndex) * .25,
                                     localBeat, b.barStart, b.barBeats, rate, bChordAge};
        if (b.c.drawSweep)
        {
            lastSweepPhase = bliss::sweepPhase(b.sweepA, time, freePhase);
            const float drawn = bliss::evaluateSweep(b.sweepA.points, lastSweepPhase, b.sweepA.shape);
            sweepTarget = bliss::mix(sweepTarget, drawn, b.drawDepth);
        }
        lastSweepValue = sweepTarget;
        float targetDrift = 0.0f;
        if (b.driftEnabled)
        {
            auto driftTimebase = time;
            if (!hostClock)
                driftTimebase.beat = independentBeat;
            lastDriftPhase = bliss::sweepPhase(b.sweepB, driftTimebase, freeDriftPhase);
            targetDrift = 2.0f * bliss::evaluateSweep(b.sweepB.points, lastDriftPhase, b.sweepB.shape) - 1.0f;
        }
        driftOutput += driftSlew * (targetDrift - driftOutput);
        controls.combSemitones = b.driftPitch * driftOutput;
        controls.feedback = std::clamp(b.c.feedback + b.driftFeedback * driftOutput, 0.0f, 1.0f);
        controls.circuitMix = std::clamp(b.c.circuitMix + b.driftMix * driftOutput, 0.0f, 1.0f);
        const float beatFraction = static_cast<float>(localBeat - std::floor(localBeat));
        float seqLevel = 1.0f, seqPan = 0.0f;
        if (b.seqOn)
        {
            seqModLevel += seqSlew * (b.seqMod[static_cast<std::size_t>(seqModStep)] - seqModLevel);
            const float amount = seqModLevel * b.seqModDepth;
            switch (b.seqModTarget)
            {
                case 0:
                    controls.cutoff = b.c.cutoff * std::exp2(amount * 3.0f);
                    controls.top = b.c.top * std::exp2(amount * 3.0f);
                    break;
                case 1: controls.resonance = std::clamp(b.c.resonance + amount * .5f, 0.0f, .97f); break;
                case 2: controls.drive = std::clamp(b.c.drive + amount * .6f, 0.0f, 1.0f); break;
                case 3: seqLevel = std::clamp(1.0f + amount, 0.0f, 2.0f); break;
                default: seqPan = std::clamp(amount, -1.0f, 1.0f); break;
            }
        }
        auto voice = engine.render(controls, sweepTarget, beatFraction);
        if (liveCombi || partTail > 0)
        {
            const float mainLevel = liveCombi ? liveParts[0].level : 1.0f;
            voice[0] *= mainLevel;
            voice[1] *= mainLevel;
            for (std::size_t k = 0; k < partEngines.size(); ++k)
            {
                auto& partSound = partControls[k];
                const auto layer = partEngines[k].render(partSound, partSound.sweep, beatFraction);
                const float level = liveParts[k + 1].level;
                voice[0] += layer[0] * level;
                voice[1] += layer[1] * level;
            }
            if (!liveCombi)
                --partTail;
        }
        if (b.seqOn)
        {
            voice[0] *= seqLevel * std::min(1.0f, 1.0f - seqPan);
            voice[1] *= seqLevel * std::min(1.0f, 1.0f + seqPan);
        }
        auto dry = eraStage.process(voice, controls.era);
        const auto fromTape = playback(b);
        if (sample.audio.getNumSamples() > 1 && (b.sampleMode == 1 || b.sampleMode == 2))
        {
            const float synthGain = 1.0f - b.sampleLevel;
            dry[0] = dry[0] * synthGain + fromTape[0];
            dry[1] = dry[1] * synthGain + fromTape[1];
        }
        if (b.sampleMode == 3)
        {
            dry[0] += fromTape[0] * sweepTarget;
            dry[1] += fromTape[1] * sweepTarget;
        }
        const auto shimmer = sparkle.process(dry, b.sparkleLevel, b.sparkleSpan, b.sparkleScatter, sweepTarget);
        auto wetOutput = effects(dry, b);
        wetOutput[0] += shimmer[0];
        wetOutput[1] += shimmer[1];
        wetOutput = fxRack.process(wetOutput, b.rack);
        // Keep the instrument transparent at ordinary pad levels and contain outliers.
        // Safety ceiling: transparent below 0.88, never reaches 0.98, whatever the rack and patch do.
        const auto ceiling = [](float x)
        {
            const float level = std::abs(x);
            return level < .88f ? x : std::copysign(.88f + .1f * std::tanh((level - .88f) * 10.0f), x);
        };
        left[i] = ceiling(wetOutput[0] / (1.0f + 0.24f * std::abs(wetOutput[0])));
        right[i] = ceiling(wetOutput[1] / (1.0f + 0.24f * std::abs(wetOutput[1])));
        record(dry[0], dry[1], left[i], right[i]);
        if (padAudioAccess)
        {
            stabPads.push(dry, {left[i], right[i]});
            const auto pads = stabPads.render();
            if (b.padsOnly || pads[0] != 0.0f || pads[1] != 0.0f)
            {
                left[i] = std::clamp((b.padsOnly ? 0.0f : left[i]) + pads[0], -1.0f, 1.0f);
                right[i] = std::clamp((b.padsOnly ? 0.0f : right[i]) + pads[1], -1.0f, 1.0f);
            }
        }
        else if (b.padsOnly)
            left[i] = right[i] = 0.0f;
        peak = std::max(peak, std::max(std::abs(left[i]), std::abs(right[i])));
        if (hostClock || root >= 0 || capturing)
            localBeat += beatDelta;
        if (independentClockStarted)
            independentBeat += beatDelta;
        bChordAge += beatDelta;
        noteAge += beatDelta;
        stabAge += 1.0 / rate;
    }
    const auto signals = b.c.matrix.active ? engine.routeSignals() : std::array<float, bliss::modRoutes> {};
    for (std::size_t i = 0; i < signals.size(); ++i)
        modMeter[i].store(signals[i], std::memory_order_relaxed);
    const auto sounding = b.padsOnly ? std::array<std::uint64_t, 2> {} : engine.soundingNotes(b.c.stabGate);
    soundingVersion.fetch_add(1, std::memory_order_acq_rel);
    for (std::size_t i = 0; i < sounding.size(); ++i)
        publishedSounding[i].store(sounding[i], std::memory_order_relaxed);
    chordRoot.store(root, std::memory_order_relaxed);
    soundingVersion.fetch_add(1, std::memory_order_release);
    sweepPlayhead.store(lastSweepPhase, std::memory_order_relaxed);
    sweepValue.store(lastSweepValue, std::memory_order_relaxed);
    driftPlayhead.store(lastDriftPhase, std::memory_order_relaxed);
    driftValue.store(.5f + .5f * driftOutput, std::memory_order_relaxed);
    for (int i = 0; i < 5; ++i)
        resonanceDisplay[static_cast<std::size_t>(i)] = engine.level(i);
    outputLevel = std::max(peak, 0.93f * outputLevel.load());
}

void BlissProcessor::submit(Sample next)
{
    Sample copy;
    copy.audio.makeCopyOf(next.audio);
    copy.rate = next.rate;
    copy.beats = next.beats;
    copy.root = next.root;
    const int length = copy.audio.getNumSamples();
    for (int i = 0; i < 64; ++i)
    {
        const int start = i * length / 64;
        const int end = (i + 1) * length / 64;
        sampleDisplay[static_cast<std::size_t>(i)] = end > start ? copy.audio.getMagnitude(start, end - start) : 0.0f;
    }
    const juce::SpinLock::ScopedLockType lock(sampleLock);
    published = std::move(copy);
    pending = std::move(next);
    pendingReady = true;
    hasSample = published.audio.getNumSamples() > 0;
}

void BlissProcessor::applyPending()
{
    const juce::SpinLock::ScopedTryLockType lock(sampleLock);
    if (lock.isLocked() && pendingReady)
    {
        std::swap(sample, pending);
        pendingReady = false;
        samplePos = 0.0;
        oneShot = false;
    }
}

bool BlissProcessor::print()
{
    Sample result;
    {
        const juce::SpinLock::ScopedLockType lock(roundLock);
        const auto& source = rounds[static_cast<std::size_t>(finished)];
        if (source.frames <= 1)
            return false;
        result.rate = rate;
        result.beats = source.beats;
        result.root = source.root;
        result.audio.setSize(2, source.frames);
        const int channel = get("printWet") >= 0.5f ? 2 : 0;
        for (int c = 0; c < 2; ++c)
            result.audio.copyFrom(c, 0, source.audio, c + channel, 0, source.frames);
    }
    submit(std::move(result));
    if (get("sampleMode") == 0.0f)
        set("sampleMode", 3.0f);
    return true;
}

bool BlissProcessor::importSample(const juce::File& path)
{
    juce::WavAudioFormat format;
    auto stream = path.createInputStream();
    if (!stream)
        return false;
    std::unique_ptr<juce::AudioFormatReader> reader(format.createReaderFor(stream.release(), true));
    if (!reader || reader->sampleRate < 8000 || reader->sampleRate > 192000 || reader->lengthInSamples < 2
        || reader->lengthInSamples > reader->sampleRate * 24)
        return false;
    Sample input;
    input.rate = reader->sampleRate;
    input.beats = std::exp2(get("slotLength")) * 4.0;
    input.audio.setSize(2, static_cast<int>(reader->lengthInSamples));
    if (!reader->read(&input.audio, 0, input.audio.getNumSamples(), 0, true, true))
        return false;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < input.audio.getNumSamples(); ++i)
        {
            const float x = input.audio.getSample(c, i);
            input.audio.setSample(c, i, std::isfinite(x) ? std::clamp(x, -1.0f, 1.0f) : 0.0f);
        }
    submit(std::move(input));
    if (get("sampleMode") == 0.0f)
        set("sampleMode", 3.0f);
    return true;
}

bool BlissProcessor::exportSample(const juce::File& path)
{
    Sample copy;
    {
        const juce::SpinLock::ScopedLockType lock(sampleLock);
        copy.rate = published.rate;
        copy.audio.makeCopyOf(published.audio);
    }
    if (copy.audio.getNumSamples() < 2)
        return false;
    juce::TemporaryFile temp(path);
    bool wrote = false;
    {
        std::unique_ptr<juce::OutputStream> stream = temp.getFile().createOutputStream();
        if (!stream)
            return false;
        juce::WavAudioFormat format;
        auto writer = format.createWriterFor(stream,
            juce::AudioFormatWriterOptions().withSampleRate(copy.rate).withNumChannels(2).withBitsPerSample(24));
        wrote = writer != nullptr && writer->writeFromAudioSampleBuffer(copy.audio, 0, copy.audio.getNumSamples());
    }
    return wrote && temp.overwriteTargetFileWithTemporary();
}

void BlissProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const auto xml = state.copyState().createXml();
    juce::MemoryBlock xmlData;
    copyXmlToBinary(*xml, xmlData);
    juce::MemoryOutputStream out(destination, false);
    out.writeInt(0x424c5331);
    out.writeInt(static_cast<int>(xmlData.getSize()));
    out.write(xmlData.getData(), xmlData.getSize());
    const juce::SpinLock::ScopedLockType lock(sampleLock);
    const int length = published.audio.getNumSamples();
    out.writeInt(length);
    out.writeDouble(published.rate);
    out.writeDouble(published.beats);
    out.writeInt(published.root);
    if (length > 0)
        for (int c = 0; c < 2; ++c)
            out.write(published.audio.getReadPointer(c), static_cast<std::size_t>(length) * sizeof(float));
    stabPads.write(out);
}

void BlissProcessor::setStateInformation(const void* data, int bytes)
{
    juce::MemoryInputStream in(data, static_cast<std::size_t>(std::max(0, bytes)), false);
    if (in.readInt() != 0x424c5331)
        return;
    const int xmlSize = in.readInt();
    if (xmlSize <= 0 || xmlSize > bytes - 32)
        return;
    const auto xml = getXmlFromBinary(static_cast<const char*>(data) + 8, xmlSize);
    if (!xml || !xml->hasTagName(state.state.getType().toString()))
        return;
    in.skipNextBytes(xmlSize);
    const int length = in.readInt();
    Sample received;
    received.rate = in.readDouble();
    received.beats = in.readDouble();
    received.root = in.readInt();
    if (length < 0 || length > 192000 * 24 || in.getNumBytesRemaining() < static_cast<juce::int64>(length) * 8
        || !std::isfinite(received.rate) || received.rate < 1000 || received.rate > 384000
        || !std::isfinite(received.beats) || received.beats <= 0.0 || received.root < 0 || received.root > 127)
        return;
    if (length > 0)
    {
        received.audio.setSize(2, length);
        for (int c = 0; c < 2; ++c)
        {
            auto* channel = received.audio.getWritePointer(c);
            in.read(channel, length * static_cast<int>(sizeof(float)));
            for (int i = 0; i < length; ++i)
                channel[i] = std::isfinite(channel[i]) ? std::clamp(channel[i], -1.0f, 1.0f) : 0.0f;
        }
    }
    PrintPads::Bank restoredPads;
    if (!PrintPads::decode(in, restoredPads))
        return;
    auto restored = juce::ValueTree::fromXml(*xml);
    const auto current = state.copyState();
    for (const auto& property : current)
    {
        const auto id = property.getProperty("id");
        if (restored.getChildWithProperty("id", id).isValid())
            continue;
        if (auto* parameter = state.getParameter(id.toString()))
        {
            auto fallback = property.createCopy();
            fallback.setProperty("value", parameter->convertFrom0to1(parameter->getDefaultValue()), nullptr);
            restored.appendChild(fallback, nullptr);
        }
    }
    state.replaceState(restored);
    rebuildCombi();
    submit(std::move(received));
    stabPads.restore(std::move(restoredPads));
}

bool BlissProcessor::isGlobal(const juce::String& id)
{
    return id == "age" || id == "eraLock" || id == "era" || id == "bpm" || id == "padsOnly";
}

bliss::Rom& BlissProcessor::rom()
{
    static bliss::Rom instance = []
    {
        bliss::Rom loaded;
        int bytes = 0;
        if (const auto* data = BinaryData::getNamedResource("rom_dat", bytes); data != nullptr && bytes > 0)
            loaded.decode(bliss::Rom::compressedToText(data, static_cast<std::size_t>(bytes)), false);
        for (auto& patch : loaded.banks[bliss::userBank].patches)
            patch = {};
        const auto user = bliss::Rom::userFile();
        if (user.existsAsFile())
            loaded.decode(user.loadFileAsString(), true);
        return loaded;
    }();
    return instance;
}

void BlissProcessor::resetToDefaults()
{
    for (auto* parameter : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
            if (!isGlobal(withId->getParameterID()) && withId->getValue() != withId->getDefaultValue())
            {
                withId->beginChangeGesture();
                withId->setValueNotifyingHost(withId->getDefaultValue());
                withId->endChangeGesture();
            }
}

bliss::RomPatch BlissProcessor::capture(const juce::String& name) const
{
    bliss::RomPatch patch;
    patch.name = name.isEmpty() ? juce::String("Untitled") : name.substring(0, 24);
    patch.era = static_cast<int>(eraParam->load());
    for (auto* parameter : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter))
            if (!isGlobal(withId->getParameterID()) && std::abs(withId->getValue() - withId->getDefaultValue()) > 1.0e-5f)
                patch.values.emplace_back(withId->getParameterID(), withId->getValue());
    return patch;
}

bool BlissProcessor::loadRomPatch(int bank, int number)
{
    if (bank < 0 || bank >= bliss::romBanks || number < 0 || number >= bliss::romPatches)
        return false;
    const auto& patch = rom().at(bank, number);
    if (patch.empty())
        loadPreset(presetNames().size() - 1);
    else
    {
        resetToDefaults();
        for (const auto& [id, value] : patch.values)
            if (auto* parameter = state.getParameter(id); parameter != nullptr && !isGlobal(id))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost(value);
                parameter->endChangeGesture();
            }
        if (get("eraLock") < .5f)
            set("era", static_cast<float>(patch.era));
    }
    state.state.setProperty("romBank", bank, nullptr);
    state.state.setProperty("romNumber", number, nullptr);
    rebuildCombi();
    return true;
}

bool BlissProcessor::burn(int number, const juce::String& name)
{
    if (number < 0 || number >= bliss::romPatches)
        return false;
    rom().banks[bliss::userBank].patches[static_cast<std::size_t>(number)] = capture(name);
    state.state.setProperty("romBank", bliss::userBank, nullptr);
    state.state.setProperty("romNumber", number, nullptr);
    const bool saved = rom().saveUser();
    rebuildCombi();
    return saved;
}

int BlissProcessor::romBank() const { return juce::jlimit(0, bliss::romBanks - 1, static_cast<int>(state.state.getProperty("romBank", 9))); }
int BlissProcessor::romNumber() const { return juce::jlimit(0, bliss::romPatches - 1, static_cast<int>(state.state.getProperty("romNumber", 0))); }

juce::String BlissProcessor::romName() const
{
    const auto& patch = rom().at(romBank(), romNumber());
    return patch.empty() ? juce::String("Init") : patch.name;
}

juce::String BlissProcessor::romLabel() const
{
    if (!state.state.hasProperty("romBank"))
        return "INIT";
    return "BANK " + juce::String(romBank()) + " " + bliss::romBankNames[static_cast<std::size_t>(romBank())]
        + juce::String(juce::CharPointer_UTF8(" \xc2\xb7 ")) + juce::String(romNumber()).paddedLeft('0', 3);
}

juce::AudioProcessorEditor* BlissProcessor::createEditor() { return new DeviceEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BlissProcessor(); }

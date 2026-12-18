// Patch Burner: fills the factory rom (banks 0-8, 100 patches each) from the hand-made seed presets.
// For every bank it keeps the seeds, then mutates them inside the bank's rules, renders each candidate,
// and rejects patches that clip, stay silent or sound too close to one already burned.
// Usage: bliss_burner <path to Resources/rom.dat>   or   bliss_burner --demo <folder>
#include "../Source/Plugin.h"
#include <cmath>
#include <complex>
#include <iostream>
#include <map>
#include <numeric>
#include <random>

namespace
{
constexpr double rate = 48000.0;
constexpr int blockSize = 256;

struct BankRule
{
    std::vector<const char*> seeds;
    std::array<float, 3> eraWeights;
    float minAttack = 0, maxAttack = 3, minRelease = 0, maxRelease = 5, maxCutoff = 14000;
    std::vector<const char*> first, second;
};

// Hand-made seeds for the new engines. They start from Init Synth; values are plain parameter units.
// "trem" adds a suitcase tremolo and auto pan on matrix LFO 1.
struct HandSeed
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};
const std::vector<HandSeed> handSeeds {
    {"Deep Tines", {{"fxEnsemble", .3f}, {"fxReverb", .15f}, {"engine", 3}, {"engine1", .35f}, {"engine2", .3f}, {"engine3", .75f}, {"engine4", .3f}, {"cutoff", 2600},
                    {"end", 4000}, {"res", .1f}, {"core", 1}, {"attack", .005f}, {"ampDecay", 1.5f}, {"ampSustain", .9f},
                    {"release", .45f}, {"envAmount", .6f}, {"envTime", .5f}, {"keyTrack", .5f}, {"depth", .28f}, {"fx", 0}, {"drive", .2f}}},
    {"Suitcase Night", {{"engine", 3}, {"engine1", .55f}, {"engine2", .45f}, {"engine3", .6f}, {"engine4", .6f}, {"cutoff", 3400},
                        {"end", 5000}, {"res", .1f}, {"core", 1}, {"attack", .005f}, {"ampSustain", .92f}, {"release", .4f},
                        {"envAmount", .4f}, {"depth", .22f}, {"fx", 1}, {"trem", 4.6f}}},
    {"Glass Stage", {{"engine", 3}, {"engine1", .75f}, {"engine2", .7f}, {"engine3", .5f}, {"engine4", .2f}, {"cutoff", 5200},
                     {"end", 7000}, {"core", 1}, {"attack", .005f}, {"release", .5f}, {"depth", .35f}, {"fx", 2}}},
    {"Basement Reed", {{"fxDrive", .35f}, {"engine", 4}, {"engine1", .6f}, {"engine2", .35f}, {"engine3", .6f}, {"engine4", .25f}, {"cutoff", 3000},
                       {"end", 4200}, {"core", 1}, {"attack", .005f}, {"release", .35f}, {"depth", .25f}, {"fx", 1}, {"trem", 5.5f}}},
    {"Velvet Reed", {{"engine", 4}, {"engine1", .3f}, {"engine2", .2f}, {"engine3", .75f}, {"engine4", 0}, {"cutoff", 2200},
                     {"end", 3200}, {"core", 1}, {"attack", .006f}, {"release", .5f}, {"depth", .3f}, {"fx", 0}}},
    {"Vowel Rom", {{"engine", 2}, {"engine1", .45f}, {"engine2", .3f}, {"engine3", 0}, {"engine4", .25f}, {"attack", .3f},
                   {"release", 1.2f}, {"cutoff", 3000}, {"end", 4500}, {"depth", .4f}, {"fx", 2}}},
    {"Digital Glass", {{"engine", 2}, {"engine1", .9f}, {"engine2", .7f}, {"engine3", .35f}, {"engine4", .1f}, {"attack", .005f},
                       {"ampDecay", .9f}, {"ampSustain", .4f}, {"release", .8f}, {"cutoff", 7000}, {"end", 9000}, {"depth", .3f}}},
    {"Wave Weather", {{"fxReverb", .4f}, {"fxSize", .85f}, {"engine", 2}, {"engine1", .2f}, {"engine2", .8f}, {"engine3", 0}, {"engine4", .7f}, {"attack", .9f},
                      {"release", 2.5f}, {"cutoff", 1800}, {"end", 3000}, {"depth", .5f}, {"fx", 2}}},
    {"Super Strings", {{"fxEnsemble", .6f}, {"fxReverb", .3f}, {"fxSize", .7f}, {"engine", 1}, {"engine1", .35f}, {"engine2", .6f}, {"engine3", 0}, {"engine4", .6f}, {"attack", .45f},
                       {"release", 1.4f}, {"cutoff", 2400}, {"end", 4000}, {"depth", .4f}, {"fx", 0}}},
    {"Euphoria Lead", {{"fxDelay", .28f}, {"fxDelayTime", 2}, {"fxFeedback", .45f}, {"fxReverb", .25f}, {"engine", 1}, {"engine1", .45f}, {"engine2", .8f}, {"engine3", .4f}, {"engine4", .5f}, {"attack", .005f},
                       {"release", .4f}, {"cutoff", 5000}, {"end", 7000}, {"res", .25f}, {"depth", .3f}, {"fx", 1}}},
    {"Super Sub Bass", {{"engine", 1}, {"engine1", .15f}, {"engine2", .3f}, {"engine3", .9f}, {"engine4", 0}, {"playMode", 1},
                        {"cutoff", 600}, {"end", 900}, {"envAmount", 2}, {"envTime", .25f}, {"res", .3f}, {"attack", .005f},
                        {"release", .15f}, {"depth", 0}}},
    {"Tine Bell", {{"fxDelay", .2f}, {"fxDelayTime", 4}, {"fxReverb", .3f}, {"engine", 3}, {"engine1", .8f}, {"engine2", 1}, {"engine3", .5f}, {"engine4", .1f}, {"cutoff", 8000},
                   {"end", 10000}, {"core", 1}, {"attack", .005f}, {"release", 1.0f}, {"depth", .4f}, {"fx", 2}}},
};

// Banks 0-8. The user bank (9) stays empty.
const std::array<BankRule, 9> rules {{
    {{"Deep Tines", "Suitcase Night", "Glass Stage", "Basement Reed", "Velvet Reed", "Club Organ", "2-Step Organ", "Orchid Key", "Touch Alloy", "Little Thunder", "Factory Reed"},
     {.5f, .5f, 0}, 0, .03f, 0, 1.2f, 14000,
     {"Felt", "Ivory", "Velvet", "Club", "Suitcase", "Ballroom", "Basement", "Soft", "Late", "Dusty"},
     {"Keys", "Tines", "Organ", "Reed", "Piano", "Board", "Bars", "Touch", "Hammer", "Room"}},
    {{"Vowel Rom", "Digital Glass", "Vocal Glass", "Vowel Transmission", "Glass Blanket", "Tape Ice", "Skyglass", "Orbit Scan", "FM Window", "Comb Cartography"},
     {0, .7f, .3f}, 0, 3, 0, 5, 14000,
     {"Rom", "Card", "Wave", "Vector", "Digital", "Sample", "Chip", "Memory", "Index", "Data"},
     {"Glass", "Choir", "Voice", "Window", "Scan", "Mirror", "Prism", "Address", "Bloom", "Ice"}},
    {{"Afterimage", "Wave Weather", "Wide Relay", "Dust Choir", "Station Air", "Three Satellites", "Noise Chapel", "Radio Hand",
      "Paper Bloom", "Chrome Breathing", "Canopy Relay", "Afterglow", "Far Receiver"},
     {.7f, .3f, 0}, .15f, 3, .6f, 5, 14000,
     {"Slow", "Wide", "Far", "Night", "Warm", "Dust", "Paper", "Long", "Quiet", "Deep"},
     {"Pad", "Air", "Choir", "Haze", "Field", "Blanket", "Bloom", "Drift", "Horizon", "Weather"}},
    {{"Late Rack", "Four Lights", "Last Tram", "Underpass 11"},
     {1 / 3.f, 1 / 3.f, 1 / 3.f}, 0, 3, 0, 5, 14000,
     {"Stack", "Split", "Layer", "Double", "Rack", "Combi", "Twin", "Dual", "Grand", "Wide"},
     {"Lights", "Tram", "Rack", "Stack", "Station", "Hall", "Lane", "Union", "Tower", "Bridge"}},
    {{"Super Strings", "Soft Relay", "Satin Octaves", "Night Ribbon"},
     {.5f, .5f, 0}, .08f, 3, .4f, 5, 14000,
     {"Satin", "Silk", "Night", "Soft", "Velvet", "Silver", "Low", "High", "Warm", "Distant"},
     {"Strings", "Ensemble", "Ribbon", "Octaves", "Section", "Bows", "Orchestra", "Lines", "Sheet", "Choir"}},
    {{"Euphoria Lead", "Metro Glass", "Reverse Address", "Spool Ratchet", "Long Division", "Prism Steps", "Glass Meridian",
      "Prism Relay", "Ratchet Glass"},
     {0, .2f, .8f}, 0, 3, 0, 5, 14000,
     {"Laser", "Prism", "Metro", "Hyper", "Euphoric", "Gate", "Ratchet", "Neon", "Pulse", "Star"},
     {"Steps", "Gate", "Arp", "Lead", "Glass", "Meridian", "Runner", "Sequence", "Signal", "Rise"}},
    {{"Ring Glass Mallet", "Tine Bell", "Silver Teeth", "Phase Clamp", "Recoil Relay", "Teeth in Orbit"},
     {0, .5f, .5f}, 0, .02f, 0, 5, 14000,
     {"Silver", "Glass", "Crystal", "Ring", "Orbit", "Bright", "Tiny", "Cold", "Clear", "Frozen"},
     {"Bell", "Mallet", "Teeth", "Chime", "Kalimba", "Glass", "Marimba", "Spark", "Drop", "Bowl"}},
    {{"Low Pressure", "Super Sub Bass", "Valve Jack", "Sidechain-less", "Torque Lane", "Signal Through Wall", "Reverse Polarity"},
     {.8f, .2f, 0}, 0, 3, 0, 5, 3200,
     {"Low", "Sub", "Torque", "Valve", "Rubber", "Heavy", "Under", "Round", "Dark", "Pressure"},
     {"Bass", "Pressure", "Line", "Jack", "Floor", "Wall", "Engine", "Pulse", "Weight", "Root"}},
    {{"Basement Stab", "Pocket Stab", "Dub Shutter", "Hollow Strike", "Dry Floor", "Basement Answer",
      "Concrete Pulse", "Low Brass", "Copper Swell", "Chrome Lead", "Dry Poly Brass", "Velvet Phase"},
     {.4f, .35f, .25f}, 0, .02f, 0, .5f, 14000,
     {"Pocket", "Dub", "Basement", "Concrete", "Copper", "Chrome", "Dry", "Hollow", "Short", "Garage"},
     {"Stab", "Hit", "Brass", "Strike", "Shutter", "Answer", "Chord", "Punch", "Shot", "Pulse"}},
}};

// Chance of each voice engine per bank: VA, SUPER, WAVE, TINE, REED.
const std::array<std::array<float, 5>, 9> engineOdds {{
    {.15f, 0, .1f, .45f, .3f},   // KEYS
    {.45f, 0, .55f, 0, 0},       // ROM
    {.55f, .2f, .25f, 0, 0},     // PADS
    {.55f, .2f, .15f, .1f, 0},   // COMBI
    {.55f, .45f, 0, 0, 0},       // STRINGS
    {.4f, .5f, .1f, 0, 0},       // TRANCE
    {.4f, 0, .25f, .35f, 0},     // BELLS
    {.65f, .15f, .15f, 0, .05f}, // BASS
    {.45f, .25f, .1f, .1f, .1f}  // STABS
}};

// Chance per bank that a variant uses each FX rack unit: drive, ensemble, delay, reverb.
const std::array<std::array<float, 4>, 9> rackOdds {{
    {.3f, .4f, .15f, .4f},  // KEYS
    {.1f, .3f, .35f, .6f},  // ROM
    {.05f, .5f, .3f, .9f},  // PADS
    {.1f, .4f, .3f, .6f},   // COMBI
    {.05f, .8f, .15f, .9f}, // STRINGS
    {.15f, .2f, .7f, .5f},  // TRANCE
    {.05f, .3f, .4f, .6f},  // BELLS
    {.4f, .1f, .05f, .1f},  // BASS
    {.25f, .2f, .3f, .4f}   // STABS
}};

// Continuous parameters the burner may move, with how far (in normalised units).
const std::vector<std::pair<const char*, float>> movable {
    {"cutoff", .10f}, {"end", .10f}, {"res", .14f}, {"drive", .14f}, {"drift", .18f}, {"texture", .10f},
    {"attack", .08f}, {"release", .08f}, {"ampDecay", .10f}, {"ampSustain", .14f}, {"balance", .16f},
    {"detune", .12f}, {"pwm", .16f}, {"lfoRate", .12f}, {"filterLfo", .08f}, {"envAmount", .10f},
    {"envTime", .10f}, {"keyTrack", .14f}, {"depth", .14f}, {"noiseMix", .06f}, {"ringMix", .06f},
    {"pulse", .14f}, {"feedback", .12f}, {"filterMix", .10f}, {"sparkleMix", .10f}};

void fft(std::vector<std::complex<float>>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const float angle = -6.2831853f / static_cast<float>(len);
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<float> w(1);
            for (std::size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

struct Render
{
    float peak = 0, rms = 0;
    bool finite = true;
    std::vector<float> print; // 24 log bands + 8 loudness steps, in dB
};

Render render(BlissProcessor& patch, int bank)
{
    patch.prepareToPlay(rate, blockSize);
    const int length = static_cast<int>(rate * 2.0), noteOff = static_cast<int>(rate * 1.5);
    juce::AudioBuffer<float> out(2, length), block(2, blockSize);
    juce::MidiBuffer midi;
    const bool lane = patch.get("mode") > .5f;
    const auto play = static_cast<bliss::PlayMode>(static_cast<int>(patch.get("playMode")));
    std::vector<int> keys;
    if (bank == 7 || play == bliss::PlayMode::mono)
        keys = {36};
    else if (lane)
        keys = {48};
    else if (play != bliss::PlayMode::poly)
        keys = {48, 55, 63};
    else
        keys = {48, 55, 58, 63};
    for (int offset = 0; offset < length; offset += blockSize)
    {
        midi.clear();
        if (offset == 0)
            for (int key : keys)
                midi.addEvent(juce::MidiMessage::noteOn(1, key, .85f), 0);
        if (noteOff >= offset && noteOff < offset + blockSize)
            for (int key : keys)
                midi.addEvent(juce::MidiMessage::noteOff(1, key), noteOff - offset);
        block.clear();
        patch.processBlock(block, midi);
        const int count = std::min(blockSize, length - offset);
        for (int c = 0; c < 2; ++c)
            out.copyFrom(c, offset, block, c, 0, count);
    }
    Render result;
    double sum = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < length; ++i)
        {
            const float x = out.getSample(c, i);
            if (!std::isfinite(x))
                result.finite = false;
            result.peak = std::max(result.peak, std::abs(x));
            sum += static_cast<double>(x) * x;
        }
    result.rms = static_cast<float>(std::sqrt(sum / (2.0 * length)));
    if (!result.finite)
        return result;
    constexpr std::size_t size = 2048;
    std::array<double, 24> bands {};
    for (int start = 0; start + static_cast<int>(size) <= length; start += static_cast<int>(size))
    {
        std::vector<std::complex<float>> frame(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            const float window = .5f - .5f * std::cos(6.2831853f * static_cast<float>(i) / size);
            frame[i] = .5f * (out.getSample(0, start + static_cast<int>(i)) + out.getSample(1, start + static_cast<int>(i))) * window;
        }
        fft(frame);
        for (std::size_t bin = 1; bin < size / 2; ++bin)
        {
            const double hz = bin * rate / size;
            const int band = juce::jlimit(0, 23, static_cast<int>(std::log2(hz / 40.0) * 2.4));
            bands[static_cast<std::size_t>(band)] += std::norm(frame[bin]);
        }
    }
    for (double band : bands)
        result.print.push_back(static_cast<float>(10.0 * std::log10(band + 1.0e-9)));
    const float mean = std::accumulate(result.print.begin(), result.print.end(), 0.0f) / result.print.size();
    for (auto& value : result.print)
        value -= mean;
    for (int segment = 0; segment < 8; ++segment)
    {
        const int span = length / 8;
        const float level = out.getRMSLevel(0, segment * span, span);
        result.print.push_back(.6f * 20.0f * std::log10(level + 1.0e-5f) - .6f * 20.0f * std::log10(result.rms + 1.0e-5f));
    }
    return result;
}

float distance(const std::vector<float>& a, const std::vector<float>& b)
{
    double sum = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        sum += (a[i] - b[i]) * (a[i] - b[i]);
    return static_cast<float>(std::sqrt(sum / a.size()));
}

void setNormalised(BlissProcessor& patch, const juce::String& id, float value)
{
    if (auto* parameter = patch.state.getParameter(id))
        parameter->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, value));
}

float normalised(BlissProcessor& patch, const juce::String& id)
{
    return patch.state.getParameter(id)->getValue();
}

bool loadSeed(BlissProcessor& patch, const juce::String& seed)
{
    const auto names = BlissProcessor::presetNames();
    patch.resetToDefaults();
    if (const int index = names.indexOf(seed); index >= 0)
    {
        patch.loadPreset(index);
        return true;
    }
    for (const auto& hand : handSeeds)
        if (seed == hand.name)
        {
            patch.loadPreset(names.size() - 1);
            for (const auto& [id, value] : hand.values)
            {
                if (juce::String(id) == "trem")
                {
                    patch.set("modOn", 1.0f);
                    patch.set("modLfo1", value);
                    patch.set(BlissProcessor::modRouteId(0, 0), static_cast<float>(bliss::ModSource::lfo1));
                    patch.set(BlissProcessor::modRouteId(0, 1), static_cast<float>(bliss::ModTarget::level));
                    patch.set(BlissProcessor::modRouteId(0, 2), .3f);
                    patch.set(BlissProcessor::modRouteId(1, 0), static_cast<float>(bliss::ModSource::lfo1));
                    patch.set(BlissProcessor::modRouteId(1, 1), static_cast<float>(bliss::ModTarget::pan));
                    patch.set(BlissProcessor::modRouteId(1, 2), .55f);
                }
                else
                    patch.set(id, value);
            }
            return true;
        }
    return false;
}

void constrain(BlissProcessor& patch, const BankRule& rule)
{
    patch.set("attack", juce::jlimit(std::max(.005f, rule.minAttack), rule.maxAttack, patch.get("attack")));
    patch.set("release", juce::jlimit(std::max(.03f, rule.minRelease), rule.maxRelease, patch.get("release")));
    patch.set("cutoff", std::min(patch.get("cutoff"), rule.maxCutoff));
    patch.set("end", std::min(patch.get("end"), rule.maxCutoff * 1.8f));
}

int pickEra(const BankRule& rule, std::mt19937& random)
{
    std::discrete_distribution<int> era(rule.eraWeights.begin(), rule.eraWeights.end());
    return era(random);
}
}

// Demo: renders a short two-chord phrase for a few patches of every bank, one WAV per bank.
int demo(const juce::File& folder)
{
    folder.createDirectory();
    const auto& rom = BlissProcessor::rom();
    for (int bank = 0; bank < bliss::userBank; ++bank)
    {
        std::vector<int> picks;
        std::array<bool, 5> seen {};
        for (int n = 0; n < bliss::romPatches && picks.size() < 5; ++n)
        {
            int engine = 0;
            for (const auto& [id, value] : rom.at(bank, n).values)
                if (id == "engine")
                    engine = juce::roundToInt(value * 4.0f);
            if (!seen[static_cast<std::size_t>(engine)] || (n == 0))
            {
                seen[static_cast<std::size_t>(engine)] = true;
                picks.push_back(n);
            }
        }
        const int perPatch = static_cast<int>(rate * 3.4);
        juce::AudioBuffer<float> out(2, perPatch * static_cast<int>(picks.size()));
        out.clear();
        juce::String names;
        for (std::size_t p = 0; p < picks.size(); ++p)
        {
            BlissProcessor patch;
            patch.loadRomPatch(bank, picks[p]);
            patch.set("bpm", 124.0f);
            patch.prepareToPlay(rate, blockSize);
            names << juce::String(picks[p]).paddedLeft('0', 3) << ' ' << rom.at(bank, picks[p]).name << " | ";
            const bool single = patch.get("mode") > .5f || bank == 7
                || static_cast<int>(patch.get("playMode")) == static_cast<int>(bliss::PlayMode::mono);
            const std::vector<int> first = single ? std::vector<int> {bank == 7 ? 36 : 48} : std::vector<int> {48, 55, 58, 62, 63};
            const std::vector<int> second = single ? std::vector<int> {bank == 7 ? 32 : 44} : std::vector<int> {44, 51, 55, 58, 60};
            juce::AudioBuffer<float> block(2, blockSize);
            juce::MidiBuffer midi;
            const int change = static_cast<int>(rate * 1.4), stop = static_cast<int>(rate * 2.7);
            for (int offset = 0; offset < perPatch; offset += blockSize)
            {
                midi.clear();
                const auto at = [&](int position, const std::vector<int>& keys, bool on)
                {
                    if (position >= offset && position < offset + blockSize)
                        for (int key : keys)
                            midi.addEvent(on ? juce::MidiMessage::noteOn(1, key, .8f) : juce::MidiMessage::noteOff(1, key), position - offset);
                };
                at(0, first, true);
                at(change - 1, first, false);
                at(change, second, true);
                at(stop, second, false);
                block.clear();
                patch.processBlock(block, midi);
                const int count = std::min(blockSize, perPatch - offset);
                for (int c = 0; c < 2; ++c)
                    out.copyFrom(c, static_cast<int>(p) * perPatch + offset, block, c, 0, count);
            }
        }
        const auto file = folder.getChildFile(juce::String(bank) + "-" + bliss::romBankNames[static_cast<std::size_t>(bank)] + ".wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions().withSampleRate(rate).withNumChannels(2).withBitsPerSample(16));
        if (!writer || !writer->writeFromAudioSampleBuffer(out, 0, out.getNumSamples()))
            return 1;
        std::cout << file.getFileName() << ": " << names << '\n';
    }
    return 0;
}

// COMBI bank: every patch becomes a combi. Part 1 is the burned sound; the other parts point at rom patches.
// Styles rotate: pad/strings layer, bass split, velocity bell switch over a pad bed, layer plus split.
void addCombi(bliss::RomPatch& captured, int index, std::mt19937& random, BlissProcessor& patch)
{
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    auto put = [&](const juce::String& id, float plain)
    {
        captured.values.emplace_back(id, patch.state.getParameter(id)->convertTo0to1(plain));
    };
    auto pick = [&](int bank) { return static_cast<float>(bank * bliss::romPatches + static_cast<int>(random() % 40)); };
    put("combiOn", 1);
    const int style = index % 4;
    if (style == 0 || style == 3)
    {
        put("part2On", 1);
        put("part2Patch", pick(unit(random) < .5f ? 2 : 4));
        put("part2Level", .4f + .25f * unit(random));
    }
    if (style == 1 || style == 3)
    {
        put("part1KeyLo", 55);
        put("part3On", 1);
        put("part3Patch", pick(7));
        put("part3KeyHi", 54);
        put("part3Level", .7f + .15f * unit(random));
    }
    if (style == 2)
    {
        put("part2On", 1);
        put("part2Patch", pick(6));
        put("part2VelLo", 96);
        put("part2Level", .5f + .2f * unit(random));
        put("part3On", 1);
        put("part3Patch", pick(2));
        put("part3Level", .35f + .2f * unit(random));
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: bliss_burner <rom.dat>\n";
        return 1;
    }
    juce::ScopedJuceInitialiser_GUI juce;
    if (argc == 3 && juce::String(argv[1]) == "--demo")
        return demo(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]));
    const auto names = BlissProcessor::presetNames();
    std::mt19937 random(0x0b1155u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    std::mt19937 combiRandom(0xc0b1u);
    BlissProcessor patch;
    juce::String text;
    for (int bank = 0; bank < static_cast<int>(rules.size()); ++bank)
    {
        const auto& rule = rules[static_cast<std::size_t>(bank)];
        std::vector<std::vector<float>> prints;
        std::vector<juce::String> used;
        int burned = 0, clipped = 0, silent = 0, similar = 0, broken = 0;
        auto keep = [&](const juce::String& name, int era, const Render& result)
        {
            patch.set("era", static_cast<float>(era));
            auto captured = patch.capture(name);
            captured.era = era;
            if (bank == 3)
                addCombi(captured, burned, combiRandom, patch);
            text << bliss::Rom::encode(bank, burned, captured) << '\n';
            prints.push_back(result.print);
            used.push_back(name);
            ++burned;
        };
        for (const auto* seed : rule.seeds)
        {
            if (!loadSeed(patch, seed))
            {
                std::cerr << "missing seed " << seed << '\n';
                return 1;
            }
            const int era = pickEra(rule, random);
            patch.set("era", static_cast<float>(era));
            const auto result = render(patch, bank);
            keep(seed, era, result);
        }
        int attempts = 0;
        while (burned < bliss::romPatches && attempts < 4000)
        {
            ++attempts;
            const auto* seed = rule.seeds[static_cast<std::size_t>(random() % rule.seeds.size())];
            loadSeed(patch, seed);
            const bool handEngine = patch.get("engine") > .5f;
            const float strength = .6f + .9f * unit(random);
            const int moves = 5 + static_cast<int>(random() % 7);
            for (int m = 0; m < moves; ++m)
            {
                const auto& [id, range] = movable[random() % movable.size()];
                setNormalised(patch, id, normalised(patch, id) + (2.0f * unit(random) - 1.0f) * range * strength);
            }
            if (unit(random) < .3f && patch.get("rack") > .5f)
                patch.set("pair", static_cast<float>(random() % 8));
            if (unit(random) < .2f)
            {
                constexpr std::array<int, 11> cores {1, 2, 2, 3, 6, 6, 7, 8, 9, 10, 2};
                patch.set("core", static_cast<float>(cores[random() % cores.size()]));
            }
            if (unit(random) < .15f)
                patch.set("fx", static_cast<float>(random() % 3));
            if (unit(random) < .12f && bank != 7)
            {
                constexpr std::array<float, 5> intervals {-12, 7, 12, 5, 19};
                patch.set("tune", intervals[random() % intervals.size()]);
            }
            std::discrete_distribution<int> engineDraw(engineOdds[static_cast<std::size_t>(bank)].begin(),
                                                       engineOdds[static_cast<std::size_t>(bank)].end());
            // A hand-made engine seed keeps its engine and only nudges its knobs.
            const int engine = handEngine ? static_cast<int>(patch.get("engine")) : engineDraw(random);
            patch.set("engine", static_cast<float>(engine));
            for (int knob = 1; knob <= 4; ++knob)
            {
                const auto id = "engine" + juce::String(knob);
                patch.set(id, handEngine ? juce::jlimit(0.0f, 1.0f, patch.get(id) + .3f * (unit(random) - .5f)) : unit(random));
            }
            if (engine != 0)
            {
                // Ring and noise were tuned for the DCO pair; on the engines they only add grit.
                patch.set("ringMix", std::min(patch.get("ringMix"), .12f));
                patch.set("noiseMix", std::min(patch.get("noiseMix"), .05f));
            }
            if (!handEngine && (engine == static_cast<int>(bliss::EngineType::tine) || engine == static_cast<int>(bliss::EngineType::reed)))
            {
                // Electric pianos want an open filter and their own decay.
                patch.set("engine3", .3f + .6f * unit(random));
                patch.set("cutoff", 1800.0f + 4200.0f * unit(random));
                patch.set("end", std::max(patch.get("end"), patch.get("cutoff") * 1.5f));
                patch.set("res", std::min(patch.get("res"), .3f));
                patch.set("core", static_cast<float>(bliss::FilterCore::low12));
                patch.set("filterMix", 1.0f);
                patch.set("ampSustain", .85f + .15f * unit(random));
            }
            if (engine == static_cast<int>(bliss::EngineType::super))
                patch.set("engine1", .2f + .6f * unit(random));
            const auto& odds = rackOdds[static_cast<std::size_t>(bank)];
            if (unit(random) < odds[0]) patch.set("fxDrive", .1f + .4f * unit(random));
            if (unit(random) < odds[1]) patch.set("fxEnsemble", .25f + .6f * unit(random));
            if (unit(random) < odds[2])
            {
                patch.set("fxDelay", .1f + .25f * unit(random));
                patch.set("fxDelayTime", static_cast<float>(random() % 6));
                patch.set("fxFeedback", .2f + .4f * unit(random));
            }
            if (unit(random) < odds[3])
            {
                patch.set("fxReverb", .1f + .35f * unit(random));
                patch.set("fxSize", .3f + .6f * unit(random));
            }
            constrain(patch, rule);
            const int era = pickEra(rule, random);
            patch.set("era", static_cast<float>(era));
            const auto result = render(patch, bank);
            if (!result.finite) { ++broken; continue; }
            if (result.peak >= .98f) { ++clipped; continue; }
            if (result.rms < .01f) { ++silent; continue; }
            float nearest = 1.0e9f;
            for (const auto& print : prints)
                nearest = std::min(nearest, distance(print, result.print));
            if (nearest < 1.6f) { ++similar; continue; }
            juce::String name;
            for (int tries = 0; tries < 40 && (name.isEmpty() || std::find(used.begin(), used.end(), name) != used.end()); ++tries)
                name = juce::String(rule.first[random() % rule.first.size()]) + " " + rule.second[random() % rule.second.size()];
            if (std::find(used.begin(), used.end(), name) != used.end())
                name << " " << burned;
            keep(name, era, result);
        }
        std::cout << bliss::romBankNames[static_cast<std::size_t>(bank)] << ": " << burned << " burned, "
                  << clipped << " clipped, " << silent << " silent, " << similar << " too similar, " << broken << " broken\n";
    }
    const auto data = bliss::Rom::textToCompressed(text);
    juce::File target(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]));
    if (!target.replaceWithData(data.getData(), data.getSize()))
    {
        std::cerr << "could not write " << target.getFullPathName() << '\n';
        return 1;
    }
    std::cout << "wrote " << target.getFullPathName() << " (" << data.getSize() << " bytes)\n";
    return 0;
}

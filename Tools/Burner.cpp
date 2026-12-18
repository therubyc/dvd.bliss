// Patch Burner: fills the factory rom (banks 0-8, 100 patches each) from the hand-made seed presets.
// For every bank it keeps the seeds, then mutates them inside the bank's rules, renders each candidate,
// and rejects patches that clip, stay silent or sound too close to one already burned.
// Usage: bliss_burner <path to Resources/rom.dat>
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

// Banks 0-8. The user bank (9) stays empty.
const std::array<BankRule, 9> rules {{
    {{"Club Organ", "2-Step Organ", "Orchid Key", "Touch Alloy", "Little Thunder", "Factory Reed"},
     {.5f, .5f, 0}, 0, .03f, 0, 1.2f, 14000,
     {"Felt", "Ivory", "Velvet", "Club", "Suitcase", "Ballroom", "Basement", "Soft", "Late", "Dusty"},
     {"Keys", "Tines", "Organ", "Reed", "Piano", "Board", "Bars", "Touch", "Hammer", "Room"}},
    {{"Vocal Glass", "Vowel Transmission", "Glass Blanket", "Tape Ice", "Skyglass", "Orbit Scan", "FM Window", "Comb Cartography"},
     {0, .7f, .3f}, 0, 3, 0, 5, 14000,
     {"Rom", "Card", "Wave", "Vector", "Digital", "Sample", "Chip", "Memory", "Index", "Data"},
     {"Glass", "Choir", "Voice", "Window", "Scan", "Mirror", "Prism", "Address", "Bloom", "Ice"}},
    {{"Afterimage", "Wide Relay", "Dust Choir", "Station Air", "Three Satellites", "Noise Chapel", "Radio Hand",
      "Paper Bloom", "Chrome Breathing", "Canopy Relay", "Afterglow", "Far Receiver"},
     {.7f, .3f, 0}, .15f, 3, .6f, 5, 14000,
     {"Slow", "Wide", "Far", "Night", "Warm", "Dust", "Paper", "Long", "Quiet", "Deep"},
     {"Pad", "Air", "Choir", "Haze", "Field", "Blanket", "Bloom", "Drift", "Horizon", "Weather"}},
    {{"Late Rack", "Four Lights", "Last Tram", "Underpass 11"},
     {1 / 3.f, 1 / 3.f, 1 / 3.f}, 0, 3, 0, 5, 14000,
     {"Stack", "Split", "Layer", "Double", "Rack", "Combi", "Twin", "Dual", "Grand", "Wide"},
     {"Lights", "Tram", "Rack", "Stack", "Station", "Hall", "Lane", "Union", "Tower", "Bridge"}},
    {{"Soft Relay", "Satin Octaves", "Night Ribbon"},
     {.5f, .5f, 0}, .08f, 3, .4f, 5, 14000,
     {"Satin", "Silk", "Night", "Soft", "Velvet", "Silver", "Low", "High", "Warm", "Distant"},
     {"Strings", "Ensemble", "Ribbon", "Octaves", "Section", "Bows", "Orchestra", "Lines", "Sheet", "Choir"}},
    {{"Metro Glass", "Reverse Address", "Spool Ratchet", "Long Division", "Prism Steps", "Glass Meridian",
      "Prism Relay", "Ratchet Glass"},
     {0, .2f, .8f}, 0, 3, 0, 5, 14000,
     {"Laser", "Prism", "Metro", "Hyper", "Euphoric", "Gate", "Ratchet", "Neon", "Pulse", "Star"},
     {"Steps", "Gate", "Arp", "Lead", "Glass", "Meridian", "Runner", "Sequence", "Signal", "Rise"}},
    {{"Ring Glass Mallet", "Silver Teeth", "Phase Clamp", "Recoil Relay", "Teeth in Orbit"},
     {0, .5f, .5f}, 0, .02f, 0, 5, 14000,
     {"Silver", "Glass", "Crystal", "Ring", "Orbit", "Bright", "Tiny", "Cold", "Clear", "Frozen"},
     {"Bell", "Mallet", "Teeth", "Chime", "Kalimba", "Glass", "Marimba", "Spark", "Drop", "Bowl"}},
    {{"Low Pressure", "Valve Jack", "Sidechain-less", "Torque Lane", "Signal Through Wall", "Reverse Polarity"},
     {.8f, .2f, 0}, 0, 3, 0, 5, 3200,
     {"Low", "Sub", "Torque", "Valve", "Rubber", "Heavy", "Under", "Round", "Dark", "Pressure"},
     {"Bass", "Pressure", "Line", "Jack", "Floor", "Wall", "Engine", "Pulse", "Weight", "Root"}},
    {{"Basement Stab", "Pocket Stab", "Dub Shutter", "Hollow Strike", "Dry Floor", "Basement Answer",
      "Concrete Pulse", "Low Brass", "Copper Swell", "Chrome Lead", "Dry Poly Brass", "Velvet Phase"},
     {.4f, .35f, .25f}, 0, .02f, 0, .5f, 14000,
     {"Pocket", "Dub", "Basement", "Concrete", "Copper", "Chrome", "Dry", "Hollow", "Short", "Garage"},
     {"Stab", "Hit", "Brass", "Strike", "Shutter", "Answer", "Chord", "Punch", "Shot", "Pulse"}},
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

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: bliss_burner <rom.dat>\n";
        return 1;
    }
    juce::ScopedJuceInitialiser_GUI juce;
    const auto names = BlissProcessor::presetNames();
    std::mt19937 random(0x0b1155u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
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
            text << bliss::Rom::encode(bank, burned, captured) << '\n';
            prints.push_back(result.print);
            used.push_back(name);
            ++burned;
        };
        for (const auto* seed : rule.seeds)
        {
            const int index = names.indexOf(seed);
            if (index < 0)
            {
                std::cerr << "missing seed " << seed << '\n';
                return 1;
            }
            patch.resetToDefaults();
            patch.loadPreset(index);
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
            patch.resetToDefaults();
            patch.loadPreset(names.indexOf(seed));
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

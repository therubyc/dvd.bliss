#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bliss
{
// Voice engines that replace the DCO pair before mixer, filter and amp.
// VA keeps the classic DCO pair (and Rack 24). Each other engine has four knobs, 0..1:
//   SUPER  DETUNE  MIX     SUB      SPREAD    seven detuned saws, a sub square, stereo spread
//   WAVE   POS     ENV     BITS     SCAN      eight rom waves, decaying position sweep, bit depth, LFO scan
//   TINE   BARK    BELL    DECAY    PICKUP    electric piano: FM bark, tine bell, natural decay, pickup asymmetry
//   REED   GROWL   BRIGHT  DECAY    BUZZ      reed piano: velocity growl, second harmonic, decay, hard reed buzz
enum class EngineType { va = 0, super = 1, wave = 2, tine = 3, reed = 4 };
constexpr std::array<const char*, 5> engineNames {"VA", "SUPER", "WAVE", "TINE", "REED"};
constexpr std::array<std::array<const char*, 4>, 5> engineKnobNames {{
    {"PULSE", "B MIX", "B SEMI", "B CENT"},
    {"DETUNE", "MIX", "SUB", "SPREAD"},
    {"POS", "ENV", "BITS", "SCAN"},
    {"BARK", "BELL", "DECAY", "PICKUP"},
    {"GROWL", "BRIGHT", "DECAY", "BUZZ"}
}};

struct EngineVoice
{
    std::array<float, 7> saws {};
    float sub = 0.0f, bell = 0.0f, natural = 1.0f, bark = 1.0f, scan = 0.0f, pan = 0.0f, side = 1.0f;
};

class WaveRom
{
public:
    static constexpr int tables = 8, size = 1024, levels = 4;

    static const WaveRom& get()
    {
        static const WaveRom rom;
        return rom;
    }

    // position 0..1 morphs across the eight waves; increment picks the band-limited level.
    float read(float phase, float increment, float position) const
    {
        const int level = increment < .004f ? 0 : increment < .012f ? 1 : increment < .04f ? 2 : 3;
        const float scaled = std::clamp(position, 0.0f, 1.0f) * static_cast<float>(tables - 1);
        const int first = std::min(static_cast<int>(scaled), tables - 2);
        const float blend = scaled - static_cast<float>(first);
        const float index = phase * static_cast<float>(size);
        const int i0 = static_cast<int>(index) & (size - 1), i1 = (i0 + 1) & (size - 1);
        const float t = index - std::floor(index);
        const auto sample = [&](int table)
        {
            const auto& w = data[static_cast<std::size_t>(level)][static_cast<std::size_t>(table)];
            return w[static_cast<std::size_t>(i0)] + t * (w[static_cast<std::size_t>(i1)] - w[static_cast<std::size_t>(i0)]);
        };
        return sample(first) + blend * (sample(first + 1) - sample(first));
    }

private:
    WaveRom()
    {
        constexpr std::array<int, levels> harmonics {48, 20, 7, 2};
        for (int level = 0; level < levels; ++level)
            for (int table = 0; table < tables; ++table)
            {
                auto& wave = data[static_cast<std::size_t>(level)][static_cast<std::size_t>(table)];
                wave.fill(0.0f);
                float peak = 0.0f;
                for (int h = 1; h <= harmonics[static_cast<std::size_t>(level)]; ++h)
                {
                    const float amplitude = partial(table, h);
                    if (amplitude == 0.0f)
                        continue;
                    for (int i = 0; i < size; ++i)
                        wave[static_cast<std::size_t>(i)] += amplitude * std::sin(6.28318530718f * static_cast<float>(h * i) / size);
                }
                for (float x : wave)
                    peak = std::max(peak, std::abs(x));
                for (auto& x : wave)
                    x /= std::max(peak, 1.0e-6f);
            }
    }

    // Eight 90s rom waves, from soft to hard: sine, organ, wood, vowel A, vowel O, glass, saw, digital.
    static float partial(int table, int h)
    {
        const float n = static_cast<float>(h);
        switch (table)
        {
            case 0: return h == 1 ? 1.0f : 0.0f;
            case 1: return h == 1 ? 1.0f : h == 2 ? .7f : h == 3 ? .45f : h == 4 ? .35f : h == 6 ? .2f : h == 8 ? .25f : 0.0f;
            case 2: return h % 2 == 1 ? 1.0f / (n * n) * (h == 3 ? 3.0f : 1.0f) : 0.0f;
            case 3: return formant(n * 130.0f, 750.0f, 1200.0f, 2500.0f) / n;
            case 4: return formant(n * 130.0f, 450.0f, 800.0f, 2600.0f) / n;
            case 5: return (h == 1 || h == 4 || h == 9 || h == 11 || h == 17) ? 1.0f / std::sqrt(n) : 0.0f;
            case 6: return 1.0f / n;
            default:
            {
                // Fixed pseudo random spectrum: the "digital" wave of a cheap rom board.
                std::uint32_t x = 0x9e3779b9u * static_cast<std::uint32_t>(h);
                x ^= x >> 15;
                x *= 0x2c1b3c6du;
                x ^= x >> 12;
                return (static_cast<float>(x & 0xffff) / 65535.0f) / std::sqrt(n);
            }
        }
    }

    static float formant(float hz, float f1, float f2, float f3)
    {
        const auto peak = [hz](float centre, float width) { return std::exp(-std::pow((hz - centre) / width, 2.0f)); };
        return .15f + peak(f1, 160.0f) + .7f * peak(f2, 220.0f) + .35f * peak(f3, 300.0f);
    }

    std::array<std::array<std::array<float, size>, tables>, levels> data {};
};

inline void startEngine(EngineVoice& e, std::uint32_t seed)
{
    e = {};
    for (auto& phase : e.saws)
    {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        phase = static_cast<float>(seed >> 8) / 16777216.0f;
    }
    e.side = (seed & 1u) != 0u ? 1.0f : -1.0f;
}

struct EngineInput
{
    EngineType type;
    std::array<float, 4> knobs;
    float phase, increment, velocity, note, lfo, sampleRate;
};

namespace engine_detail
{
inline float wrapPhase(float x) { return x - std::floor(x); }
inline float blep(float phase, float change)
{
    if (phase < change)
    {
        const float t = phase / change;
        return t + t - t * t - 1.0f;
    }
    if (phase > 1.0f - change)
    {
        const float t = (phase - 1.0f) / change;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
inline float sawWave(float phase, float change) { return 2.0f * phase - 1.0f - blep(phase, change); }
inline float squareWave(float phase, float change)
{
    return (phase < .5f ? 1.0f : -1.0f) + blep(phase, change) - blep(wrapPhase(phase + .5f), change);
}
}

// Returns the raw engine signal (about +-1). e.pan carries the engine's own stereo offset.
inline float renderEngine(EngineVoice& e, const EngineInput& in)
{
    using namespace engine_detail;
    const auto& k = in.knobs;
    const float tau = 6.28318530718f;
    switch (in.type)
    {
        case EngineType::super:
        {
            constexpr std::array<float, 7> offsets {-1.0f, -.62f, -.28f, 0.0f, .26f, .6f, .97f};
            const float detune = .0012f + .055f * k[0] * k[0];
            float sides = 0.0f, centre = 0.0f;
            for (std::size_t i = 0; i < e.saws.size(); ++i)
            {
                const float step = std::min(in.increment * (1.0f + offsets[i] * detune), .45f);
                e.saws[i] = wrapPhase(e.saws[i] + step);
                (i == 3 ? centre : sides) += sawWave(e.saws[i], step);
            }
            const float sideLevel = .15f + .85f * k[1];
            e.sub = wrapPhase(e.sub + in.increment * .5f);
            const float sub = squareWave(e.sub, in.increment * .5f) * .8f * k[2];
            e.pan = e.side * .55f * k[3];
            return (centre * (1.0f - .45f * k[1]) + sides * sideLevel * .42f + sub) * .62f;
        }
        case EngineType::wave:
        {
            e.natural *= 1.0f - 1.0f / (in.sampleRate * (.08f + 1.6f * (1.0f - k[1] * .5f)));
            e.scan = wrapPhase(e.scan + (.07f + .9f * k[3]) / in.sampleRate);
            const float position = k[0] + k[1] * .75f * e.natural + .25f * k[3] * std::sin(tau * e.scan);
            const float folded = wrapPhase(std::max(position, 0.0f) * .5f) * 2.0f;
            float x = WaveRom::get().read(in.phase, in.increment, folded > 1.0f ? 2.0f - folded : folded);
            if (k[2] > .02f)
            {
                const float steps = std::exp2(10.0f - 7.0f * k[2]);
                x = std::round(x * steps) / steps;
            }
            return x * .9f;
        }
        case EngineType::tine:
        {
            // Higher notes ring shorter, like real tines.
            const float keyScale = std::exp2(-(in.note - 60.0f) / 30.0f);
            const float decaySeconds = (.6f + 7.0f * k[2]) * keyScale;
            e.natural *= 1.0f - 1.0f / (in.sampleRate * decaySeconds);
            e.bark *= 1.0f - 1.0f / (in.sampleRate * (.035f + .25f * k[2]) * keyScale);
            const float index = (.25f + 3.2f * k[0]) * (.35f + .9f * in.velocity) * (.25f + .75f * e.bark);
            const float body = std::sin(tau * in.phase + index * std::sin(tau * in.phase));
            const float bellStep = in.increment * 14.0f;
            float bell = 0.0f;
            if (bellStep < .45f)
            {
                e.bell = wrapPhase(e.bell + bellStep);
                bell = std::sin(tau * e.bell) * k[1] * .55f * e.bark * in.velocity;
            }
            const float raw = (body + bell) * (.35f + .65f * e.natural);
            // Pickup: off-centre tine gives even harmonics and a little bite.
            const float asym = raw + k[3] * .8f * raw * raw - k[3] * .3f;
            return asym / (1.0f + .25f * std::abs(asym));
        }
        case EngineType::reed:
        {
            const float keyScale = std::exp2(-(in.note - 60.0f) / 34.0f);
            e.natural *= 1.0f - 1.0f / (in.sampleRate * (.5f + 5.0f * k[2]) * keyScale);
            e.bark *= 1.0f - 1.0f / (in.sampleRate * .18f);
            const float base = std::sin(tau * in.phase) + k[1] * .45f * std::sin(2.0f * tau * in.phase);
            const float growl = 1.0f + (k[0] * 7.0f * in.velocity * in.velocity) * (.4f + .6f * e.bark);
            float reed = std::tanh(base * growl) / std::tanh(growl);
            if (k[3] > 0.0f)
            {
                const float buzz = std::clamp(base * (1.0f + 9.0f * k[3]) + .3f * k[3], -1.0f, .7f);
                reed += (buzz - reed) * k[3] * .6f;
            }
            return reed * (.3f + .7f * e.natural);
        }
        default:
            return 0.0f;
    }
}
}

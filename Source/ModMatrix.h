#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace bliss
{
enum class ModSource { off, lfo1, lfo2, env3, velocity, key, wheel, pressure, tracking, amp, contour, end };
enum class ModTarget { off, cutoff, resonance, pitch, pitchB, pulse, balance, ring, noise, pan, level, combPitch, feedback, waveScan, end };
enum class LfoWave { sine, triangle, square, saw, hold };
enum class TrackingInput { key, velocity, wheel, pressure, lfo1, lfo2 };

inline constexpr int modRoutes = 10;
inline constexpr int trackingPoints = 5;
inline constexpr std::array<const char*, 11> modSources {
    "Off", "LFO 1", "LFO 2", "Env 3", "Velocity", "Key", "Mod wheel", "Pressure", "Tracking", "Amp env", "Filter env"
};
inline constexpr std::array<const char*, 14> modTargets {
    "Off", "Cutoff", "Resonance", "Pitch A+B", "Pitch B", "Pulse width", "DCO mix", "Ring", "Noise",
    "Pan", "Level", "Comb pitch", "Feedback", "Harmonic scan"
};
inline constexpr std::array<const char*, 5> lfoWaves {"Sine", "Triangle", "Square", "Saw", "Sample & Hold"};
inline constexpr std::array<const char*, 6> trackingInputs {"Key", "Velocity", "Mod wheel", "Pressure", "LFO 1", "LFO 2"};

struct ModRoute
{
    ModSource source = ModSource::off;
    ModTarget target = ModTarget::off;
    float depth = 0.0f;

    bool active() const noexcept { return source != ModSource::off && target != ModTarget::off && depth != 0.0f; }
};

struct LfoSettings
{
    float rate = 0.4f;
    LfoWave wave = LfoWave::sine;
};

struct ModSettings
{
    std::array<ModRoute, modRoutes> routes {};
    std::array<LfoSettings, 2> lfos {{{0.43f, LfoWave::sine}, {.17f, LfoWave::triangle}}};
    float attack = .12f, decay = .48f, sustain = .45f, release = .40f;
    TrackingInput trackingInput = TrackingInput::key;
    std::array<float, trackingPoints> tracking {-1.0f, -.5f, 0.0f, .5f, 1.0f};
    bool enabled = false;
    bool active = false;
};

struct ModLfo
{
    float phase = 0.0f, held = 0.0f;
    unsigned random = 1;
    bool initial = true;

    float next(const LfoSettings& settings, float elapsed) noexcept
    {
        phase += settings.rate * elapsed;
        if (phase >= 1.0f || initial)
        {
            phase -= std::floor(phase);
            random = 1664525u * random + 1013904223u;
            held = static_cast<float>(random >> 8) * (2.0f / 16777215.0f) - 1.0f;
            initial = false;
        }
        switch (settings.wave)
        {
            case LfoWave::triangle: return 1.0f - 4.0f * std::abs(phase - .5f);
            case LfoWave::square: return phase < .5f ? 1.0f : -1.0f;
            case LfoWave::saw: return 2.0f * phase - 1.0f;
            case LfoWave::hold: return held;
            default: return std::sin(6.28318530718f * phase);
        }
    }
};

inline float trackingValue(const std::array<float, trackingPoints>& points, float input) noexcept
{
    const float position = std::clamp(input, 0.0f, 1.0f) * static_cast<float>(points.size() - 1);
    const auto index = static_cast<std::size_t>(position);
    if (index >= points.size() - 1)
        return points.back();
    return points[index] + (position - static_cast<float>(index)) * (points[index + 1] - points[index]);
}

using ModValues = std::array<float, static_cast<std::size_t>(ModTarget::end)>;

struct VoiceMod
{
    std::array<ModLfo, 2> lfos;
    ModValues value {}, target {};
    std::array<float, modRoutes> routeSignals {};
    float envelope = 0.0f, releaseLevel = 0.0f;
    bool reachedPeak = false;

    void advance(const ModSettings& settings, bool gate, float elapsed,
                 float velocity, int note, float wheel, float pressure, float amp, float contour) noexcept
    {
        if (!gate)
            envelope = std::max(0.0f, envelope - releaseLevel * elapsed / settings.release);
        else if (!reachedPeak)
        {
            envelope = std::min(1.0f, envelope + elapsed / settings.attack);
            reachedPeak = envelope >= 1.0f;
        }
        else
        {
            const float distance = settings.sustain - envelope;
            const float step = elapsed * std::max(.08f, 1.0f - settings.sustain) / settings.decay;
            envelope += std::clamp(distance, -step, step);
        }
        if (gate)
            releaseLevel = envelope;
        const float lfo1 = lfos[0].next(settings.lfos[0], elapsed);
        const float lfo2 = lfos[1].next(settings.lfos[1], elapsed);
        const float key = std::clamp((static_cast<float>(note) - 24.0f) / 72.0f, 0.0f, 1.0f);
        const std::array<float, 6> trackInputs {key, velocity, wheel, pressure, lfo1 * .5f + .5f, lfo2 * .5f + .5f};
        const std::array<float, static_cast<std::size_t>(ModSource::end)> sources {
            0.0f, lfo1, lfo2, envelope, velocity, 2.0f * key - 1.0f, wheel, pressure,
            trackingValue(settings.tracking, trackInputs[static_cast<std::size_t>(settings.trackingInput)]), amp, contour
        };
        target.fill(0.0f);
        for (std::size_t i = 0; i < settings.routes.size(); ++i)
        {
            const auto& route = settings.routes[i];
            const float signal = route.active() ? sources[static_cast<std::size_t>(route.source)] * route.depth : 0.0f;
            routeSignals[i] = signal;
            target[static_cast<std::size_t>(route.target)] += signal;
        }
        for (auto& level : target)
            level = std::clamp(level, -1.0f, 1.0f);
    }

    void smooth(float coefficient) noexcept
    {
        for (std::size_t i = 1; i < value.size(); ++i)
            value[i] += (target[i] - value[i]) * coefficient;
    }

    float at(ModTarget destination) const noexcept { return value[static_cast<std::size_t>(destination)]; }
};
}

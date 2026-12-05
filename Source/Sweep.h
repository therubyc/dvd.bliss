#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace bliss
{
constexpr int sweepPoints = 32;
using SweepCurve = std::array<float, sweepPoints>;
enum class SweepShape { smooth, linear, steps, reverse, pingPong, bounce };
enum class SweepClock { noteMs, noteBeats, slot, round, hostGrid, freeHz, chordB };
enum class FilterCore { legacy, low12, low24, band, high, notch, morph, combPlus, combMinus, phase, dual };

inline float evaluateSweep(const SweepCurve& points, float phase, SweepShape shape)
{
    phase = std::clamp(phase, 0.0f, 1.0f);
    if (shape == SweepShape::reverse)
        phase = 1.0f - phase;
    if (shape == SweepShape::pingPong)
        phase = 1.0f - std::abs(2.0f * phase - 1.0f);
    if (shape == SweepShape::bounce)
        phase = std::abs(std::sin(phase * 9.42477796f)) * (1.0f - 0.68f * phase);
    const float point = phase * static_cast<float>(sweepPoints - 1);
    const auto index = static_cast<std::size_t>(point);
    if (index >= points.size() - 1 || shape == SweepShape::steps)
        return points[index];
    float t = point - static_cast<float>(index);
    if (shape != SweepShape::linear)
        t *= t * (3.0f - 2.0f * t);
    return points[index] + t * (points[index + 1] - points[index]);
}

inline SweepCurve makeSweep(int index)
{
    if (index >= 8)
    {
        constexpr std::array<float, 16> accents {.88f,.21f,.56f,.26f,.77f,.30f,.21f,.58f,
                                                .89f,.16f,.63f,.24f,.71f,.40f,.21f,.47f};
        SweepCurve curve {};
        for (std::size_t i = 0; i < curve.size(); ++i)
        {
            constexpr float pi = 3.14159265f;
            const float x = static_cast<float>(i) / static_cast<float>(curve.size() - 1);
            const float bump = (x - .27f) / .06f;
            const float swell = std::sin(pi * x);
            const std::array<float, 4> shape {
                .14f + .38f * (1.0f - std::cos(pi * x)),
                accents[i / 2],
                .22f + .61f * swell * swell + .09f * std::sin(6.0f * pi * x),
                .17f + .77f * std::exp(-12.0f * x) + .24f * std::exp(-bump * bump)
            };
            curve[i] = std::clamp(shape[static_cast<std::size_t>(std::min(index - 8, 3))], 0.0f, 1.0f);
        }
        return curve;
    }
    constexpr std::array<std::array<float, 8>, 8> motifs {{
        {.98f,.54f,.24f,.11f,.05f,.03f,.02f,.02f},
        {.11f,.90f,.44f,.13f,.64f,.30f,.09f,.04f},
        {.96f,.71f,.40f,.25f,.19f,.17f,.12f,.09f},
        {.08f,.23f,.69f,.99f,.64f,.36f,.42f,.16f},
        {.85f,.27f,.64f,.22f,.80f,.17f,.41f,.08f},
        {.10f,.18f,.39f,.65f,.91f,.86f,.42f,.10f},
        {.78f,.21f,.54f,.12f,.42f,.18f,.26f,.08f},
        {.21f,.45f,.85f,.32f,.11f,.69f,.34f,.13f}
    }};
    const auto& motif = motifs[static_cast<std::size_t>(std::clamp(index, 0, 7))];
    SweepCurve out {};
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const float u = static_cast<float>(i) * 7.0f / static_cast<float>(out.size() - 1);
        const auto j = static_cast<std::size_t>(u);
        out[i] = j == 7 ? motif[j] : motif[j] + (u - static_cast<float>(j)) * (motif[j + 1] - motif[j]);
    }
    return out;
}
struct SweepLane
{
    SweepCurve points {};
    SweepShape shape {};
    SweepClock clock {};
    double duration = .175, division = 1.0, freeRate = .67;
};

struct SweepTime
{
    double noteSeconds, noteBeats, step, round, beat, barStart, barBeats, sampleRate;
    double bChordBeats = 1.0e6;
};

inline float sweepPhase(const SweepLane& lane, const SweepTime& time, double& oscillator)
{
    double phase = 0.0;
    switch (lane.clock)
    {
        case SweepClock::noteMs: phase = time.noteSeconds / lane.duration; break;
        case SweepClock::noteBeats: phase = time.noteBeats / lane.division; break;
        case SweepClock::slot: phase = time.step; break;
        case SweepClock::round: phase = time.round; break;
        case SweepClock::hostGrid:
        {
            const double period = lane.division >= 4.0 ? lane.division * time.barBeats * .25 : lane.division;
            const double origin = period <= time.barBeats ? time.barStart : 0.0;
            phase = (time.beat - origin) / period;
            phase -= std::floor(phase);
            break;
        }
        case SweepClock::chordB: phase = time.bChordBeats / lane.division; break;
        case SweepClock::freeHz:
            oscillator += lane.freeRate / time.sampleRate;
            oscillator -= std::floor(oscillator);
            phase = oscillator;
            break;
    }
    return static_cast<float>(std::clamp(phase, 0.0, 1.0));
}

inline constexpr std::array<double, 9> sweepDivisions {0.25, 1.0/3.0, 0.5, 0.75, 1.0, 2.0, 4.0, 8.0, 16.0};
}

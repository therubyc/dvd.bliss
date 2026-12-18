#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace bliss
{
// The FX rack after the voice section, in fixed order like a 90s multi-effect:
// DRIVE (tape warmth) -> ENSEMBLE (three-phase string chorus) -> DELAY (tempo ping-pong) -> REVERB (8-line hall).
// Every amount at 0 bypasses its unit, so old patches sound exactly as before.
struct FxSettings
{
    float drive = 0.0f, ensemble = 0.0f, delayMix = 0.0f, delayFeedback = .35f, reverbMix = 0.0f, reverbSize = .55f;
    double delayBeats = .75, bpm = 124.0;
};
constexpr std::array<double, 6> fxDelayBeats {.25, .5, .75, 1.0, 1.5, 2.0};

class FxRack
{
public:
    void prepare(double sampleRate)
    {
        rate = static_cast<float>(sampleRate);
        ensembleLine.assign(static_cast<std::size_t>(rate * .05f) + 4, {});
        echo.assign(static_cast<std::size_t>(rate * 4.2f) + 4, {});
        constexpr std::array<float, 8> lengths {.0297f, .0371f, .0411f, .0437f, .0533f, .0599f, .0671f, .0743f};
        for (std::size_t i = 0; i < hall.size(); ++i)
        {
            hall[i].assign(static_cast<std::size_t>(rate * lengths[i] * 1.6f) + 4, 0.0f);
            hallLength[i] = lengths[i];
        }
        reset();
    }

    void reset()
    {
        for (auto& frame : ensembleLine) frame = {};
        for (auto& frame : echo) frame = {};
        for (auto& line : hall) std::fill(line.begin(), line.end(), 0.0f);
        ensembleHead = echoHead = 0;
        hallHeads.fill(0);
        phases = {0.0f, .333f, .667f};
        slowPhase = 0.0f;
        echoTone = {};
        hallDamp.fill(0.0f);
        smoothedTime = 0.0f;
        driveTone = {};
    }

    std::array<float, 2> process(std::array<float, 2> x, const FxSettings& s)
    {
        if (s.drive > 0.0f)
        {
            const float gain = 1.0f + 5.0f * s.drive;
            for (std::size_t c = 0; c < 2; ++c)
            {
                const float y = std::tanh(x[c] * gain + .08f * s.drive) - std::tanh(.08f * s.drive);
                driveTone[c] += .45f * (y - driveTone[c]);
                x[c] = (driveTone[c] / std::sqrt(gain)) * 1.25f;
            }
        }
        if (s.ensemble > 0.0f)
        {
            ensembleLine[ensembleHead] = x;
            slowPhase = wrap(slowPhase + .63f / rate);
            std::array<float, 2> wet {};
            for (std::size_t v = 0; v < phases.size(); ++v)
            {
                phases[v] = wrap(phases[v] + 6.1f / rate);
                const float fast = std::sin(6.2831853f * phases[v]);
                const float slow = std::sin(6.2831853f * (slowPhase + .333f * static_cast<float>(v)));
                const float seconds = .0105f + .0012f * fast + .0034f * slow;
                const float tapped = read(ensembleLine, ensembleHead, seconds * rate, v % 2);
                wet[0] += tapped * (v == 0 ? .5f : v == 1 ? .15f : .35f);
                wet[1] += tapped * (v == 0 ? .15f : v == 1 ? .5f : .35f);
            }
            ensembleHead = (ensembleHead + 1) % ensembleLine.size();
            for (std::size_t c = 0; c < 2; ++c)
                x[c] = x[c] * (1.0f - .5f * s.ensemble) + wet[c] * 1.1f * s.ensemble;
        }
        if (s.delayMix > 0.0f)
        {
            const float target = std::clamp(static_cast<float>(s.delayBeats * 60.0 / std::max(40.0, s.bpm)), .02f, 4.0f) * rate;
            smoothedTime = smoothedTime <= 0.0f ? target : smoothedTime + .0005f * (target - smoothedTime);
            const float left = read(echo, echoHead, smoothedTime, 0), right = read(echo, echoHead, smoothedTime, 1);
            const float feedback = std::clamp(s.delayFeedback, 0.0f, .9f);
            echoTone[0] += .32f * (right - echoTone[0]);
            echoTone[1] += .32f * (left - echoTone[1]);
            // Ping-pong: the mono input enters on the left, each repeat crosses sides.
            echo[echoHead] = {.5f * (x[0] + x[1]) + feedback * echoTone[0], feedback * echoTone[1]};
            echoHead = (echoHead + 1) % echo.size();
            x[0] += .75f * s.delayMix * left;
            x[1] += .75f * s.delayMix * right;
        }
        if (s.reverbMix > 0.0f)
        {
            const float decay = .62f + .33f * s.reverbSize;
            const float damping = .25f + .35f * (1.0f - s.reverbSize);
            std::array<float, 8> outs {};
            for (std::size_t i = 0; i < hall.size(); ++i)
            {
                const auto& line = hall[i];
                const float delaySamples = hallLength[i] * (.6f + s.reverbSize) * rate;
                const float position = static_cast<float>(hallHeads[i]) - delaySamples + static_cast<float>(line.size());
                const std::size_t a = static_cast<std::size_t>(position) % line.size();
                outs[i] = line[a];
                hallDamp[i] += (1.0f - damping) * (outs[i] - hallDamp[i]);
            }
            // Householder feedback keeps the eight lines dense and energy preserving.
            float sum = 0.0f;
            for (float v : hallDamp) sum += v;
            sum *= .25f;
            for (std::size_t i = 0; i < hall.size(); ++i)
            {
                const float input = (i % 2 == 0 ? x[0] : x[1]) * .35f;
                hall[i][hallHeads[i]] = input + decay * (hallDamp[i] - sum);
                hallHeads[i] = (hallHeads[i] + 1) % hall[i].size();
            }
            const float wetL = (outs[0] - outs[2] + outs[4] - outs[6]) * .5f;
            const float wetR = (outs[1] - outs[3] + outs[5] - outs[7]) * .5f;
            x[0] += .7f * s.reverbMix * wetL;
            x[1] += .7f * s.reverbMix * wetR;
        }
        return x;
    }

private:
    static float wrap(float x) { return x - std::floor(x); }

    static float read(const std::vector<std::array<float, 2>>& line, std::size_t head, float samples, std::size_t channel)
    {
        float position = static_cast<float>(head) - samples;
        while (position < 0.0f)
            position += static_cast<float>(line.size());
        const std::size_t i = static_cast<std::size_t>(position) % line.size(), j = (i + 1) % line.size();
        const float t = position - std::floor(position);
        return line[i][channel] + t * (line[j][channel] - line[i][channel]);
    }

    float rate = 48000.0f, slowPhase = 0.0f, smoothedTime = 0.0f;
    std::vector<std::array<float, 2>> ensembleLine, echo;
    std::size_t ensembleHead = 0, echoHead = 0;
    std::array<std::size_t, 8> hallHeads {};
    std::array<float, 3> phases {};
    std::array<float, 2> echoTone {}, driveTone {};
    std::array<std::vector<float>, 8> hall;
    std::array<float, 8> hallLength {}, hallDamp {};
};
}

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace bliss
{
// The decade a patch is built in. It colours the whole voice section after the engine:
// 82 = analog board (warm saturation, soft top end)
// 91 = hybrid rom board (12 bit, 32 kHz converter with its aliasing)
// 98 = workstation (clean 16 bit, bright and a little wider)
enum class Era { analog82 = 0, hybrid91 = 1, workstation98 = 2 };

class EraStage
{
public:
    void prepare(double sampleRate)
    {
        rate = static_cast<float>(sampleRate);
        holdPhase = 0.0f;
        held = {};
        smooth = {};
        tilt = {};
        dither = 0x1234567u;
        // Same corner for every era so switching never jumps in level.
        warmCoefficient = 1.0f - std::exp(-6.2831853f * 9500.0f / rate);
        converterCoefficient = 1.0f - std::exp(-6.2831853f * 13500.0f / rate);
        tiltCoefficient = 1.0f - std::exp(-6.2831853f * 2400.0f / rate);
    }

    std::array<float, 2> process(std::array<float, 2> in, int era)
    {
        switch (std::clamp(era, 0, 2))
        {
            case 0:
                for (std::size_t c = 0; c < 2; ++c)
                {
                    // Gentle board saturation, then a soft analog top end.
                    const float driven = in[c] / (1.0f + .32f * std::abs(in[c]));
                    smooth[c] += warmCoefficient * (driven - smooth[c]);
                    in[c] = .35f * driven + .65f * smooth[c];
                }
                return in;
            case 1:
            {
                // 32 kHz sample and hold keeps the aliasing of an early rom converter.
                holdPhase += 32000.0f / rate;
                if (holdPhase >= 1.0f)
                {
                    holdPhase -= std::floor(holdPhase);
                    for (std::size_t c = 0; c < 2; ++c)
                    {
                        dither ^= dither << 13;
                        dither ^= dither >> 17;
                        dither ^= dither << 5;
                        const float noise = (static_cast<float>(dither >> 8) / 16777215.0f - .5f) / 2048.0f;
                        held[c] = std::round((in[c] + noise) * 2048.0f) / 2048.0f;
                    }
                }
                for (std::size_t c = 0; c < 2; ++c)
                {
                    smooth[c] += converterCoefficient * (held[c] - smooth[c]);
                    in[c] = smooth[c];
                }
                return in;
            }
            default:
            {
                // Bright, wide workstation output: a small high tilt and 18 % more side signal.
                for (std::size_t c = 0; c < 2; ++c)
                {
                    tilt[c] += tiltCoefficient * (in[c] - tilt[c]);
                    in[c] += .16f * (in[c] - tilt[c]);
                }
                const float mid = .5f * (in[0] + in[1]), side = .5f * (in[0] - in[1]) * 1.18f;
                return {mid + side, mid - side};
            }
        }
    }

private:
    float rate = 48000.0f, holdPhase = 0.0f;
    float warmCoefficient = .5f, converterCoefficient = .5f, tiltCoefficient = .2f;
    std::array<float, 2> held {}, smooth {}, tilt {};
    std::uint32_t dither = 0x1234567u;
};
}

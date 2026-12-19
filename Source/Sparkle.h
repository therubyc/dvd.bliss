#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace bliss
{
class Sparkle
{
public:
    void prepare(float sampleRate)
    {
        rate = sampleRate;
        for (auto& channel : memory)
            channel.assign(static_cast<std::size_t>(std::ceil(rate * .55f)) + 4, 0.0f);
        head = 0;
        phase = {.0f, .29f};
        highPass = {};
        lowPass = {};
        amount = 0.0f;
        span = .075f;
        colour = 0.0f;
        smooth = 1.0f - std::exp(-1.0f / (rate * .022f));
        dc = 1.0f - std::exp(-6.2831853f * 720.0f / rate);
        air = 1.0f - std::exp(-6.2831853f * std::min(7300.0f, rate * .34f) / rate);
    }

    std::array<float, 2> process(const std::array<float, 2>& dry, float mix, float seconds,
                                 bool scatter, float sweep)
    {
        if (memory[0].empty())
            return {};
        const auto size = memory[0].size();
        for (std::size_t c = 0; c < 2; ++c)
            memory[c][head] = dry[c];

        amount += smooth * (mix - amount);
        span += smooth * (seconds - span);
        colour += smooth * ((scatter ? 1.0f : 0.0f) - colour);
        std::array<float, 2> result {};
        if (mix > 0.0f || amount > .00001f)
        {
            for (std::size_t c = 0; c < 2; ++c)
            {
                const float reverse = c == 0 ? -1.0f : 1.0f;
                const float ratio = 2.0f + colour * (-.5f + reverse * (.008f + .022f * sweep));
                const float width = rate * span * (1.0f + reverse * .12f);
                const float base = rate * (.024f + colour * (c == 0 ? .032f : .054f));
                phase[c] += (ratio - 1.0f) / width;
                phase[c] -= std::floor(phase[c]);
                const float p = phase[c], q = p < .5f ? p + .5f : p - .5f;
                const float weight = .5f - .5f * std::cos(6.2831853f * p);
                const float a = read(c, base + width * (1.0f - p));
                const float b = read(c, base + width * (1.0f - q));
                const float pitched = a * weight + b * (1.0f - weight);
                highPass[c] += dc * (pitched - highPass[c]);
                lowPass[c] += air * (pitched - highPass[c] - lowPass[c]);
                result[c] = lowPass[c] * amount * .72f;
            }
        }
        else
        {
            amount = 0.0f;
            highPass.fill(0.0f);
            lowPass.fill(0.0f);
        }
        if (++head == size)
            head = 0;
        return result;
    }

private:
    float read(std::size_t channel, float delay) const
    {
        const auto& line = memory[channel];
        float position = static_cast<float>(head) - delay;
        if (position < 0.0f)
            position += static_cast<float>(line.size());
        const auto index = std::min(static_cast<std::size_t>(position), line.size() - 1);
        const auto next = index + 1 == line.size() ? 0 : index + 1;
        return line[index] + (line[next] - line[index]) * (position - static_cast<float>(index));
    }

    std::array<std::vector<float>, 2> memory;
    std::array<float, 2> phase {}, highPass {}, lowPass {};
    std::size_t head = 0;
    float rate = 48000.0f, amount = 0.0f, span = .075f, colour = 0.0f;
    float smooth = 0.0f, dc = 0.0f, air = 0.0f;
};
}


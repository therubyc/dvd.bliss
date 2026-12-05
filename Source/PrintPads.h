#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

class PrintPads
{
public:
    static constexpr int count = 4;
    static constexpr int firstNote = 36;
    static constexpr int midiChannel = 16;

    PrintPads()
    {
        for (auto& ready : populated)
            ready.store(false, std::memory_order_relaxed);
    }

    void prepare(double newRate)
    {
        const juce::SpinLock::ScopedLockType guard(lock);
        rate = newRate;
        for (auto& take : takes)
        {
            take.audio.setSize(4, static_cast<int>(rate * 1.25));
            take.frames = 0;
            take.peak = 0.0f;
        }
        recording = false;
        current = 0;
        last = -1;
        active.fill(false);
        auditionMask = 0;
    }

    // Audio-thread operations run under a single try-lock per block.
    void onset()
    {
        auto& take = takes[static_cast<std::size_t>(current)];
        if (audible(take))
        {
            last = current;
            current = 1 - current;
        }
        auto& next = takes[static_cast<std::size_t>(current)];
        next.frames = 0;
        next.peak = 0.0f;
        recording = true;
    }

    void push(const std::array<float, 2>& dry, const std::array<float, 2>& wet) noexcept
    {
        if (!recording)
            return;
        auto& take = takes[static_cast<std::size_t>(current)];
        if (take.frames >= take.audio.getNumSamples())
        {
            recording = false;
            return;
        }
        for (int c = 0; c < 2; ++c)
        {
            take.audio.setSample(c, take.frames, dry[static_cast<std::size_t>(c)]);
            take.audio.setSample(c + 2, take.frames, wet[static_cast<std::size_t>(c)]);
            take.peak = std::max(take.peak, std::abs(dry[static_cast<std::size_t>(c)]));
        }
        ++take.frames;
    }

    bool capture(int pad, bool wet)
    {
        if (pad < 0 || pad >= count)
            return false;
        const juce::SpinLock::ScopedLockType guard(lock);
        const auto& newest = takes[static_cast<std::size_t>(current)];
        const auto* take = audible(newest) ? &newest : last >= 0 ? &takes[static_cast<std::size_t>(last)] : nullptr;
        if (take == nullptr)
            return false;

        auto& result = pads[static_cast<std::size_t>(pad)];
        active[static_cast<std::size_t>(pad)] = false;
        result.rate = rate;
        result.audio.setSize(2, take->frames);
        const int fade = std::min(static_cast<int>(rate * .008), take->frames / 4);
        for (int c = 0; c < 2; ++c)
        {
            result.audio.copyFrom(c, 0, take->audio, c + (wet ? 2 : 0), 0, take->frames);
            if (fade > 0)
            {
                result.audio.applyGainRamp(c, 0, fade, 0.0f, 1.0f);
                result.audio.applyGainRamp(c, take->frames - fade, fade, 1.0f, 0.0f);
            }
        }
        populated[static_cast<std::size_t>(pad)] = true;
        return true;
    }

    bool has(int pad) const
    {
        return pad >= 0 && pad < count && populated[static_cast<std::size_t>(pad)].load(std::memory_order_relaxed);
    }

    void audition(int pad)
    {
        if (has(pad))
            auditionMask.fetch_or(1u << pad, std::memory_order_relaxed);
    }

    void beginPlayback()
    {
        const auto mask = auditionMask.exchange(0, std::memory_order_relaxed);
        for (int i = 0; i < count; ++i)
            if ((mask & (1u << i)) != 0u)
                trigger(i, .9f);
    }

    void trigger(int pad, float level)
    {
        const auto i = static_cast<std::size_t>(pad);
        if (pads[i].audio.getNumSamples() < 2)
            return;
        active[i] = true;
        positions[i] = 0.0;
        gains[i] = level;
    }

    std::array<float, 2> render()
    {
        std::array<float, 2> out {};
        for (std::size_t i = 0; i < pads.size(); ++i)
        {
            if (!active[i])
                continue;
            const auto& pad = pads[i];
            const int frame = static_cast<int>(positions[i]);
            if (frame + 1 >= pad.audio.getNumSamples())
            {
                active[i] = false;
                continue;
            }
            const float fraction = static_cast<float>(positions[i] - frame);
            for (int c = 0; c < 2; ++c)
            {
                const auto* source = pad.audio.getReadPointer(c);
                out[static_cast<std::size_t>(c)] += gains[i] * (source[frame] + fraction * (source[frame + 1] - source[frame]));
            }
            positions[i] += pad.rate / rate;
        }
        return out;
    }

    void write(juce::OutputStream& out) const
    {
        const juce::SpinLock::ScopedLockType guard(lock);
        out.writeInt(stateMarker);
        for (const auto& pad : pads)
        {
            const int frames = pad.audio.getNumSamples();
            out.writeInt(frames);
            out.writeDouble(pad.rate);
            if (frames > 0)
                for (int c = 0; c < 2; ++c)
                    out.write(pad.audio.getReadPointer(c), static_cast<std::size_t>(frames) * sizeof(float));
        }
    }

    struct Pad
    {
        juce::AudioBuffer<float> audio;
        double rate = 48000.0;
    };
    using Bank = std::array<Pad, count>;

    static bool decode(juce::InputStream& in, Bank& next)
    {
        if (in.isExhausted())
            return true;
        if (in.readInt() != stateMarker)
            return false;
        for (auto& pad : next)
        {
            if (in.getTotalLength() - in.getPosition() < 12)
                return false;
            const int frames = in.readInt();
            pad.rate = in.readDouble();
            if (frames < 0 || frames > 480000 || !std::isfinite(pad.rate) || pad.rate < 1000.0 || pad.rate > 384000.0
                || in.getTotalLength() - in.getPosition() < static_cast<juce::int64>(frames) * 8)
                return false;
            if (frames == 0)
                continue;
            pad.audio.setSize(2, frames);
            for (int c = 0; c < 2; ++c)
            {
                auto* samples = pad.audio.getWritePointer(c);
                const int bytes = frames * static_cast<int>(sizeof(float));
                if (in.read(samples, bytes) != bytes)
                    return false;
                for (int frame = 0; frame < frames; ++frame)
                    samples[frame] = std::isfinite(samples[frame]) ? std::clamp(samples[frame], -1.0f, 1.0f) : 0.0f;
            }
        }
        return in.isExhausted();
    }

    void restore(Bank&& bank)
    {
        const juce::SpinLock::ScopedLockType guard(lock);
        pads = std::move(bank);
        active.fill(false);
        for (std::size_t i = 0; i < pads.size(); ++i)
            populated[i] = pads[i].audio.getNumSamples() > 1;
    }

    mutable juce::SpinLock lock;

private:
    struct Take
    {
        juce::AudioBuffer<float> audio;
        int frames = 0;
        float peak = 0.0f;
    };

    bool audible(const Take& take) const noexcept
    {
        return take.frames >= static_cast<int>(rate * .022) && take.peak > .0005f;
    }

    static constexpr int stateMarker = 0x50414431;
    double rate = 48000.0;
    int current = 0, last = -1;
    bool recording = false;
    std::array<Take, 2> takes;
    Bank pads;
    std::array<bool, count> active {};
    std::array<double, count> positions {};
    std::array<float, count> gains {};
    std::array<std::atomic<bool>, count> populated {};
    std::atomic<unsigned> auditionMask {0};
};

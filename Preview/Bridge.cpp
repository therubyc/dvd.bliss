#include "../Source/Engine.h"

namespace
{
bliss::Engine engine;
bliss::Controls controls;
std::array<float, 256> samples {};
float sweep = 0.0f;
}

extern "C"
{
void init(float rate)
{
    engine.prepare(rate);
}

void note(int root, int a, int b, int c, int d, int e, int retrigger)
{
    std::array<float, 128> notes {};
    std::array<int, 5> reference {};
    const std::array<int, 5> intervals {a, b, c, d, e};
    for (std::size_t i = 0; i < reference.size(); ++i)
    {
        const int pitch = root + intervals[i];
        reference[i] = root < 0 || intervals[i] < -24 || pitch < 0 || pitch > 127 ? -1 : pitch;
        if (reference[i] >= 0)
            notes[static_cast<std::size_t>(pitch)] = 0.85f;
    }
    engine.setReference(reference);
    if (retrigger)
        engine.chord({});
    engine.chord(notes);
}

void tone(float low, float high, float drive, float depth, float attack, float release,
          int filter, float follow, float air, float readLevel)
{
    controls.cutoff = low;
    controls.top = high;
    controls.drive = drive;
    controls.motion = depth;
    controls.attack = attack;
    controls.release = release;
    controls.filter = filter;
    controls.follow = follow;
    controls.texture = air;
    controls.readLevel = readLevel;
}

int capture() { return engine.read() ? 1 : 0; }
float trace(int voice) { return engine.level(voice); }

float* render(int frames, float target, float beat)
{
    for (int i = 0; i < frames; ++i)
    {
        sweep += 0.01f * (target - sweep);
        const auto output = engine.render(controls, sweep, beat);
        samples[static_cast<std::size_t>(i)] = output[0];
        samples[128 + static_cast<std::size_t>(i)] = output[1];
    }
    return samples.data();
}
}

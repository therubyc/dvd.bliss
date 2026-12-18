#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Sweep.h"
#include "ModMatrix.h"
#include "Engines.h"

namespace bliss
{
constexpr float circle = 6.28318530718f;
inline float hz(float note) { return 440.0f * std::exp2((note - 69.0f) / 12.0f); }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline float wrap(float x) { return x - std::floor(x); }

using Chord = std::array<int, 5>;
constexpr int rest = -64;
constexpr std::array<Chord, 4> lateRack {{
    {0, 3, 7, 10, 14}, {0, 3, 7, 9, 14},
    {0, 3, 7, 10, 14}, {0, 3, 7, 10, 14}
}};
constexpr std::array<Chord, 4> openVoicing {{
    {0, 3, 7, 10, 14}, {0, 3, 19, 10, 14},
    {0, 3, 7, 10, 14}, {0, 3, 7, 10, 14}
}};
constexpr std::array<Chord, 4> progression {{
    {0, 3, 7, 10, 14}, {8, 3, 7, 12, 14},
    {3, 5, 7, 10, 14}, {10, 2, 5, 9, 12}
}};

struct Controls
{
    float pulse = 0.52f, drive = 0.32f, drift = 0.25f, texture = 0.14f;
    float cutoff = 420.0f, top = 2600.0f, resonance = 0.28f, sweep = 0.09f;
    float speed = 0.65f, curve = 1.0f, motion = 0.18f, attack = 0.20f, release = 0.62f;
    float readLevel = 0.33f, follow = 0.25f, decay = 3.4f, depth = 0.27f;
    int filter = 0, motionType = 0, sweepSource = 0;
    bool rack = false, drawSweep = false;
    FilterCore filterCore = FilterCore::legacy;
    float noiseMix = 0.0f, ringMix = 0.0f;
    float combSemitones = 0.0f, circuitMix = 1.0f, feedback = 0.62f, sweepSlewMs = 2.0f, stabGate = 0.0f;
    int wavePair = 0;
    float balance = 0.45f, tune = 0.0f, detune = 7.0f, pwm = 0.25f, lfoRate = 0.35f;
    float filterLfo = 0.0f, envAmount = 1.0f, envTime = 0.38f, keyTrack = 0.55f;
    ModSettings matrix;
    float ampDecay = .28f, ampSustain = 1.0f;
    // Instrument character: AGE widens each voice card, ERA picks the decade the voice is built in.
    float age = .3f;
    int era = 1;
    // Voice engine (VA = classic DCO pair) and its four knobs.
    int engine = 0;
    std::array<float, 4> engineKnobs {.5f, .5f, .5f, .5f};
};

// Each voice slot is a "card" with its own fixed tolerances, like the calibration of an old voice board.
struct VoiceCard
{
    float tune = 0.0f, cutoff = 0.0f, envelope = 0.0f, pan = 0.0f, drift = 0.0f;
};

// Spread of the voice cards per era (82 analog boards drift most, 98 rom boards least).
constexpr std::array<float, 3> eraTolerance {1.35f, 1.0f, .55f};
constexpr std::array<float, 3> eraDrive {1.0f, 1.0f, .94f};
constexpr std::array<float, 3> eraDrift {1.6f, 1.0f, .55f};

struct Partial
{
    float note = 0.0f, level = 0.0f, phase = 0.0f, frequency = 0.0f;
    int slot = 0, harmonic = 1;
};

struct Voice
{
    int note = -1;
    float p1 = 0.0f, p2 = 0.0f, driftPhase = 0.0f, env = 0.0f, velocity = 1.0f;
    float frequency = 0.0f, lp = 0.0f, bp = 0.0f, lp2 = 0.0f, bp2 = 0.0f;
    std::array<float, 3> detectorPhase {}, real {}, imag {}, detectorStep {};
    float contour = 0.0f, contourPhase = 0.0f, rackLfo = 0.0f, rackCutoff = 0.0f;
    float rackLp = 0.0f, rackBp = 0.0f;
    float age = 0.0f, combLength = 0.0f, combTone = 0.0f, phaseFeedback = 0.0f;
    std::array<float, 6> phaseMemory {};
    std::size_t combHead = 0, combWritten = 0;
    std::uint32_t noiseState = 1;
    float noiseColour = 0.0f;
    VoiceMod matrix;
    int card = 0;
    bool gate = false;
    EngineVoice engine;
};

class Engine
{
public:
    void prepare(float sampleRate)
    {
        rate = sampleRate;
        voices = {};
        combStride = static_cast<std::size_t>(std::ceil(rate / 42.0f)) + 4;
        combMemory.assign(combStride * voices.size(), 0.0f);
        partials = {};
        harmonicChord.fill(-1);
        sweep = 0.0f;
        readEnvelope = 0.0f;
        dark = 0.0f;
        modWheel = channelPressure = 0.0f;
        polyPressure.fill(0.0f);
        ticks = 0;
        nextCard = 0;
        if (!cardsSeeded)
            seedCards(0x5eed1993u);
    }

    // Rolls new tolerances for every card. The same seed always gives the same board.
    void seedCards(std::uint32_t seed)
    {
        auto next = [&seed]
        {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            return static_cast<float>(seed >> 8) * (2.0f / 16777215.0f) - 1.0f;
        };
        for (auto& card : cards)
            card = {next(), next(), next(), next(), .5f + .5f * next()};
        cardsSeeded = true;
    }

    const VoiceCard& card(int index) const { return cards[static_cast<std::size_t>(index) % cards.size()]; }
    static constexpr int cardCount() { return 16; }
    int cardActivity(int index) const
    {
        const auto& v = voices[static_cast<std::size_t>(index) % voices.size()];
        return v.gate ? 2 : v.env > .01f ? 1 : 0;
    }

    void chord(const std::array<float, 128>& target)
    {
        for (auto& voice : voices)
            if (voice.gate && target[static_cast<std::size_t>(voice.note)] <= 0.0f)
                voice.gate = false;
        for (int note = 0; note < 128; ++note)
        {
            if (target[static_cast<std::size_t>(note)] <= 0.0f)
                continue;
            auto current = std::find_if(voices.begin(), voices.end(), [note](const Voice& v)
            {
                return v.gate && v.note == note;
            });
            if (current != voices.end())
                continue;
            // Every new note takes the next quiet card, so repeated notes land on different voices.
            current = voices.end();
            for (std::size_t k = 0; k < voices.size() && current == voices.end(); ++k)
            {
                auto candidate = voices.begin() + static_cast<std::ptrdiff_t>((nextCard + k) % voices.size());
                if (!candidate->gate && candidate->env < .02f)
                    current = candidate;
            }
            if (current == voices.end())
                current = std::min_element(voices.begin(), voices.end(), [](const Voice& a, const Voice& b)
                {
                    return (a.env + (a.gate ? 2.0f : 0.0f)) < (b.env + (b.gate ? 2.0f : 0.0f));
                });
            nextCard = static_cast<std::size_t>(current - voices.begin() + 1) % voices.size();
            const float oscPhase = current->p1;
            *current = {};
            current->note = note;
            current->velocity = target[static_cast<std::size_t>(note)];
            current->frequency = hz(static_cast<float>(note));
            current->p1 = wrap(oscPhase + 0.071f * static_cast<float>(note + 1));
            current->p2 = wrap(current->p1 + 0.36f);
            current->driftPhase = current->p1;
            current->noiseState = 0x9e3779b9u * static_cast<std::uint32_t>(note + 1)
                                ^ static_cast<std::uint32_t>(current - voices.begin() + 1);
            current->rackLfo = current->p2;
            current->matrix.lfos[0].random = current->noiseState;
            current->matrix.lfos[1].random = current->noiseState ^ 0xb5297a4du;
            current->card = static_cast<int>(current - voices.begin());
            current->gate = true;
            startEngine(current->engine, current->noiseState * 2654435761u + 17u);
            for (std::size_t h = 0; h < current->detectorStep.size(); ++h)
                current->detectorStep[h] = current->frequency * static_cast<float>(h + 1) * 8.0f / rate;
        }
    }

    void setReference(const std::array<int, 5>& notes) { harmonicChord = notes; }
    void setWheel(float value) noexcept { modWheel = value; }
    void setPressure(float value) noexcept { channelPressure = value; }
    void setPressure(int note, float value) noexcept { polyPressure[static_cast<std::size_t>(note)] = value; }
    void clearPressure() noexcept { channelPressure = 0.0f; polyPressure.fill(0.0f); }

    std::array<float, modRoutes> routeSignals() const noexcept
    {
        const Voice* recent = nullptr;
        for (const auto& voice : voices)
            if (voice.gate && (recent == nullptr || recent->age > voice.age))
                recent = &voice;
        return recent != nullptr ? recent->matrix.routeSignals : std::array<float, modRoutes> {};
    }

    bool read()
    {
        const auto old = partials;
        partials = {};
        std::size_t count = 0;
        for (const auto& voice : voices)
        {
            if (!voice.gate || voice.env < 0.02f)
                continue;
            int slot = 0;
            for (int i = 0; i < 5; ++i)
                if (harmonicChord[static_cast<std::size_t>(i)] == voice.note)
                    slot = i;
            for (std::size_t h = 0; h < voice.real.size() && count < partials.size(); ++h)
            {
                const float amplitude = std::hypot(voice.real[h], voice.imag[h]);
                partials[count] = {static_cast<float>(voice.note), std::min(amplitude, 0.15f),
                                   old[count].phase, voice.frequency * static_cast<float>(h + 1),
                                   slot, static_cast<int>(h + 1)};
                ++count;
            }
        }
        readEnvelope = count > 0 ? 1.0f : 0.0f;
        return count > 0;
    }

    std::array<std::uint64_t, 2> soundingNotes(float stabGate) const
    {
        std::array<std::uint64_t, 2> notes {};
        for (const auto& voice : voices)
            if (voice.gate && voice.note >= 0 && (stabGate <= 0.0f || voice.age < stabGate))
                notes[static_cast<std::size_t>(voice.note / 64)] |= std::uint64_t {1} << (voice.note % 64);
        return notes;
    }

    float level(int index) const
    {
        float strongest = 0.0f;
        for (const auto& partial : partials)
            if (partial.slot == index)
                strongest = std::max(strongest, partial.level);
        return strongest * readEnvelope;
    }

    std::array<float, 2> render(const Controls& c, float targetSweep, float beatFraction)
    {
        const float sweepSeconds = c.drawSweep ? c.sweepSlewMs * 0.001f : c.speed * 0.27f;
        const float slew = 1.0f / (1.0f + rate * sweepSeconds);
        sweep += slew * (targetSweep - sweep);
        const float position = std::pow(std::clamp(sweep, 0.0f, 1.0f), c.curve);
        const float attackBase = 1.0f / (1.0f + c.attack * rate * 0.25f);
        const float releaseBase = 1.0f / (1.0f + c.release * rate * 0.22f);
        const float decayBase = 1.0f / (1.0f + c.ampDecay * rate * .22f);
        const float cutoff = std::clamp(c.cutoff * std::pow(c.top / c.cutoff, position), 45.0f, rate * 0.18f);
        const float g = std::tan(3.14159265f * cutoff / rate);
        const float secondCutoff = std::min(cutoff * mix(1.7f, 2.35f, position), rate * 0.19f);
        const float g2 = std::tan(3.14159265f * secondCutoff / rate);
        const float damping = mix(1.65f, 0.23f, c.resonance);
        const bool measure = (ticks++ & 7u) == 0;
        const float rackTune = c.rack ? std::exp2((c.tune + c.detune * 0.01f) / 12.0f) : 1.0f;
        const float contourStep = 1.0f / (rate * c.envTime);
        const float modSlew = 1.0f / (1.0f + rate * .0025f);
        const float modElapsed = 8.0f / rate;
        const auto era = static_cast<std::size_t>(std::clamp(c.era, 0, 2));
        const float tolerance = std::clamp(c.age, 0.0f, 1.0f) * eraTolerance[era];
        const float driftScale = c.drift * eraDrift[era];
        float activity = 0.0f;
        std::array<float, 2> result {};
        for (auto& v : voices)
        {
            if (!v.gate && v.env < 0.00006f)
                continue;
            const bool ampGate = v.gate && (c.stabGate <= 0.0f || v.age < c.stabGate);
            v.age += 1.0f / rate;
            const auto& vc = cards[static_cast<std::size_t>(v.card) % cards.size()];
            // Card tolerances: envelope speed up to +-12 %, cutoff up to +-8 %, pitch up to +-12 cent.
            const float envScale = 1.0f + .12f * vc.envelope * tolerance;
            const float cardRatio = std::exp2((vc.tune * 12.0f * tolerance) / 1200.0f);
            const float cardCutoff = std::exp2(.111f * vc.cutoff * tolerance);
            const float attack = tolerance > 0.0f ? 1.0f / (1.0f + c.attack * envScale * rate * 0.25f) : attackBase;
            const float release = tolerance > 0.0f ? 1.0f / (1.0f + c.release * envScale * rate * 0.22f) : releaseBase;
            const float decay = tolerance > 0.0f ? 1.0f / (1.0f + c.ampDecay * envScale * rate * .22f) : decayBase;
            const bool attacking = c.ampSustain >= .999f || v.age <= c.attack;
            const float target = ampGate ? (attacking ? 1.0f : c.ampSustain) : 0.0f;
            v.env += (ampGate ? (attacking ? attack : decay) : release) * (target - v.env);
            v.driftPhase = wrap(v.driftPhase + (0.25f + 0.011f * static_cast<float>(v.note % 12)) / rate);
            const float lfo = std::sin(circle * v.driftPhase);
            const float motion = c.motionType == 2 ? std::sin(circle * (beatFraction + 0.15f * v.driftPhase))
                                : c.motionType == 1 ? 1.0f - v.env : lfo;
            if (c.rack || c.matrix.active)
            {
                v.contourPhase += contourStep;
                const float shaped = ampGate ? std::min(1.0f, v.contourPhase * 5.0f)
                              * (0.13f + 0.87f * std::max(0.0f, 1.0f - v.contourPhase * 0.75f)) : 0.0f;
                v.contour += (shaped - v.contour) * std::min(1.0f, 650.0f / rate);
            }
            const auto mod = [&](ModTarget destination)
            {
                return c.matrix.active ? v.matrix.at(destination) : 0.0f;
            };
            if (c.matrix.active)
            {
                if (measure || v.age <= 1.0f / rate)
                    v.matrix.advance(c.matrix, ampGate, modElapsed, v.velocity, v.note, modWheel,
                                     std::max(channelPressure, polyPressure[static_cast<std::size_t>(v.note)]), v.env, v.contour);
                v.matrix.smooth(modSlew);
            }
            const float pitchRatio = c.matrix.active ? std::exp2(mod(ModTarget::pitch)) : 1.0f;
            const float pitchB = c.matrix.active ? std::exp2(mod(ModTarget::pitchB)) : 1.0f;
            const float cardDrift = 1.0f + lfo * vc.drift * tolerance * .0025f;
            const float d1 = std::clamp(v.frequency * pitchRatio * cardRatio * cardDrift * (1.0f + lfo * driftScale * 0.004f) / rate, 0.00001f, 0.45f);
            const float d2 = std::clamp(d1 * pitchB * (c.rack ? rackTune * (1.0f - lfo * driftScale * 0.004f)
                                                    : (1.003f - lfo * driftScale * 0.005f)), 0.00001f, 0.45f);
            v.p1 = wrap(v.p1 + d1);
            v.p2 = wrap(v.p2 + d2);
            if (c.rack)
                v.rackLfo = wrap(v.rackLfo + c.lfoRate / rate);
            const float rackMotion = c.rack ? std::sin(circle * v.rackLfo) : 0.0f;
            const float width = std::clamp(c.pulse + .44f * mod(ModTarget::pulse) + (c.rack ? 0.34f * c.pwm * rackMotion
                                                           : 0.16f * c.motion * motion), c.rack ? 0.10f : 0.12f, c.rack ? 0.90f : 0.88f);
            const float harmonic = (std::sin(circle * v.p1 * 2.0f) + 0.52f * std::sin(circle * v.p1 * 5.0f)) * 0.28f;
            float a = saw(v.p1, d1);
            float b = square(v.p2, d2, width);
            if (c.rack)
            {
                if (c.wavePair == 1 || c.wavePair == 5)
                    b = saw(v.p2, d2);
                if (c.wavePair == 2 || c.wavePair == 5)
                    a = square(v.p1, d1, 1.0f - width);
                if (c.wavePair == 3)
                    a = 1.0f - 4.0f * std::abs(v.p1 - 0.5f);
                if (c.wavePair == 4)
                    b = square(v.p2, d2, 0.5f);
                if (c.wavePair == 6)
                {
                    const float phase1 = circle * v.p1, phase2 = circle * v.p2;
                    const auto partial = [](float phase, float increment, float ratio)
                    {
                        const float taper = std::clamp((.48f - increment * ratio) * 20.0f, 0.0f, 1.0f);
                        return std::sin(phase * ratio) * taper;
                    };
                    // Drawbar ratios above the two DCO fundamentals. The third fades like organ percussion.
                    a = .80f * std::sin(phase1) + .28f * partial(phase1, d1, 2.0f)
                        + .13f * partial(phase1, d1, 4.0f);
                    b = .43f * std::sin(phase2) + .36f * partial(phase2, d2, 2.0f)
                        + (.16f + .27f * std::exp(-v.age * 20.0f)) * partial(phase2, d2, 3.0f);
                }
                if (c.wavePair == 7)
                {
                    const float scan = std::clamp(.42f + .36f * rackMotion + .50f * mod(ModTarget::waveScan), 0.0f, 1.0f);
                    const float phase = circle * v.p2;
                    const float triangle = 1.0f - 4.0f * std::abs(v.p2 - .5f);
                    // Morph the harmonic content before the filter. Taper extra harmonics near Nyquist.
                    const float third = std::sin(3.0f * phase) * std::clamp((.47f - 3.0f * d2) * 20.0f, 0.0f, 1.0f);
                    const float fifth = std::sin(5.0f * phase) * std::clamp((.47f - 5.0f * d2) * 20.0f, 0.0f, 1.0f);
                    b = mix(triangle, .70f * std::sin(phase) + .35f * third - .18f * fifth, scan);
                }
            }
            const float blend = std::clamp((c.rack ? c.balance : .45f) + mod(ModTarget::balance), 0.0f, 1.0f);
            const float ring = std::clamp(c.ringMix + mod(ModTarget::ring), 0.0f, 1.0f);
            const float noise = std::clamp(c.noiseMix + mod(ModTarget::noise), 0.0f, 1.0f);
            float oscillator = mix(a, b, blend);
            const bool engineVoice = c.engine > 0 && c.engine < static_cast<int>(engineNames.size());
            if (engineVoice)
                oscillator = renderEngine(v.engine, {static_cast<EngineType>(c.engine), c.engineKnobs, v.p1, d1, v.velocity,
                                                     static_cast<float>(v.note), lfo, rate});
            if (ring > 0.0f)
                oscillator = mix(oscillator, engineVoice ? oscillator * b : a * b, ring);
            if (noise > 0.0f)
            {
                v.noiseState ^= v.noiseState << 13;
                v.noiseState ^= v.noiseState >> 17;
                v.noiseState ^= v.noiseState << 5;
                const float white = static_cast<float>(v.noiseState >> 8) * (2.0f / 16777215.0f) - 1.0f;
                v.noiseColour += std::min(.95f, 26000.0f / rate) * (white - v.noiseColour);
                oscillator = mix(oscillator, v.noiseColour * .85f, noise);
            }
            const float input = soft((oscillator + c.texture * harmonic) * (0.65f + 2.65f * c.drive) * eraDrive[era]);
            const float cutoffOctaves = 4.0f * mod(ModTarget::cutoff);
            const bool cardMoves = tolerance > 0.0f && vc.cutoff != 0.0f;
            const float voiceCutoff = cutoffOctaves == 0.0f && !cardMoves ? cutoff
                : std::clamp(cutoff * cardCutoff * std::exp2(cutoffOctaves), 45.0f, rate * .18f);
            const float voiceResonance = std::clamp(c.resonance + .68f * mod(ModTarget::resonance), 0.0f, 1.0f);
            const float voiceFeedback = std::clamp(c.feedback + .75f * mod(ModTarget::feedback), 0.0f, 1.0f);
            const float voiceCombPitch = c.combSemitones + 24.0f * mod(ModTarget::combPitch);
            const float voiceDamping = c.matrix.active ? mix(1.65f, .23f, voiceResonance) : damping;
            float voiceG = cutoffOctaves == 0.0f && !cardMoves ? g : std::tan(3.14159265f * voiceCutoff / rate);
            if (c.rack)
            {
                if (measure || v.rackCutoff == 0.0f)
                {
                    const float tracking = c.keyTrack * static_cast<float>(v.note - 52) / 12.0f;
                    const float octaves = tracking + c.envAmount * v.contour * (0.55f + 0.75f * v.velocity)
                                       + c.filterLfo * rackMotion;
                    const float tracked = std::clamp(voiceCutoff * std::exp2(octaves), 45.0f, rate * 0.18f);
                    v.rackCutoff = std::tan(3.14159265f * tracked / rate);
                }
                voiceG = v.rackCutoff;
            }
            float output = input;
            if (c.filterCore == FilterCore::legacy)
            {
                const auto response = filter(input, voiceG, voiceDamping, v.lp, v.bp);
                output = response[0];
                if (c.rack)
                {
                    const auto polePair = filter(soft(response[0] * 1.18f), voiceG, 1.32f, v.rackLp, v.rackBp);
                    output = polePair[0] * 1.18f;
                }
                if (c.filter == 1)
                    output = mix(output, output + response[2] * 0.8f, position * 0.83f + 0.13f);
                if (c.filter == 2)
                {
                    const auto second = filter(input, g2, 0.36f, v.lp2, v.bp2);
                    output = 0.35f * output + 0.45f * response[1] + 0.28f * second[1];
                }
            }
            else
            {
                const float circuit = renderCircuit(v, c.filterCore, input, voiceG, voiceCutoff, position, voiceResonance, voiceFeedback, voiceCombPitch);
                output = mix(input, circuit, c.circuitMix);
            }
            output *= v.env * v.velocity * 0.19f * (1.0f + mod(ModTarget::level));
            if (measure && v.gate)
                for (std::size_t h = 0; h < v.real.size(); ++h)
                {
                    v.detectorPhase[h] = wrap(v.detectorPhase[h] + v.detectorStep[h]);
                    const float phase = circle * v.detectorPhase[h];
                    const float window = 85.0f / rate;
                    v.real[h] += window * (output * std::cos(phase) - v.real[h]);
                    v.imag[h] += window * (output * std::sin(phase) - v.imag[h]);
                }
            activity = std::max(activity, v.env);
            const float spread = std::clamp(0.023f * static_cast<float>((v.note * 7) % 17 - 8)
                                            + .1f * vc.pan * tolerance + .68f * mod(ModTarget::pan)
                                            + (engineVoice ? v.engine.pan : 0.0f), -.79f, .79f);
            result[0] += output * (0.79f - spread);
            result[1] += output * (0.79f + spread);
        }
        if (readEnvelope > 0.0001f)
        {
            readEnvelope *= 1.0f - 1.0f / (rate * c.decay);
            for (auto& partial : partials)
            {
                if (partial.level <= 0.0f)
                    continue;
                const int next = harmonicChord[static_cast<std::size_t>(partial.slot)];
                const float note = next >= 0 ? mix(partial.note, static_cast<float>(next), c.follow) : partial.note;
                if (measure)
                    partial.frequency += std::min(1.0f, 210.0f / rate)
                        * (hz(note) * static_cast<float>(partial.harmonic) - partial.frequency);
                partial.phase = wrap(partial.phase + std::min(partial.frequency / rate, 0.45f));
                const float signal = std::sin(circle * partial.phase) * partial.level * c.readLevel * readEnvelope * 1.8f;
                const float pan = (partial.slot % 2 == 0) ? 0.7f : 1.0f;
                result[0] += signal * pan;
                result[1] += signal * (1.7f - pan);
            }
        }
        // An old board hums and hisses a little, only while it plays (AGE above 60 %).
        const float worn = std::clamp((c.age - .6f) / .4f, 0.0f, 1.0f) * activity;
        if (worn > 0.0f)
        {
            humPhase = wrap(humPhase + 50.0f / rate);
            hissState ^= hissState << 13;
            hissState ^= hissState >> 17;
            hissState ^= hissState << 5;
            const float hiss = static_cast<float>(hissState >> 8) * (2.0f / 16777215.0f) - 1.0f;
            const float floor = worn * (.0016f * std::sin(circle * humPhase) + .0011f * hiss);
            result[0] += floor;
            result[1] += floor;
        }
        dark += 0.0004f * ((result[0] + result[1]) * 0.5f - dark);
        return {result[0] - dark, result[1] - dark};
    }

private:
    static float soft(float x) { return x / (1.0f + 0.45f * std::abs(x)); }

    static float saw(float phase, float change) { return 2.0f * phase - 1.0f - blep(phase, change); }

    static float square(float phase, float change, float width)
    {
        return (phase < width ? 1.0f : -1.0f) + blep(phase, change)
            - blep(wrap(phase - width), change) - (2.0f * width - 1.0f);
    }

    static float blep(float phase, float delta)
    {
        if (phase < delta)
        {
            const float t = phase / delta;
            return 2.0f * t - t * t - 1.0f;
        }
        if (phase > 1.0f - delta)
        {
            const float t = (phase - 1.0f) / delta;
            return t * t + 2.0f * t + 1.0f;
        }
        return 0.0f;
    }

    static std::array<float, 3> filter(float input, float g, float damping, float& lp, float& bp)
    {
        const float high = (input - (damping + g) * bp - lp) / (1.0f + g * (g + damping));
        const float band = g * high + bp;
        const float low = g * band + lp;
        bp = soft(2.0f * band - bp);
        lp = 2.0f * low - lp;
        return {low, band, high};
    }

    static std::array<float, 3> linearSVF(float input, float g, float damping, float& lp, float& bp)
    {
        const float high = (input - (damping + g) * bp - lp) / (1.0f + g * (g + damping));
        const float band = g * high + bp;
        const float low = g * band + lp;
        bp = 2.0f * band - bp;
        lp = 2.0f * low - lp;
        return {low, band, high};
    }

    float comb(Voice& voice, float input, float frequency, float feedback)
    {
        const auto offset = static_cast<std::size_t>(&voice - voices.data()) * combStride;
        const float target = std::clamp(rate / frequency, 2.0f, static_cast<float>(combStride - 2));
        if (voice.combLength == 0.0f)
            voice.combLength = target;
        voice.combLength += (target - voice.combLength) * std::min(1.0f, 1800.0f / rate);
        const auto delay = static_cast<std::size_t>(voice.combLength);
        float delayed = 0.0f;
        if (voice.combWritten > delay)
        {
            const auto tap = (voice.combHead + combStride - delay) % combStride;
            const auto earlier = (tap + combStride - 1) % combStride;
            delayed = mix(combMemory[offset + tap], combMemory[offset + earlier],
                          voice.combLength - static_cast<float>(delay));
        }
        voice.combTone += std::min(1.0f, 19000.0f / rate) * (delayed - voice.combTone);
        combMemory[offset + voice.combHead] = soft(input + feedback * voice.combTone);
        voice.combHead = (voice.combHead + 1) % combStride;
        voice.combWritten = std::min(combStride, voice.combWritten + 1);
        return (input + feedback * delayed) * 0.82f;
    }

    float renderCircuit(Voice& v, FilterCore core, float input, float g, float cutoff, float position,
                        float resonance, float feedback, float combPitch)
    {
        if (core == FilterCore::combPlus || core == FilterCore::combMinus)
        {
            const float polarity = core == FilterCore::combPlus ? 1.0f : -1.0f;
            const float frequency = cutoff * std::exp2(combPitch / 12.0f);
            return comb(v, input, frequency, polarity * (0.25f + 0.70f * feedback));
        }
        if (core == FilterCore::phase)
        {
            float phased = soft(input + feedback * 0.68f * v.phaseFeedback);
            constexpr std::array<float, 6> spacing {0.43f, 0.63f, 0.91f, 1.28f, 1.7f, 2.23f};
            for (std::size_t i = 0; i < spacing.size(); ++i)
            {
                float& state = v.phaseMemory[i];
                const float coefficient = (1.0f - g * spacing[i]) / (1.0f + g * spacing[i]);
                const float result = state - coefficient * phased;
                state = phased + coefficient * result;
                phased = result;
            }
            v.phaseFeedback = phased;
            return 0.55f * (input + phased);
        }
        const float damping = mix(1.7f, 0.30f, resonance);
        const auto response = linearSVF(input, g, damping, v.lp, v.bp);
        switch (core)
        {
            case FilterCore::low24:
                return linearSVF(soft(response[0] * 1.27f), g, 0.86f, v.rackLp, v.rackBp)[0];
            case FilterCore::band: return response[1] * (0.7f + 0.52f * damping);
            case FilterCore::high: return response[2] * 0.78f;
            case FilterCore::notch: return response[0] + response[2];
            case FilterCore::morph:
                return position < 0.5f ? mix(response[0], response[1] * damping, position * 2.0f)
                                      : mix(response[1] * damping, response[2], position * 2.0f - 1.0f);
            case FilterCore::dual:
            {
                const float otherG = std::min(0.82f, g * mix(2.70f, 1.27f, position));
                const auto second = linearSVF(input, otherG, 0.43f, v.lp2, v.bp2);
                return 0.3f * response[0] + 0.42f * response[1] + 0.38f * second[1];
            }
            default: return response[0];
        }
    }

    std::vector<float> combMemory;
    std::size_t combStride = 0;
    std::array<Voice, 16> voices {};
    std::array<VoiceCard, 16> cards {};
    std::size_t nextCard = 0;
    bool cardsSeeded = false;
    float humPhase = 0.0f;
    std::uint32_t hissState = 0x2545f491u;
    std::array<Partial, 15> partials {};
    std::array<int, 5> harmonicChord {};
    float rate = 48000.0f, sweep = 0.0f, readEnvelope = 0.0f, dark = 0.0f;
    std::uint32_t ticks = 0;
    float modWheel = 0.0f, channelPressure = 0.0f;
    std::array<float, 128> polyPressure {};
};
}

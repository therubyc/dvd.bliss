#pragma once
#include "Engine.h"

namespace bliss
{
constexpr std::array<Chord, 4> softMajor {{
    {0, 4, 7, 11, 14}, {0, 4, 7, 9, 14}, {0, 4, 7, 11, 14}, {0, 4, 7, 9, 14}
}};
constexpr std::array<Chord, 4> quartal {{
    {0, 5, 10, 15, 19}, {0, 5, 10, 14, 19}, {0, 5, 10, 15, 19}, {0, 5, 10, 14, 19}
}};
constexpr std::array<Chord, 4> compact {{
    {0, 3, 10, 14, -25}, {0, 3, 9, 14, -25}, {0, 3, 10, 14, -25}, {0, 3, 9, 14, -25}
}};
constexpr std::array<Chord, 4> organ {{
    {0, 7, 10, 15, -25}, {0, 7, 10, 14, -25}, {0, 7, 10, 15, -25}, {0, 7, 10, 14, -25}
}};
constexpr std::array<Chord, 4> fifths {{
    {0, 7, 12, 19, -25}, {0, 7, 12, 17, -25}, {0, 7, 12, 19, -25}, {0, 7, 12, 17, -25}
}};

enum Pair { sawPulse, doubleSaw, doublePulse, triPulse, sawSquare, pulseSaw };
enum Shape { open, hollow, formant };
enum Room { chorus, dub, glass };

struct RackPatch
{
    const char* name;
    const char* description;
    const std::array<Chord, 4>& chords;
    std::array<int, 4> pattern;
    Pair pair;
    float balance, tune, detune, width, pwm, rate;
    float cutoff, end, resonance, drive, env, envTime, lfo, tracking;
    float attack, release, depth, read, sweep;
    Shape shape;
    Room room;
    int slotLength;
    bool stab, bass;
};

constexpr std::array<RackPatch, 12> rackPatches {{
    {"Soft Relay", "Slow pulse-width strings over maj9 and 6/9", softMajor, {0,0,0,1},
        sawPulse, .68f, 0, 5, .47f, .52f, .24f, 660, 2400, .28f, .32f, .9f, .85f, .22f, .62f,
        .54f, 1.05f, .24f, .08f, .37f, open, chorus, 2, false, true},
    {"Satin Octaves", "High DCO against a soft and steady fundamental", openVoicing, {0,0,1,0},
        doubleSaw, .32f, 12, 8, .50f, 0, .31f, 790, 3250, .37f, .24f, .72f, .96f, .32f, .43f,
        .70f, 1.35f, .27f, .18f, .38f, open, chorus, 2, false, false},
    {"Glass Blanket", "Triangle body with a drifting pulse and a light resonant edge", quartal, {0,1,0,0},
        triPulse, .32f, 12, 2, .30f, .32f, .43f, 400, 2900, .53f, .30f, .75f, .64f, .52f, .57f,
        .43f, 1.28f, .28f, .27f, .39f, open, glass, 2, false, false},
    {"Low Brass", "A fast filter contour on a dark, tightly tuned pair", compact, {0,0,0,1},
        doubleSaw, .42f, 0, 4, .50f, 0, .34f, 390, 1950, .39f, .66f, 2.6f, .25f, .08f, .49f,
        .085f, .36f, .09f, .03f, .51f, open, chorus, 2, false, true},
    {"Copper Swell", "A slow brass bloom with a fifth tucked into the mixer", fifths, {0,0,1,0},
        pulseSaw, .28f, 7, 3, .37f, .18f, .24f, 425, 2800, .54f, .52f, 1.8f, 1.85f, .31f, .33f,
        .65f, .86f, .18f, .22f, .52f, open, dub, 2, false, true},
    {"Basement Answer", "A tight minor stab with a one-note reply on step four", compact, {0,0,0,1},
        sawPulse, .48f, 0, 5, .38f, .21f, .76f, 510, 3200, .52f, .58f, 2.4f, .13f, .12f, .42f,
        .018f, .12f, .14f, .05f, .53f, open, dub, 1, true, true},
    {"Club Organ", "Short organ chords with a square oscillator an octave below", organ, {0,0,1,0},
        sawSquare, .47f, -12, 0, .51f, 0, .52f, 760, 4300, .27f, .35f, 1.7f, .10f, .06f, .67f,
        .011f, .14f, .10f, 0, .30f, open, chorus, 0, true, false},
    {"Concrete Pulse", "Two narrow pulses run into a driven filter in short house chords", quartal, {0,1,0,1},
        doublePulse, .54f, 0, 9, .31f, .28f, .59f, 410, 2600, .62f, .84f, 2.1f, .19f, .43f, .46f,
        .027f, .16f, .16f, .07f, .63f, open, dub, 1, true, true},
    {"Last Tram", "Dry restrained minor voicing with a slow descending filter contour", lateRack, {0,0,0,1},
        triPulse, .61f, 0, 4, .59f, .16f, .20f, 1000, 2200, .44f, .45f, -1.05f, .72f, .15f, .54f,
        .23f, .47f, .07f, .10f, .44f, open, chorus, 2, false, true},
    {"Vowel Transmission", "A pulse/saw pair behind moving formants", openVoicing, {0,1,0,1},
        pulseSaw, .31f, 12, 9, .46f, .45f, .21f, 390, 2100, .52f, .44f, 1.45f, 1.1f, .81f, .39f,
        .38f, .93f, .40f, .36f, .54f, formant, glass, 2, false, false},
    {"Signal Through Wall", "Static bass note with a wandering notch and a held afterimage", quartal, {0,0,0,1},
        doublePulse, .49f, 0, 3, .42f, .48f, .18f, 515, 1550, .60f, .40f, .45f, 1.35f, .95f, .25f,
        .28f, 1.38f, .27f, .52f, .48f, hollow, dub, 2, false, true},
    {"Far Receiver", "Low sine-like body and a bright fifth with slow harmonic drift", fifths, {0,0,1,0},
        triPulse, .24f, 7, 6, .28f, .37f, .11f, 295, 2200, .46f, .29f, .92f, 1.70f, .68f, .73f,
        .89f, 1.65f, .47f, .55f, .61f, open, glass, 2, false, true}
}};
}

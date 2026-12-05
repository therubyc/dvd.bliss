#pragma once
#include "RackPatches.h"

namespace bliss
{
enum class PlayMode { poly, mono, up, down, pendulum };
inline constexpr std::array<double, 5> arpDivisions {0.25, 1.0 / 3.0, 0.5, 0.75, 1.0};

struct MatrixPatch
{
    const char* name;
    const char* character;
    PlayMode play;
    Pair pair;
    FilterCore filter;
    float cutoff, resonance, drive, balance, pitchB, cents, pulse, pwm;
    float attack, release, filterEnv, envTime, lfoRate, lfoCut;
    float noise, ring, space;
    int arpDivision = 0, octaves = 1;
    float gate = .52f;
    bool chordLane = false;
};

inline constexpr std::array<MatrixPatch, 18> matrixPatches {{
    {"Metro Glass", "Two-octave up arp, narrow pulse and octave triangle", PlayMode::up, triPulse, FilterCore::low24,
     1040,.48f,.39f,.49f,12,4,.34f,.32f,.009f,.16f,1.3f,.23f,.25f,.31f,0,0,.26f,0,2,.48f,true},
    {"Reverse Address", "Dark descending electro arp in eighth-note triplets", PlayMode::down, doublePulse, FilterCore::low12,
     540,.60f,.53f,.52f,0,7,.40f,.38f,.006f,.13f,2.4f,.12f,.52f,.67f,0,0,.16f,1,1,.42f,true},
    {"Spool Ratchet", "Pendulum arp with bell harmonics and a short gate", PlayMode::pendulum, triPulse, FilterCore::dual,
     1480,.43f,.40f,.38f,19,4,.48f,.31f,.006f,.19f,.6f,.12f,.82f,.25f,.06f,.46f,.28f,0,2,.30f,true},
    {"Long Division", "Dotted eighth-note arp with phaser drift", PlayMode::up, sawPulse, FilterCore::phase,
     680,.50f,.33f,.54f,0,9,.43f,.55f,.015f,.22f,1.2f,.21f,.31f,.53f,.02f,0,.19f,3,2,.64f,true},
    {"Low Pressure", "Mono pulse/square bass with a solid sub octave", PlayMode::mono, sawSquare, FilterCore::low24,
     430,.41f,.59f,.61f,-12,0,.50f,0,.008f,.12f,1.88f,.16f,.19f,.11f,0,0,.04f},
    {"Valve Jack", "Short resonant electro bass, two pulsing DCOs", PlayMode::mono, doublePulse, FilterCore::low24,
     310,.70f,.77f,.47f,0,4,.30f,.44f,.006f,.11f,2.64f,.095f,.47f,.52f,.01f,0,.02f},
    {"Sidechain-less", "Steady fundamental under a moving bandpass harmonic", PlayMode::mono, triPulse, FilterCore::band,
     455,.52f,.65f,.43f,12,1,.42f,.17f,.017f,.19f,1.64f,.33f,.35f,.48f,0,.09f,.06f},
    {"Chrome Lead", "Forward pulse lead doubled at the fifth", PlayMode::mono, pulseSaw, FilterCore::low12,
     1150,.62f,.60f,.33f,7,5,.42f,.45f,.008f,.23f,1.32f,.34f,.78f,.43f,0,.08f,.18f},
    {"Factory Reed", "Polyphonic PWM reeds with a little filtered breath", PlayMode::poly, doublePulse, FilterCore::low12,
     1110,.39f,.33f,.64f,0,-8,.29f,.42f,.048f,.25f,.27f,.43f,.57f,.34f,.16f,0,.14f},
    {"Dust Choir", "Slow two-resonance texture with filtered noise", PlayMode::poly, triPulse, FilterCore::dual,
     870,.44f,.30f,.25f,12,5,.35f,.43f,.69f,1.2f,-.41f,1.6f,.23f,.69f,.35f,.12f,.47f},
    {"Tape Ice", "Detuned resonant glass with ring-modulated overtones", PlayMode::poly, triPulse, FilterCore::combMinus,
     1110,.60f,.32f,.37f,19,12,.37f,.33f,.14f,.95f,.42f,.95f,.17f,1.1f,.12f,.56f,.29f},
    {"Station Air", "Noise-led texture with slowly wandering phase", PlayMode::poly, doubleSaw, FilterCore::phase,
     650,.48f,.44f,.40f,7,13,.44f,.25f,.54f,1.4f,.38f,2.1f,.12f,.88f,.59f,.29f,.45f},
    {"Orchid Key", "Short muted electric-key attack with a softly beating fifth", PlayMode::poly, triPulse, FilterCore::low24,
     1100,.34f,.29f,.26f,7,3,.32f,.33f,.012f,.28f,1.25f,.11f,.26f,.12f,.02f,.37f,.16f},
    {"Ring Glass Mallet", "Ring-modulated struck glass in a tight bandpass", PlayMode::poly, triPulse, FilterCore::band,
     1750,.52f,.28f,.33f,19,-2,.50f,.07f,.006f,.30f,1.21f,.14f,.31f,.10f,.06f,.69f,.19f},
    {"Dry Poly Brass", "Compact polysynth brass with independent filter contour", PlayMode::poly, doubleSaw, FilterCore::low24,
     510,.47f,.51f,.54f,0,6,.49f,.12f,.055f,.24f,2.1f,.28f,.29f,.20f,0,0,.06f},
    {"Night Ribbon", "Wide PWM strings with slow negative filter contour", PlayMode::poly, sawPulse, FilterCore::low24,
     835,.44f,.32f,.61f,0,9,.49f,.62f,.58f,1.35f,-.5f,1.1f,.18f,.76f,.03f,0,.37f},
    {"Three Satellites", "Slow moving fifths with comb resonance and long release", PlayMode::poly, doubleSaw, FilterCore::combPlus,
     640,.38f,.35f,.37f,7,7,.50f,.12f,.68f,1.8f,.59f,1.4f,.14f,.85f,.10f,.22f,.31f},
    {"Noise Chapel", "Rising wide noise and triangle through moving dual peaks", PlayMode::poly, triPulse, FilterCore::dual,
     610,.56f,.36f,.25f,0,11,.39f,.35f,.88f,1.9f,.93f,2.15f,.11f,1.12f,.46f,.11f,.52f}
}};
}

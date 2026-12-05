#pragma once
#include "ModMatrix.h"

namespace bliss
{
struct ResponsePatch
{
    const char* name;
    const char* description;
    int base;
    std::array<LfoSettings, 2> lfos;
    std::array<float, 4> envelope;
    TrackingInput input;
    std::array<float, trackingPoints> curve;
    std::array<ModRoute, 6> routes;
};

using S = ModSource;
using D = ModTarget;
using W = LfoWave;
using T = TrackingInput;

inline constexpr std::array<ResponsePatch, 8> responsePatches {{
    {"Touch Alloy", "Soft keys turn metallic with velocity; holding the key slowly pans the voice", 12,
     {{{.19f,W::sine},{.48f,W::triangle}}}, {.73f,1.05f,.66f,.55f}, T::velocity, {-.04f,.00f,.04f,.28f,.95f},
     {{{S::tracking,D::ring,.86f},{S::velocity,D::cutoff,.22f},{S::env3,D::pan,.29f},{S::lfo2,D::pulse,.13f},
       {S::wheel,D::noise,.34f},{S::pressure,D::resonance,.31f}}}},
    {"Paper Bloom", "Bright attack from the filter envelope, then a soft noise halo from Env 3", 15,
     {{{.23f,W::sine},{.077f,W::triangle}}}, {1.8f,.9f,.77f,1.25f}, T::key, {-.30f,-.2f,.0f,.19f,.6f},
     {{{S::env3,D::noise,.69f},{S::lfo1,D::pulse,.20f},{S::lfo2,D::pan,.33f},{S::tracking,D::cutoff,.29f},
       {S::velocity,D::level,.16f},{S::pressure,D::ring,.55f}}}},
    {"Torque Lane", "Mono bass with an Env 3 edge and a stepped LFO that moves the second oscillator", 5,
     {{{2.6f,W::hold},{.57f,W::triangle}}}, {.009f,.095f,.07f,.13f}, T::velocity, {-.24f,-.1f,0.0f,.22f,.64f},
     {{{S::lfo1,D::pitchB,.080f},{S::env3,D::cutoff,.51f},{S::tracking,D::resonance,.36f},{S::lfo2,D::pulse,.13f},
       {S::wheel,D::ring,.46f},{S::pressure,D::cutoff,.23f}}}},
    {"Prism Steps", "Pendel-Arp with stepped pan and a separate, slower filter rate", 2,
     {{{4.9f,W::hold},{.61f,W::sine}}}, {.024f,.14f,.23f,.22f}, T::key, {-.24f,-.36f,.2f,.35f,.86f},
     {{{S::lfo1,D::pan,.51f},{S::lfo2,D::cutoff,.40f},{S::tracking,D::ring,.39f},{S::env3,D::balance,.37f},
       {S::pressure,D::noise,.41f},{S::wheel,D::resonance,.42f}}}},
    {"Comb Cartography", "The comb opens differently across the keyboard while Env 3 raises feedback", 16,
     {{{.13f,W::sine},{.87f,W::triangle}}}, {1.2f,1.4f,.70f,.89f}, T::key, {-.9f,-.24f,.18f,.45f,.86f},
     {{{S::tracking,D::combPitch,.59f},{S::env3,D::feedback,.35f},{S::lfo1,D::cutoff,.30f},{S::lfo2,D::pan,.33f},
       {S::wheel,D::combPitch,.42f},{S::pressure,D::feedback,.27f}}}},
    {"Velvet Phase", "Warm poly brass that opens with pressure and moves separately in width and pitch", 14,
     {{{.34f,W::saw},{1.6f,W::sine}}}, {.28f,.40f,.48f,.44f}, T::velocity, {-.2f,-.04f,.0f,.15f,.7f},
     {{{S::tracking,D::cutoff,.33f},{S::pressure,D::cutoff,.47f},{S::lfo1,D::balance,.33f},{S::lfo2,D::pitchB,.023f},
       {S::env3,D::pulse,.27f},{S::wheel,D::ring,.32f}}}},
    {"Radio Hand", "Slow noise-led pad; the mod wheel has a curved response through the tracking generator", 17,
     {{{.12f,W::triangle},{.29f,W::sine}}}, {1.1f,.68f,.60f,1.08f}, T::wheel, {-.32f,-.30f,-.1f,.44f,.98f},
     {{{S::tracking,D::cutoff,.46f},{S::tracking,D::noise,.47f},{S::env3,D::pan,.34f},{S::lfo1,D::ring,.24f},
       {S::lfo2,D::balance,.26f},{S::pressure,D::resonance,.28f}}}},
    {"Little Thunder", "Hard hits add strike; a slow independent envelope pulls the pulse into a square", 13,
     {{{.49f,W::sine},{.19f,W::triangle}}}, {.29f,.42f,.55f,.52f}, T::velocity, {-.42f,-.2f,.03f,.28f,.85f},
     {{{S::tracking,D::noise,.43f},{S::tracking,D::ring,.43f},{S::env3,D::pulse,.29f},{S::lfo1,D::cutoff,.20f},
       {S::lfo2,D::pan,.26f},{S::pressure,D::level,.28f}}}}
}};
}

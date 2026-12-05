#pragma once
#include "Engine.h"

namespace bliss
{
struct ChordMap
{
    const char* name;
    const char* lesson;
    std::array<Chord, 4> voicings;
    std::array<int, 4> order;
    bool bass;
    std::array<int, 2> roots;
    std::array<const char*, 2> qualities;
};

inline constexpr std::array<ChordMap, 6> chordMaps {{
    {"Jungle / Parallel m9", "m9 = 1 b3 5 b7 9 | Move the whole sample shape by +3 semitones.",
      {{{0,7,14,15,22},{3,10,17,18,25},{0,7,14,15,22},{3,10,17,18,25}}}, {0,0,1,1}, true, {0,3}, {"m9","m9"}},
    {"Jungle / Open maj7", "maj7 = 1 3 5 7 | Open spacing, then transpose the shape down 2.",
      {{{0,7,16,23,24},{-2,5,14,21,22},{0,7,16,23,24},{-2,5,14,21,22}}}, {0,0,0,1}, true, {0,-2}, {"maj7","maj7"}},
    {"UKG / Organ m9", "m9 = 1 b3 5 b7 9 | i9 to iv9. Two notes stay, two fall a whole step.",
      {{{0,3,7,10,14},{5,3,7,8,12},{0,3,7,10,14},{5,3,7,8,12}}}, {0,0,0,1}, false, {0,5}, {"m9","m9"}},
    {"UKG / 9 to 11", "m9 to m11 (no 9) | A new top note turns the same bass into an answer.",
      {{{0,3,7,10,14},{0,3,7,10,17},{0,3,7,10,14},{0,3,7,10,17}}}, {0,0,0,1}, false, {0,0}, {"m9","m11 (no 9)"}},
    {"House / One semitone", "m7 to m6 | Keep the bass. The top note falls by a semitone.",
      {{{0,3,7,12,22},{0,3,7,12,21},{0,3,7,12,22},{0,3,7,12,21}}}, {0,0,0,1}, true, {0,0}, {"m7","m6"}},
    {"Prog / Pedal add9", "m(add9) to sus4(add9) | Bass and ninth stay. The third rises to the fourth.",
      {{{0,7,12,15,26},{0,7,12,17,26},{0,7,12,15,26},{0,7,12,17,26}}}, {0,0,1,0}, true, {0,0}, {"m(add9)","sus4(add9)"}}
}};
}


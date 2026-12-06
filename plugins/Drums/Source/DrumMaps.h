#pragma once

#include <array>
#include <vector>

// Drum maps: which incoming MIDI note plays which Drums instrument. Drums' own notes are General MIDI plus the
// kit's extras (CrocellKit: 35/36 kick L/R, 37 side stick, 38 snare, 39 snare rest, 40 rim shot, 41/43 floor toms,
// 47/48 toms, 42 closed / 44 pedal / 46 open / 73 pedal splash / 78 loose / 80 half-open hi-hat, 49/56 crash L
// (choked), 57/75 crash R (choked), 59 crash R extra, 51 ride, 53 bell, 52/54 china R/L, 55/58 splash L/R).
// Presets for MIDI written for other drum plugins, from the makers' published note maps:
//   MT Power Drum Kit 2: the official drum map file (powerdrumkit.com, Mixcraft map).
//   Steven Slate Drums 5: the SSD5 note names published with the SSD5.5 Free REAPER template (reaper.blog).
//   Superior Drummer 3: the note names of an SD3 install (its MIDI mapping, exported as REAPER note names). SD3's
//   cymbals by number: 2 crash (49), 4 crash (57), 3 splash (55), 5 china (52), 1 extra crash; 3 rack toms, the
//   third plays Tom 2. Brush and swirl strokes and the hi-hat trigger notes play nothing.
namespace DrumMaps
{
    using Map = std::array<int, 128>;   // incoming note -> Drums note, -1 = ignored

    struct Preset
    {
        const char* name;
        bool identity;                                   // every note plays as itself
        std::vector<std::pair<int, int>> notes;          // otherwise: incoming -> Drums
    };

    inline const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> list {
            { "Drums / General MIDI", true, {} },
            { "MT Power Drum Kit 2", false, {
                { 35, 35 }, { 36, 36 }, { 37, 37 }, { 38, 38 }, { 39, 38 }, { 40, 38 },
                { 41, 43 }, { 43, 43 }, { 45, 47 }, { 47, 47 }, { 48, 48 }, { 50, 48 },
                { 42, 42 }, { 44, 80 }, { 46, 46 }, { 60, 46 }, { 61, 80 }, { 62, 42 }, { 63, 42 }, { 65, 44 },
                { 49, 49 }, { 57, 57 }, { 58, 75 }, { 51, 51 }, { 53, 53 }, { 52, 52 }, { 55, 55 } } },
            { "Steven Slate Drums 5", false, {
                { 36, 36 }, { 35, 35 },
                { 38, 38 }, { 34, 38 }, { 21, 38 }, { 37, 37 }, { 39, 37 }, { 40, 40 }, { 33, 40 },
                { 48, 48 }, { 19, 48 }, { 47, 47 }, { 17, 47 }, { 43, 43 }, { 14, 43 }, { 41, 41 }, { 12, 41 },
                { 42, 42 }, { 60, 42 }, { 61, 42 }, { 66, 42 }, { 67, 42 }, { 22, 42 }, { 62, 78 }, { 68, 78 },
                { 63, 80 }, { 69, 80 }, { 64, 46 }, { 65, 46 }, { 70, 46 }, { 71, 46 }, { 44, 44 }, { 72, 44 },
                { 73, 73 },
                { 51, 51 }, { 52, 51 }, { 59, 51 }, { 58, 51 }, { 53, 53 },
                { 55, 49 }, { 91, 49 }, { 54, 56 }, { 57, 57 }, { 92, 57 }, { 56, 75 },
                { 31, 52 }, { 93, 52 }, { 32, 52 }, { 50, 55 }, { 90, 55 }, { 49, 55 } } },
            { "Superior Drummer 3", false, {
                { 34, 36 }, { 35, 36 }, { 36, 36 },
                { 38, 38 }, { 33, 38 }, { 125, 38 }, { 39, 38 }, { 69, 38 }, { 70, 38 }, { 6, 38 }, { 68, 39 },
                { 40, 40 }, { 37, 37 }, { 76, 37 }, { 71, 37 }, { 1, 37 }, { 2, 37 }, { 3, 37 }, { 4, 37 }, { 5, 37 },
                { 48, 48 }, { 82, 48 }, { 81, 48 }, { 47, 47 }, { 80, 47 }, { 79, 47 }, { 45, 47 }, { 78, 47 }, { 77, 47 },
                { 43, 43 }, { 75, 43 }, { 74, 43 }, { 41, 41 }, { 73, 41 }, { 72, 41 },
                { 42, 42 }, { 61, 42 }, { 11, 42 }, { 22, 42 }, { 119, 42 }, { 62, 42 }, { 63, 42 },
                { 44, 44 }, { 21, 44 }, { 10, 44 }, { 23, 73 },
                { 64, 80 }, { 24, 80 }, { 25, 80 }, { 12, 80 }, { 13, 80 }, { 14, 80 }, { 120, 80 }, { 121, 80 }, { 122, 80 },
                { 46, 46 }, { 26, 46 }, { 60, 46 }, { 15, 46 }, { 16, 46 }, { 17, 46 }, { 123, 46 }, { 124, 46 },
                { 51, 51 }, { 113, 51 }, { 116, 51 }, { 59, 51 }, { 30, 51 }, { 115, 51 }, { 118, 51 },
                { 53, 53 }, { 114, 53 }, { 117, 53 },
                { 49, 49 }, { 28, 49 }, { 89, 49 }, { 90, 49 }, { 91, 49 }, { 92, 49 }, { 93, 49 }, { 50, 56 }, { 94, 56 },
                { 57, 57 }, { 31, 57 }, { 101, 57 }, { 102, 57 }, { 103, 57 }, { 104, 57 }, { 105, 57 }, { 108, 57 },
                { 58, 75 }, { 106, 75 },
                { 55, 55 }, { 29, 55 }, { 96, 55 }, { 97, 55 }, { 98, 55 }, { 99, 55 }, { 100, 55 }, { 56, 55 }, { 95, 55 },
                { 52, 52 }, { 32, 52 }, { 109, 52 }, { 110, 52 }, { 111, 52 }, { 112, 52 }, { 54, 52 }, { 107, 52 },
                { 27, 59 }, { 84, 59 }, { 85, 59 }, { 86, 59 }, { 87, 59 }, { 88, 59 }, { 83, 59 } } },
        };
        return list;
    }

    inline Map fromPreset (const Preset& p)
    {
        Map m;
        for (int i = 0; i < 128; ++i)
            m[(size_t) i] = p.identity ? i : -1;
        for (auto [in, out] : p.notes)
            m[(size_t) in] = out;
        return m;
    }

    // The note to send for a Drums note under a map (for MIDI export): the incoming note that plays it, the note
    // itself if it plays itself, else the lowest one; -1 if nothing plays it
    inline int noteFor (const Map& m, int drumsNote)
    {
        if (m[(size_t) drumsNote] == drumsNote)
            return drumsNote;
        for (int i = 0; i < 128; ++i)
            if (m[(size_t) i] == drumsNote)
                return i;
        return -1;
    }
}

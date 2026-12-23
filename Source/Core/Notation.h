#pragma once

#include "Model.h"

namespace daw::notation
{
// The notes of a MIDI clip written as a score: two staves (treble from middle C up, bass below), bars of the project's time signature,
// rhythm quantized to sixteenths, thirty-seconds and triplet eighths (beat by beat), note values split with ties where they must be, rests filled in.
// A tick is 1/192 of a whole note (a quarter is 48, a sixteenth 12, a thirty-second 6, a triplet eighth 16).
constexpr int wholeTick = 192;

struct Head
{
    int midi = 60;
    int step = 0;            // diatonic steps above C0 (C4 = 28): where the head sits on the staff
    int accidental = 0;      // drawn before the head: 0 none, -2..2 flats and sharps, 9 natural
    bool tie = false;        // tied to the same note in the next event
    NoteFx fx;               // how it is played (bends, slides ...), drawn in the tab
    int string = 0, fret = 0; // where it is played (see Core/Tab.h): string 1 is the lowest; 0 until the tab has found one. A fingering that came with the notes (Note::string) is kept
};

struct Event
{
    int onset = 0;           // ticks from the start of the bar
    int length = 12;         // ticks that it takes
    int type = 4;            // the note value: 0 whole, 1 half, 2 quarter, 3 eighth, 4 sixteenth, 5 thirty-second
    int dots = 0;
    bool rest = false;
    bool wholeBar = false;   // a rest for the whole bar, whatever the length of the bar
    int tuplet = 0;          // events of one triplet share a number (0: not in one)
    int beam = 0;            // events of one beamed group share a number (0: none)
    std::vector<Head> heads; // low to high
};

struct Bar
{
    int number = 1;
    double start = 0.0, end = 0.0;   // seconds
    int num = 4, den = 4;
    bool showSignature = false;      // the time signature is written at the start of this bar
    std::vector<Event> staff[2];     // 0 treble, 1 bass
};

struct Score
{
    int fifths = 0;                  // the key signature: sharps when positive, flats when negative
    std::vector<Bar> bars;
};

// singleStaff: all the notes on the first staff (for a tab)
Score build (const Project&, const Clip&, bool singleStaff = false);

// Exposed for the checks
int fifthsFor (const std::vector<std::pair<int, double>>& pitchesWithWeight);
void spell (int midi, int fifths, int& step, int& alter);
}

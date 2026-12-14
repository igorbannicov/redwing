#pragma once

#include "../../Shared/Common.h"
#include <cstring>

// Built-in grooves (our own patterns), grouped by style. Notes are General MIDI drum notes, which the kits'
// midimaps follow: 36/35 kick (right/left pedal), 38 snare, 37 side stick, 42 closed / 46 open / 44 pedal hi-hat,
// 51 ride, 53 ride bell, 49/57 crash, 52 china, 55 splash, 48/47 toms, 43/41 floor toms.
// Each line is one note over the whole pattern (one or two bars), a character per step:
// '.' rest, 'X' accent, 'x' normal, 'o' soft, 'g' ghost.
// New grooves go to the end of the whole list: the parameter stores the index in it.
namespace Grooves
{
    struct Groove
    {
        const char* category;
        const char* name;
        int stepsPerQuarter;                 // 4 = 16ths, 3 = triplets, 2 = 8ths
        int barSteps;                        // steps in one bar (the pattern may be two bars)
        std::vector<std::pair<int, const char*>> lines;

        int steps() const { return (int) std::strlen (lines.front().second); }
    };

    inline const std::vector<Groove>& all()
    {
        static const std::vector<Groove> list {
            // ROCK
            { "Rock", "Basic", 4, 16, { { 42, "X.x.X.x.X.x.X.x." }, { 38, "....X.......X..." }, { 36, "x.......x.x....." } } },
            { "Rock", "Push", 4, 16, { { 42, "X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x." }, { 38, "....X.......X.......X.......X..." },
                                       { 36, "x.......x.x.....x.....x.x.x...x." } } },
            { "Rock", "16ths", 4, 16, { { 42, "xoxoxoxoxoxoxoxo" }, { 38, "....X.......X..." }, { 36, "x......xx.x....." } } },
            { "Rock", "Ride", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 44, "....x.......x..." }, { 38, "....X.......X..." },
                                       { 36, "x.....x.x.....x." } } },
            { "Rock", "Half-Time", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "........X......." }, { 36, "x.....x...x.x..." } } },
            { "Rock", "Open Hats", 4, 16, { { 42, "x...x...x...x..." }, { 46, "..x...x...x...x." }, { 38, "....X.......X..." },
                                            { 36, "x.....x.x......." } } },
            { "Rock", "Floor Tom", 4, 16, { { 43, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.......x.x....." } } },
            { "Rock", "Ghost Notes", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X..g.g..X..g" }, { 36, "x.....x...x....." } } },

            // METAL
            { "Metal", "Gallop", 4, 16, { { 51, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x..xx..xx..xx..x" },
                                          { 35, "..x...x...x...x." } } },
            { "Metal", "Reverse Gallop", 4, 16, { { 51, "x...x...x...x..." }, { 38, "....X.......X..." },
                                                  { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x...x...x...x.." } } },
            { "Metal", "Double Kick", 4, 16, { { 49, "X.......x......." }, { 51, "....x.......x..." }, { 38, "....X.......X..." },
                                               { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Double Kick Half", 4, 16, { { 52, "X.......X......." }, { 38, "........X......." },
                                                         { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Thrash", 4, 16, { { 49, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x...x...x...x..." } } },
            { "Metal", "Blast Beat", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, ".x.x.x.x.x.x.x.x" }, { 36, "x.x.x.x.x.x.x.x." } } },
            { "Metal", "Hammer Blast", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "x.x.x.x.x.x.x.x." }, { 36, "x.x.x.x.x.x.x.x." } } },
            { "Metal", "Bomb Blast", 4, 16, { { 49, "X...x...x...x..." }, { 38, "x.x.x.x.x.x.x.x." }, { 36, "x.x.x.x.x.x.x.x." },
                                              { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Breakdown", 4, 16, { { 52, "X.......X......." }, { 38, "........X......." }, { 36, "x..x..x...x.x..." },
                                             { 35, "...........x...." } } },
            { "Metal", "Syncopated Chug", 4, 16, { { 52, "X...............X..............." },
                                                   { 51, "....x.......x.......x.......x..." },
                                                   { 38, "........X...............X......." },
                                                   { 36, "x..x..x...x.x..xx..x..x.x..x.x.." } } },

            // PUNK
            { "Punk", "D-Beat", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.....x.x.....x." } } },
            { "Punk", "Skank", 4, 16, { { 51, "x...x...x...x..." }, { 38, "..X...X...X...X." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Fast 8ths", 4, 16, { { 46, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Pop-Punk", 4, 16, { { 42, "X.x.X.x.X.x.X.x." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x...x." } } },
            { "Punk", "Two-Step", 4, 16, { { 46, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.....x...x....." } } },
            { "Punk", "Hardcore Breakdown", 4, 16, { { 52, "X...X...X...X..." }, { 38, "........X......." },
                                                     { 36, "x...x...x...x..." } } },

            // INDUSTRIAL
            { "Industrial", "Four on the Floor", 4, 16, { { 42, "x...x...x...x..." }, { 46, "..x...x...x...x." },
                                                          { 38, "....X.......X..." }, { 36, "X...X...X...X..." } } },
            { "Industrial", "Machine", 4, 16, { { 42, "xoxoxoxoxoxoxoxo" }, { 38, "....X.......X..." }, { 36, "X...X...X...X..." } } },
            { "Industrial", "March", 4, 16, { { 38, "....X..x....X.X.....X..x....XxXx" },
                                              { 36, "x...x...x...x...x...x...x...x..." },
                                              { 43, "................x.......x......." } } },
            { "Industrial", "Stomp", 4, 16, { { 52, "X..............." }, { 43, "..x.......x...x." }, { 38, "....X.......X..." },
                                              { 36, "X.....X.X......." } } },
            { "Industrial", "Tribal Toms", 4, 16, { { 43, "x..x..x........." }, { 41, ".........x..x..." }, { 48, "..............x." },
                                                    { 38, "....X.......X..." }, { 36, "x...x...x...x..." } } },
            { "Industrial", "Pounding Toms", 4, 16, { { 43, "x.x.x.x.x.x.x.x." }, { 41, "..x...x...x...x." },
                                                      { 38, "....X.......X..." }, { 36, "x...x...x...x..." } } },
            { "Industrial", "Half-Time", 4, 16, { { 46, "..x...x...x...x." }, { 38, "........X......." }, { 36, "x.....x...x....." } } },

            // SHUFFLE
            { "Shuffle", "Shuffle", 3, 12, { { 42, "x.xx.xx.xx.x" }, { 38, "...X.g...X.g" }, { 36, "x.....x....." } } },
            { "Shuffle", "Half-Time Shuffle", 3, 12, { { 42, "x.xx.xx.xx.x" }, { 38, "..g..gX.g..g" }, { 36, "x.......x..." } } },
            { "Shuffle", "Ride Shuffle", 3, 12, { { 51, "x.xx.xx.xx.x" }, { 38, "...X.....X.." }, { 36, "x..x..x..x.." } } },
            { "Shuffle", "Swing", 3, 12, { { 51, "x..x.xx..x.x" }, { 44, "...x.....x.." }, { 38, "........g..." },
                                           { 36, "o.....o....." } } },
            { "Shuffle", "Train", 3, 12, { { 38, "Xgxxgxxgxxgx" }, { 36, "x.....x....." } } },

            // FUNK
            { "Funk", "16ths", 4, 16, { { 42, "xoxoxoxoxoxoxoxo" }, { 38, "....X..g.g..X..g" }, { 36, "x.x.......x..x.." } } },
            { "Funk", "Disco", 4, 16, { { 42, "x.o.x.o.x.o.x.o." }, { 46, "..x...x...x...x." }, { 38, "....X.......X..." },
                                        { 36, "X...X...X...X..." } } },
            { "Funk", "Linear", 4, 16, { { 42, "x..x..x...x..x.." }, { 38, "....X.....g.X..." }, { 36, "x.x..x..x......x" } } },
            { "Funk", "Boom Bap", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x......x..x....." } } },
            { "Funk", "Open Hat Funk", 4, 16, { { 42, "x.x.x.x.x.x.x..." }, { 46, "..............x." }, { 38, "....X..g....X..." },
                                                { 36, "x..x......x.x..." } } },

            // ODD METERS
            { "Odd", "7/8", 4, 14, { { 42, "x.x.x.x.x.x.x." }, { 38, "....X.....X..." }, { 36, "x.....x..x...." } } },
            { "Odd", "5/4", 4, 20, { { 42, "x.x.x.x.x.x.x.x.x.x." }, { 38, "....X.......X......." }, { 36, "x.......x.x.....x..." } } },
            { "Odd", "5/8", 4, 10, { { 42, "x.x.x.x.x." }, { 38, "......X..." }, { 36, "x...x....." } } },
            { "Odd", "9/8", 4, 18, { { 42, "x.x.x.x.x.x.x.x.x." }, { 38, "....X.......X....." }, { 36, "x.......x.....x..." } } },
            { "Odd", "7/4", 4, 28, { { 51, "x.x.x.x.x.x.x.x.x.x.x.x.x.x." }, { 38, "....X.......X.......X......." },
                                     { 36, "x.......x.x.....x.......x..." } } },

            // BALLAD
            { "Ballad", "6/8", 2, 6, { { 42, "xooxooxooxoo" }, { 38, "...X.....X.." }, { 36, "x.....x..x.." } } },
            { "Ballad", "12/8 Slow Blues", 3, 12, { { 42, "xooxooxooxoo" }, { 38, "...X.....X.." }, { 36, "x.....x....." } } },
            { "Ballad", "Side Stick", 4, 16, { { 42, "o.o.o.o.o.o.o.o." }, { 37, "....x.......x..." }, { 36, "x.......x.x....." } } },
            { "Ballad", "Ride", 4, 16, { { 51, "x...x...x...x..." }, { 38, "....x.......x..." }, { 36, "x.......x......." } } },

            // METAL, more
            { "Metal", "Chug 8ths", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x...x." } } },
            { "Metal", "Chug 16ths", 4, 16, { { 51, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "xxx.x.xxxxx.x.x." } } },
            { "Metal", "NWOBHM Ride", 4, 16, { { 53, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.....x.x.x....." } } },
            { "Metal", "Maiden Gallop", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.xxx.xxx.xxx.xx" } } },
            { "Metal", "Power Metal", 4, 16,
              { { 51, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Speed Metal", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x...xx..x...xx.." } } },
            { "Metal", "Thrash Ride", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x...x..xx...x..x" } } },
            { "Metal", "Thrash Gallop", 4, 16, { { 52, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x..xx..xx..xx..x" } } },
            { "Metal", "Bay Area", 4, 16,
              { { 42, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." }, { 38, "....X.......X.......X..X.X..X..." }, { 36, "x.x.....xx......x.x.....x.....xx" } } },
            { "Metal", "Groove Metal", 4, 16,
              { { 52, "x...x...x...x...x...x...x...x..." }, { 38, "....X.......X.......X.......X..." }, { 36, "x..x....x.xx....x..x....x.xx..x." } } },
            { "Metal", "Mid-Tempo Stomp", 4, 16,
              { { 42, "x...x...x...x..." }, { 46, "..x...x...x...x." }, { 38, "....X.......X..." }, { 36, "x......xx.x....." } } },
            { "Metal", "Doom", 4, 16,
              { { 49, "X...............X..............." }, { 51, "....x...x...x.......x...x...x..." }, { 38, "........X...............X......." }, { 36, "x.............x.x.........x....." } } },
            { "Metal", "Sludge", 4, 16,
              { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 43, "..x.......x...x." }, { 36, "x.....x....x...." } } },
            { "Metal", "Stoner", 4, 16, { { 53, "x...x...x...x..." }, { 38, "....X..g....X.g." }, { 36, "x.x....x..x..x.." } } },
            { "Metal", "Melodeath", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "xxxx.xx.xxxx.xx." } } },
            { "Metal", "Death Roll", 4, 16,
              { { 52, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Gravity Blast", 4, 16, { { 51, "x...x...x...x..." }, { 38, "xxxxxxxxxxxxxxxx" }, { 36, "x.x.x.x.x.x.x.x." } } },
            { "Metal", "Traditional Blast", 4, 16,
              { { 51, "x.x.x.x.x.x.x.x." }, { 38, ".x.x.x.x.x.x.x.x" }, { 36, "x.x.x.x.x.x.x.x." }, { 44, "x...x...x...x..." } } },
            { "Metal", "Black Metal", 4, 16,
              { { 57, "x...x...x...x..." }, { 38, ".x.x.x.x.x.x.x.x" }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Black Atmosphere", 4, 16,
              { { 51, "x.x.x.x.x.x.x.x." }, { 38, "........X......." }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metal", "Toms Intro", 4, 16,
              { { 43, "x.xx..x.x.xx...." }, { 41, "....x........x.." }, { 48, "..............x." }, { 36, "x...x...x...x..." } } },
            { "Metal", "War Toms", 4, 16,
              { { 43, "x.x...x.x.x....." }, { 41, "....x.......x.x." }, { 38, "............X..." }, { 36, "x..x..x.x..x..x." } } },
            { "Metal", "Half-Time Chug", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "........X......." }, { 36, "x.xx..x...xx.x.." } } },
            { "Metal", "Triplet Gallop", 3, 12, { { 51, "x..x..x..x.." }, { 38, "...X.....X.." }, { 36, "x.xx.xx.xx.x" } } },
            { "Metal", "Triplet Double", 3, 12, { { 52, "x..x..x..x.." }, { 38, "...X.....X.." }, { 36, "x.xx.xx.xx.x" }, { 35, ".x..x..x..x." } } },
            { "Metal", "12/8 Heavy", 3, 12, { { 42, "x.xx.xx.xx.x" }, { 38, "......X....." }, { 36, "x....x.....x" } } },
            { "Metal", "Progressive 7/8", 4, 14, { { 51, "x.x.x.x.x.x.x." }, { 38, "....X.....X..." }, { 36, "xx....x.xx..x." } } },
            { "Metal", "Progressive 5/4", 4, 20,
              { { 52, "x...x...x...x...x..." }, { 38, "....X.......X......." }, { 36, "x.xx....x.xx....x.x." } } },
            { "Metal", "Ballad Build", 4, 16,
              { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 43, "..............xx" }, { 36, "x.......x.x....." } } },
            { "Metal", "Crash Ride", 4, 16, { { 49, "X...X...X...X..." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x...x." } } },
            { "Metal", "Ending Hits", 4, 16, { { 49, "X.....X.....X..." }, { 38, "X.....X.....X..." }, { 36, "X.....X.....X..." } } },

            // METALCORE, more
            { "Metalcore", "Breakdown 1", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "xx....x....xx..." } } },
            { "Metalcore", "Breakdown 2", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x..x..x....x..x." } } },
            { "Metalcore", "Breakdown 3", 4, 16,
              { { 52, "x...x...x...x...x...x...x...x..." }, { 38, "........X...............X......." }, { 36, "x.....xx..x.....x..x..x.....xxxx" } } },
            { "Metalcore", "Breakdown 3-3-2", 4, 16, { { 57, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x..x..x.x..x..x." } } },
            { "Metalcore", "Breakdown Sparse", 4, 16, { { 52, "X.......X......." }, { 38, "........X......." }, { 36, "x.........x....." } } },
            { "Metalcore", "Breakdown Triplet", 3, 12, { { 52, "x..x..x..x.." }, { 38, "......X....." }, { 36, "xxx......xxx" } } },
            { "Metalcore", "Breakdown Bursts", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "xxxx......xxxx.." } } },
            { "Metalcore", "Breakdown Stops", 4, 16, { { 49, "X.....X........." }, { 38, "........X......." }, { 36, "X.....X.......xx" } } },
            { "Metalcore", "Slam", 4, 16, { { 52, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x..x......xx...." } } },
            { "Metalcore", "Beatdown", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x.x.......x.x.x." } } },
            { "Metalcore", "Djent", 4, 16,
              { { 52, "x...x...x...x...x...x...x...x..." }, { 38, "........X...............X......." }, { 36, "x..x.x..x..x.x..x.x..x.x.x..x.x." } } },
            { "Metalcore", "Djent Syncopated", 4, 16,
              { { 57, "x...x...x...x...x...x...x...x..." }, { 38, "........X...............X......." }, { 36, "xx.x...x.xx...x..x.xx...x.x..xx." } } },
            { "Metalcore", "Polyrhythm", 4, 16,
              { { 52, "x...x...x...x...x...x...x...x..." }, { 38, "........X...............X......." }, { 36, "x..x..x..x..x..x..x..x..x..x..x." } } },
            { "Metalcore", "Verse Groove", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.x.......xx..x." } } },
            { "Metalcore", "Verse Syncopated", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X..g.g..X..." }, { 36, "x..x......x..x.." } } },
            { "Metalcore", "Chorus Open", 4, 16, { { 46, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x...x." } } },
            { "Metalcore", "Chorus Crash", 4, 16, { { 49, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.....x.x.x....." } } },
            { "Metalcore", "Chorus Ride Bell", 4, 16, { { 53, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x..x..x...x..x.." } } },
            { "Metalcore", "Chorus Double", 4, 16,
              { { 49, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".x.x.x.x.x.x.x.x" } } },
            { "Metalcore", "Two-Step", 4, 16, { { 52, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.....x...x....." } } },
            { "Metalcore", "Two-Step Bounce", 4, 16, { { 46, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x......x..x....x" } } },
            { "Metalcore", "Mosh Part", 4, 16, { { 52, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x...x.xxx...x.xx" } } },
            { "Metalcore", "Circle Pit", 4, 16, { { 57, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x...x...x...x.x." } } },
            { "Metalcore", "Melodic Drive", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "xx..x...xx..x..." } } },
            { "Metalcore", "Half-Time Chorus", 4, 16, { { 49, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x.x...x...x.x..." } } },
            { "Metalcore", "Half-Time 16ths", 4, 16, { { 42, "xoxoxoxoxoxoxoxo" }, { 38, "........X......." }, { 36, "x.....x....x..x." } } },
            { "Metalcore", "Intro Toms", 4, 16,
              { { 43, "x..x..x...x.x..." }, { 41, "........x......." }, { 38, "........X......." }, { 36, "x.......x......." } } },
            { "Metalcore", "Build-Up", 4, 16, { { 38, "o...o...o.o.o.o.x.x.x.x.XxXxXXXX" }, { 36, "x...x...x...x...x...x...x...x..." } } },
            { "Metalcore", "Build-Up Kicks", 4, 16, { { 49, "x...x...x...x..." }, { 36, "x.x.x.x.xxxxxxxx" } } },
            { "Metalcore", "Blast Burst", 4, 16,
              { { 51, "x.x.x.x.x.x.x.x.x...x...x...x..." }, { 38, ".x.x.x.x.x.x.x.x........X......." }, { 36, "x.x.x.x.x.x.x.x.x..x..x...x.x..." } } },
            { "Metalcore", "Kick Rolls", 4, 16,
              { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x.x.x.x.x.x.x.x." }, { 35, ".......x.x.x.x.x" } } },
            { "Metalcore", "Gallop Breakdown", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x.xx..x.xx..x.xx" } } },
            { "Metalcore", "Clean Section", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....x.......x..." }, { 36, "x.........x....." } } },
            { "Metalcore", "Electro Drop", 4, 16, { { 46, "..x...x...x...x." }, { 38, "....X.......X..." }, { 36, "X...X...X...X..." } } },
            { "Metalcore", "Nu Bounce", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..g" }, { 36, "x.x....x..x....x" } } },
            { "Metalcore", "Odd Breakdown 7/8", 4, 14, { { 52, "x...x...x...x." }, { 38, "........X....." }, { 36, "xx..x......x.x" } } },

            // PUNK, more
            { "Punk", "'77 Eighths", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.......x.x....." } } },
            { "Punk", "Ramones", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.x.....x.x....." } } },
            { "Punk", "Garage", 4, 16, { { 46, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x......xx......." } } },
            { "Punk", "Street Punk", 4, 16, { { 49, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x....." } } },
            { "Punk", "Oi Stomp", 4, 16,
              { { 46, "x...x...x...x..." }, { 38, "....X.......X..." }, { 43, "..x...x...x...x." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Oi Chant", 4, 16, { { 43, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x.....x.x....." } } },
            { "Punk", "D-Beat Crash", 4, 16, { { 49, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.....x.x.....x." } } },
            { "Punk", "D-Beat Open", 4, 16, { { 46, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x..x..x.x..x..x." } } },
            { "Punk", "D-Beat Toms", 4, 16, { { 43, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.....x.x.....x." } } },
            { "Punk", "Crust", 4, 16,
              { { 52, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.....x.x.....x." }, { 35, ".......x.......x" } } },
            { "Punk", "Skate Beat", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x..x....x..x...." } } },
            { "Punk", "Skate Beat Ride", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X." }, { 36, "x....x..x....x.." } } },
            { "Punk", "Skate Syncopated", 4, 16,
              { { 42, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." }, { 38, "..X...X...X...X...X...X...X...X." }, { 36, "x...x..xx...x...x..xx....x..x..x" } } },
            { "Punk", "Fat Wreck", 4, 16, { { 53, "x...x...x...x..." }, { 38, "..X...X...X...X." }, { 36, "x...x.x.x...x.x." } } },
            { "Punk", "Hardcore Fast", 4, 16, { { 49, "x...x...x...x..." }, { 38, "..X...X...X...X." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Hardcore Stomp", 4, 16, { { 52, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x.....x.x...x." } } },
            { "Punk", "Hardcore Mosh", 4, 16, { { 52, "x...x...x...x..." }, { 38, "........X......." }, { 36, "x.x...x...x.x.x." } } },
            { "Punk", "Youth Crew", 4, 16, { { 46, "x...x...x...x..." }, { 38, "..X...X...X...X." }, { 36, "x...x...x...x..x" } } },
            { "Punk", "Powerviolence", 4, 16, { { 49, "x.x.x.x.x.x.x.x." }, { 38, ".x.x.x.x.x.x.x.x" }, { 36, "x.x.x.x.x.x.x.x." } } },
            { "Punk", "Pop-Punk Chorus", 4, 16, { { 49, "x...x...x...x..." }, { 38, "....X.......X..." }, { 36, "x.x...x.x.x...x." } } },
            { "Punk", "Pop-Punk Verse", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x......xx......." } } },
            { "Punk", "Pop-Punk Open", 4, 16, { { 46, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x.x....xx.x....." } } },
            { "Punk", "Pop-Punk Bell", 4, 16, { { 53, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X..." }, { 36, "x..x..x.x.x....." } } },
            { "Punk", "Emo Drive", 4, 16, { { 51, "x.x.x.x.x.x.x.x." }, { 38, "....X.......X.gg" }, { 36, "x.x....x..x..x.." } } },
            { "Punk", "Post-Punk", 4, 16, { { 42, "xxxxxxxxxxxxxxxx" }, { 38, "....X.......X..." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Post-Punk Toms", 4, 16, { { 43, "x.x...x.x.x...x." }, { 38, "....X.......X..." }, { 36, "x.......x.x....." } } },
            { "Punk", "Dance Punk", 4, 16,
              { { 42, "x...x...x...x..." }, { 46, "..x...x...x...x." }, { 38, "....X.......X..." }, { 36, "X...X...X..xX..." } } },
            { "Punk", "Ska Punk", 4, 16, { { 42, "..x...x...x...x." }, { 38, "....x.......x..." }, { 36, "x...x...x...x..." } } },
            { "Punk", "Ska Chorus", 4, 16, { { 49, "x...x...x...x..." }, { 38, "..X...X...X...X." }, { 36, "x.....x.x.....x." } } },
            { "Punk", "Reggae Break", 4, 16, { { 42, "x.x.x.x.x.x.x.x." }, { 37, "........X......." }, { 36, "........x......." } } },
            { "Punk", "Psychobilly", 3, 12, { { 51, "x.xx.xx.xx.x" }, { 38, "...X.....X.." }, { 36, "x.....x....." } } },
            { "Punk", "Celtic Punk", 3, 12, { { 49, "x..x..x..x.." }, { 38, "..xX.x..xX.x" }, { 36, "x..x..x..x.." } } },
            { "Punk", "Count-In Toms", 4, 16,
              { { 43, "x.x.x.x........." }, { 48, "........x.x....." }, { 38, "............XxXx" }, { 36, "x...x...x...x..." } } },
        };
        return list;
    }

    inline std::vector<std::string> categories()
    {
        std::vector<std::string> names;
        for (const auto& g : all())
            if (std::find (names.begin(), names.end(), g.category) == names.end())
                names.push_back (g.category);
        return names;
    }

    inline float velocityOf (char c)
    {
        switch (c)
        {
            case 'X': return 0.95f;
            case 'x': return 0.78f;
            case 'o': return 0.55f;
            case 'g': return 0.25f;
            default:  return 0.0f;
        }
    }

    inline const int fillEveryBars[] = { 0, 4, 8 };   // the Groove Fill choices

    template <typename Emit> void step (const Groove& g, int s, int inBar, bool fill, bool crash, Emit&& emit);

    // Every hit of `bars` bars from the start of a cycle, as playback plays them: emit (step from the start, note, velocity)
    template <typename Emit>
    void forBars (const Groove& g, int bars, int fillEvery, Emit&& emit)
    {
        for (int k = 0; k < bars * g.barSteps; ++k)
        {
            const auto bar = k / g.barSteps, inBar = k % g.barSteps;
            step (g, k % g.steps(), inBar, fillEvery > 0 && bar % fillEvery == fillEvery - 1,
                  fillEvery > 0 && bar % fillEvery == 0, [&] (int note, float v) { emit (k, note, v); });
        }
    }

    // What the pattern view shows: the pattern (starting with the cycle's crash) and, with fills on, the fill bar
    inline int displayColumns (const Groove& g, int fillEvery) { return g.steps() + (fillEvery > 0 ? g.barSteps : 0); }

    template <typename Emit>
    void forDisplay (const Groove& g, int fillEvery, Emit&& emit)
    {
        const auto steps = g.steps();
        for (int s = 0; s < steps; ++s)
            step (g, s, s % g.barSteps, false, fillEvery > 0 && s < g.barSteps, [&] (int n, float v) { emit (s, n, v); });
        if (fillEvery > 0)
        {
            const auto fillBarInPattern = (fillEvery - 1) % (steps / g.barSteps);
            for (int j = 0; j < g.barSteps; ++j)
                step (g, fillBarInPattern * g.barSteps + j, j, true, false, [&] (int n, float v) { emit (steps + j, n, v); });
        }
    }

    // A note of an exported loop: when (ticks, 960 per quarter), which note, how hard (1..127)
    struct MidiNote { int tick, note, velocity; };
    constexpr int midiPpq = 960;

    // One cycle for a MIDI file: `fillEvery` bars with fills, else at least 4 bars; notes go through `noteFor`
    // (the drum map; -1 drops the hit). Each note lasts half a step.
    template <typename NoteFor>
    std::vector<MidiNote> toMidiNotes (const Groove& g, int fillEvery, NoteFor&& noteFor)
    {
        const auto patternBars = g.steps() / g.barSteps;
        const auto bars = fillEvery > 0 ? fillEvery : std::max (4, patternBars);
        const auto ticksPerStep = midiPpq / g.stepsPerQuarter;
        std::vector<MidiNote> notes;
        forBars (g, bars, fillEvery, [&] (int k, int note, float v)
        {
            if (const auto out = noteFor (note); out >= 0)
                notes.push_back ({ k * ticksPerStep, out, cx::clamp (1, 127, (int) std::lround (v * 127.0f)) });
        });
        return notes;
    }

    // Standard MIDI file (format 0, channel 10) with the tempo and the groove's time signature
    inline std::string midiFile (const Groove& g, const std::vector<MidiNote>& notes, double bpm)
    {
        const auto ticksPerStep = midiPpq / g.stepsPerQuarter;
        const auto eighths = g.stepsPerQuarter == 2 || g.stepsPerQuarter == 3;
        const auto num = eighths ? g.barSteps : g.barSteps % 4 == 0 ? g.barSteps / 4 : g.barSteps / 2;
        const auto den = eighths || g.barSteps % 4 != 0 ? 8 : 4;

        auto bytes = [] (std::initializer_list<int> list)
        {
            std::string s;
            for (auto b : list)
                s += (char) (unsigned char) b;
            return s;
        };
        struct Event { int tick; int order; std::string data; };
        std::vector<Event> events;
        const auto tempo = (uint32_t) std::lround (60000000.0 / bpm);
        events.push_back ({ 0, 0, bytes ({ 0xff, 0x51, 3, (int) (tempo >> 16) & 0xff, (int) (tempo >> 8) & 0xff, (int) tempo & 0xff }) });
        events.push_back ({ 0, 0, bytes ({ 0xff, 0x58, 4, num, den == 8 ? 3 : 2, 24, 8 }) });
        for (auto& n : notes)
        {
            events.push_back ({ n.tick, 2, bytes ({ 0x99, n.note, n.velocity }) });
            events.push_back ({ n.tick + ticksPerStep / 2, 1, bytes ({ 0x89, n.note, 0 }) });   // offs before ons
        }
        std::stable_sort (events.begin(), events.end(), [] (const Event& a, const Event& b)
                          { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });

        std::string track;
        auto varLen = [&track] (uint32_t v)
        {
            char buf[5];
            int n = 0;
            buf[n++] = (char) (v & 0x7f);
            while ((v >>= 7) != 0)
                buf[n++] = (char) ((v & 0x7f) | 0x80);
            while (n > 0)
                track += buf[--n];
        };
        int last = 0;
        for (auto& e : events)
        {
            varLen ((uint32_t) (e.tick - last));
            last = e.tick;
            track += e.data;
        }
        varLen (0);
        track += bytes ({ 0xff, 0x2f, 0 });

        auto be32 = [&bytes] (uint32_t v) { return bytes ({ (int) (v >> 24) & 0xff, (int) (v >> 16) & 0xff, (int) (v >> 8) & 0xff, (int) v & 0xff }); };
        return std::string ("MThd") + be32 (6) + bytes ({ 0, 0, 0, 1, midiPpq >> 8, midiPpq & 0xff })
             + "MTrk" + be32 ((uint32_t) track.size()) + track;
    }

    // Hits of step `s` of the pattern, `inBar` steps into its bar. A fill bar plays the groove for its first half
    // and a run down the toms for the second; `crash` puts a crash and a kick on the first step of a bar.
    template <typename Emit>
    void step (const Groove& g, int s, int inBar, bool fill, bool crash, Emit&& emit)
    {
        const auto barSteps = g.barSteps;
        if (crash && inBar == 0)
        {
            emit (49, 0.95f);
            emit (36, 0.9f);
        }
        if (fill && inBar >= barSteps / 2)
        {
            const int toms[] = { 48, 47, 43, 41 };
            const auto rel = inBar - barSteps / 2, len = barSteps - barSteps / 2;
            emit (toms[std::min (3, rel * 4 / len)], 0.6f + 0.35f * (float) rel / (float) len);
            if (inBar % g.stepsPerQuarter == 0)
                emit (36, 0.8f);
            return;
        }
        for (const auto& [note, pattern] : g.lines)
            if (const auto v = velocityOf (pattern[s]); v > 0.0f && ! (crash && inBar == 0 && (note == 36 || note == 49)))
                emit (note, v);
    }
}

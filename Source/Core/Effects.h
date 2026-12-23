#pragma once

#include "Model.h"

#include <functional>

namespace daw::effects
{
// What an instrument plays for the notes of a tab. The notes keep how a guitarist plays them (`Note::fx`, from a Guitar Pro file); this turns that
// into what MIDI can say: bends and slides as pitch bend (an instrument with the usual range of two semitones), hammer-ons, pull-offs and
// legato slides as notes that overlap (the Guitar plugin plays a hammer-on sample then), dead and muted notes as short and soft ones, harmonics
// an octave or more up, trills and tremolo picking as notes repeated, strokes as notes a little apart.
//
// `in`: the notes of a clip, in seconds from its start. `secondsPerQuarter(t)`: how long a quarter note is at the time t.
// `notes` and `cc` get what is played (the pitch bend comes in `cc` with the controller CcEvent::pitchBend; channel 1 is the one that plays).
void realize (const std::vector<Note>& in, const std::function<double (double)>& secondsPerQuarter, std::vector<Note>& notes, std::vector<CcEvent>& cc);

bool anyEffects (const std::vector<Note>&);

// The semitones above the open string that a natural harmonic at this fret sounds (12 at the twelfth fret, 19 at the seventh, 24 at the fifth ...)
int naturalHarmonic (int fret);
}

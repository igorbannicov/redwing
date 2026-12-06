#pragma once

#include "AppState.h"

namespace daw
{
// The mix doctor: measures the master and every track, and lists what looks wrong, with fixes you can apply (and undo)
class MixDoctor
{
public:
    // Opens the window (or brings the open one forward) and analyses the mix
    // askReference: after the analysis, asks for a reference song straight away (File > Compare the mix with a reference song)
    static void show (AppState&, bool askReference = false);
};
}

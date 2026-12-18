#pragma once

#include "AppState.h"

namespace daw
{
// "Trouble Spot": what sticks out in a piece of the mix and whose it is; the ear judges, each band can be heard alone
class TroubleSpotWindow
{
public:
    static void show (AppState&, double from, double to);   // looks at from..to (seconds) and opens (or renews) the window
    static juce::Image snapshot();                          // a picture of the open window's content (invalid when it is closed)
};
}

#pragma once

#include "AppState.h"

namespace daw
{
// The list of the markers and regions of the project: jump to one, rename, delete, loop a region
class MarkerList
{
public:
    // Opens the window (or brings the open one forward)
    static void show (AppState&);
};
}

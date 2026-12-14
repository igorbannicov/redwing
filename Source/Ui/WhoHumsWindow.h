#pragma once

#include "AppState.h"

namespace daw
{
// "Who is humming?": what sticks out in a piece of the mix and whose it is; the ear judges, each band can be heard alone
class WhoHumsWindow
{
public:
    static void show (AppState&, double from, double to);   // looks at from..to (seconds) and opens (or renews) the window
};
}

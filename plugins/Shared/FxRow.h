#pragma once

#include "FxUi.h"

// The ducking knobs (amount, threshold, attack, release) spread across `row`: the sidechain input takes the effect away
// while it is loud (Effect::addDuckParams)
inline void duckKnobs (FxUi& ui, Box row, float size = 60.0f)
{
    const char* ids[] { "duck", "duckThr", "duckAtt", "duckRel" };
    const char* names[] { "DUCK", "THRESH", "ATTACK", "RELEASE" };
    const auto w = row.w / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const auto param = ui.fx.indexOf (ids[i]);
        auto& k = ui.knob (param, names[i], row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (row.y), ui.fx.params[(size_t) param].def);
        k.setTip ("Ducking: the sidechain input takes the effect away while it is loud (route another track to the plugin's sidechain)");
    }
}

// A row of knobs spread evenly across `row`, each resetting to its parameter's default; under each its name and value
inline void knobRow (FxUi& ui, Box row, std::initializer_list<std::pair<int, const char*>> knobs, float size = 108.0f)
{
    const auto w = row.w / (float) knobs.size();
    const auto y = row.y + 14.0f + std::max (0.0f, (row.h - size - 40.0f) / 2.0f);   // the dial, its scale numbers above and its name below sit in the middle of the row
    for (auto& [param, name] : knobs)
        ui.knob (param, name, row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (y), ui.fx.params[(size_t) param].def);
}

#include "Multiband.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<MultibandFx>(); }

void buildUi (FxUi& ui)
{
    using Fx = MultibandFx;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (22), "MULTIBAND COMP", "MB-03");
    area.removeFromTop (12);

    // The power switch at the bottom, the rest split into four equal rows: a row per setting, a column per band
    ui.power (Fx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    const auto rowH = area.h / 4.0f;
    knobRow (ui, area.removeFromTop (rowH), { { Fx::thresholdOf (0), "LOW THRESH" }, { Fx::thresholdOf (1), "MID THRESH" }, { Fx::thresholdOf (2), "HIGH THRESH" } }, 88.0f);
    knobRow (ui, area.removeFromTop (rowH), { { Fx::ratioOf (0), "LOW RATIO" }, { Fx::ratioOf (1), "MID RATIO" }, { Fx::ratioOf (2), "HIGH RATIO" } }, 88.0f);
    knobRow (ui, area.removeFromTop (rowH), { { Fx::gainOf (0), "LOW GAIN" }, { Fx::gainOf (1), "MID GAIN" }, { Fx::gainOf (2), "HIGH GAIN" } }, 88.0f);
    knobRow (ui, area.removeFromTop (rowH), { { Fx::crossover (Fx::lowCut), "LOW / MID" }, { Fx::crossover (Fx::highCut), "MID / HIGH" }, { Fx::attack, "ATTACK" },
                                              { Fx::release, "RELEASE" }, { Fx::output, "OUTPUT" } }, 88.0f);
}

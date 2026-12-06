#include "Multiband.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<MultibandFx>(); }

void buildUi (FxUi& ui)
{
    using Fx = MultibandFx;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "MULTIBAND COMP", "MB-03");
    area.removeFromTop (12);

    // A row per setting, a column per band
    knobRow (ui, area.removeFromTop (116), { { Fx::thresholdOf (0), "LOW THRESH" }, { Fx::thresholdOf (1), "MID THRESH" }, { Fx::thresholdOf (2), "HIGH THRESH" } }, 76.0f);
    knobRow (ui, area.removeFromTop (116), { { Fx::ratioOf (0), "LOW RATIO" }, { Fx::ratioOf (1), "MID RATIO" }, { Fx::ratioOf (2), "HIGH RATIO" } }, 76.0f);
    knobRow (ui, area.removeFromTop (116), { { Fx::gainOf (0), "LOW GAIN" }, { Fx::gainOf (1), "MID GAIN" }, { Fx::gainOf (2), "HIGH GAIN" } }, 76.0f);
    knobRow (ui, area.removeFromTop (116), { { Fx::crossover (Fx::lowCut), "LOW / MID" }, { Fx::crossover (Fx::highCut), "MID / HIGH" }, { Fx::attack, "ATTACK" },
                                              { Fx::release, "RELEASE" }, { Fx::output, "OUTPUT" } }, 76.0f);
    area.removeFromTop (8);
    ui.power (Fx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
}

#include "Shimmer.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<ShimmerFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "SHIMMER", "SH-01");
    area.removeFromTop (16);

    // DECAY, SHIMMER, TONE and MIX in a row
    auto row = area.removeFromTop (130);
    const auto w = row.w / 4;
    const std::tuple<int, const char*, double> knobs[] { { ShimmerFx::decay, "DECAY", 6.0 }, { ShimmerFx::shimmer, "SHIMMER", 5.0 },
                                                          { ShimmerFx::tone, "TONE", 6.0 }, { ShimmerFx::mix, "MIX", 4.0 } };
    for (auto& [param, name, reset] : knobs)
        ui.knob (param, name, row.removeFromLeft (w).withSizeKeepingCentre (108, 108).withY (row.y), reset);
    area.removeFromTop (12);

    ui.power (ShimmerFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

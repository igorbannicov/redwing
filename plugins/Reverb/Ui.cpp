#include "Reverb.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<ReverbFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "REVERB", "RV-01");
    area.removeFromTop (16);

    // The knobs in a triangle: TONE in the middle and higher, DECAY and MIX at the sides lower
    auto row = area.removeFromTop (200);
    const auto w = row.w / 3;
    ui.knob (ReverbFx::decay, "DECAY", row.removeFromLeft (w).withSizeKeepingCentre (120, 120).withY (row.y + 66), 5.0);
    ui.knob (ReverbFx::mix, "MIX", row.removeFromRight (w).withSizeKeepingCentre (120, 120).withY (row.y + 66), 3.0);
    ui.knob (ReverbFx::tone, "TONE", row.withSizeKeepingCentre (120, 120).withY (row.y), 5.0);
    area.removeFromTop (12);

    ui.power (ReverbFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

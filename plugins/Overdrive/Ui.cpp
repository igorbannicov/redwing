#include "Overdrive.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<OverdriveFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "OVERDRIVE", "OD-808");
    area.removeFromTop (16);

    knobRow (ui, area.removeFromTop (130), { { OverdriveFx::drive, "DRIVE" }, { OverdriveFx::tone, "TONE" }, { OverdriveFx::level, "LEVEL" } }, 88.0f);
    area.removeFromTop (12);

    ui.power (OverdriveFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

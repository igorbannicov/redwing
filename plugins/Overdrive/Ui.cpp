#include "Overdrive.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<OverdriveFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "OVERDRIVE", "OD-808");
    area.removeFromTop (16);

    // DRIVE and LEVEL large at the sides, TONE smaller and lower in the middle
    auto top = area.removeFromTop (164);
    ui.knob (OverdriveFx::drive, "DRIVE", top.removeFromLeft (130).withSizeKeepingCentre (130, 130).withY (top.y), 5.0);
    ui.knob (OverdriveFx::level, "LEVEL", top.removeFromRight (130).withSizeKeepingCentre (130, 130).withY (top.y), 5.0);
    ui.knob (OverdriveFx::tone, "TONE", top.withSizeKeepingCentre (110, 110).withY (top.y + 40), 5.0);
    area.removeFromTop (12);

    ui.power (OverdriveFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

#include "Saturator.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<SaturatorFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "SATURATOR", "ST-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { SaturatorFx::type, "TYPE" }, { SaturatorFx::drive, "DRIVE" }, { SaturatorFx::tone, "TONE" },
                                              { SaturatorFx::mix, "MIX" }, { SaturatorFx::output, "OUTPUT" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (SaturatorFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

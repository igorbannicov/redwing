#include "Fuzz.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<FuzzFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "FUZZ", "FZ-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { FuzzFx::fuzz, "FUZZ" }, { FuzzFx::tone, "TONE" }, { FuzzFx::bias, "BIAS" }, { FuzzFx::level, "LEVEL" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (FuzzFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

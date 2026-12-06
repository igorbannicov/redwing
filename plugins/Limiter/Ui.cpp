#include "Limiter.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<LimiterFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "LIMITER", "LM-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { LimiterFx::input, "INPUT" }, { LimiterFx::ceiling, "CEILING" }, { LimiterFx::release, "RELEASE" } }, 96.0f);
    area.removeFromTop (12);
    ui.power (LimiterFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

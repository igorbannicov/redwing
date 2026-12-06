#include "RingMod.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<RingModFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "RING MOD", "RM-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { RingModFx::freq, "FREQ" }, { RingModFx::wave, "WAVE" }, { RingModFx::mix, "MIX" }, { RingModFx::level, "LEVEL" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (RingModFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

#include "DeEsser.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<DeEsserFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "DE-ESSER", "DS-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { DeEsserFx::freq, "FREQ" }, { DeEsserFx::threshold, "THRESH" }, { DeEsserFx::range, "RANGE" } }, 84.0f);   // small: the big knob would clip "10000" on its scale
    area.removeFromTop (12);
    ui.power (DeEsserFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

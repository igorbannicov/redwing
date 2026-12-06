#include "Tremolo.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<TremoloFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "TREMOLO", "TR-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { TremoloFx::rate, "RATE" }, { TremoloFx::depth, "DEPTH" }, { TremoloFx::shape, "SHAPE" } }, 96.0f);
    area.removeFromTop (12);
    ui.power (TremoloFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

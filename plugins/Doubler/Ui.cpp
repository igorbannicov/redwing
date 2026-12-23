#include "Doubler.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<DoublerFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "DOUBLER", "DB-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { DoublerFx::delay, "DELAY" }, { DoublerFx::variation, "VARIATION" }, { DoublerFx::speed, "SPEED" },
                                              { DoublerFx::width, "WIDTH" }, { DoublerFx::mix, "MIX" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (DoublerFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

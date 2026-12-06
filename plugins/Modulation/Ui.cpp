#include "ModDelay.h"
#include "../Shared/FxRow.h"

// One source for two plugins: MOD_TYPE 0 = Chorus, 1 = Flanger
std::unique_ptr<Effect> createEffect() { return std::make_unique<ModDelayFx> (MOD_TYPE); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), MOD_TYPE == 0 ? "CHORUS" : "FLANGER", MOD_TYPE == 0 ? "CH-01" : "FL-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { ModDelayFx::rate, "RATE" }, { ModDelayFx::depth, "DEPTH" }, { ModDelayFx::delay, "DELAY" },
                                              { ModDelayFx::feedback, "FEEDBACK" }, { ModDelayFx::mix, "MIX" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (ModDelayFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

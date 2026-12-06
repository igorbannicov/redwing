#include "Phaser.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<PhaserFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "PHASER", "PH-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { PhaserFx::rate, "RATE" }, { PhaserFx::depth, "DEPTH" }, { PhaserFx::feedback, "FEEDBACK" },
                                              { PhaserFx::stages, "STAGES" }, { PhaserFx::mix, "MIX" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (PhaserFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

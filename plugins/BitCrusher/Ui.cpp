#include "BitCrusher.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<BitCrusherFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "BIT CRUSHER", "BC-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { BitCrusherFx::drive, "DRIVE" }, { BitCrusherFx::bits, "BITS" }, { BitCrusherFx::rate, "RATE" },
                                              { BitCrusherFx::mix, "MIX" }, { BitCrusherFx::level, "LEVEL" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (BitCrusherFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

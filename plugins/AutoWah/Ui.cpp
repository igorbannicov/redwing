#include "AutoWah.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<AutoWahFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "AUTO-WAH", "AW-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (140), { { AutoWahFx::sense, "SENSITIVITY" }, { AutoWahFx::attack, "ATTACK" },
                                              { AutoWahFx::release, "RELEASE" }, { AutoWahFx::resonance, "RESONANCE" } }, 84.0f);
    knobRow (ui, area.removeFromTop (140), { { AutoWahFx::bottom, "BOTTOM" }, { AutoWahFx::top, "TOP" },
                                              { AutoWahFx::direction, "DIRECTION" }, { AutoWahFx::mix, "MIX" } }, 84.0f);
    area.removeFromTop (12);
    ui.power (AutoWahFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

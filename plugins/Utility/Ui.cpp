#include "Utility.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<UtilityFx>(); }

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "UTILITY", "UT-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { UtilityFx::gain, "GAIN" }, { UtilityFx::width, "WIDTH" }, { UtilityFx::balance, "BALANCE" } });
    area.removeFromTop (20);

    // The three switches, each under its name
    auto row = area.removeFromTop (52);
    const auto w = row.w / 3.0f;
    const std::pair<int, const char*> switches[] { { UtilityFx::mono, "MONO" }, { UtilityFx::invertL, "INVERT L" }, { UtilityFx::invertR, "INVERT R" } };
    for (auto& [index, name] : switches)
    {
        const auto cell = row.removeFromLeft (w);
        const auto param = index;
        ui.add (new LedToggle ([plug, param] { return plug->value (param) >= 0.5f; },
                               [plug, param] (bool on) { plug->set (param, on ? 1.0f : 0.0f); }),
                cell.withSizeKeepingCentre (44, 30).withY (cell.y)).colour = ui.accent;
        const auto title = name;
        ui.paint ([cell, title] (Canvas& g) { Hud::drawKnobLabel (g, cell.withSizeKeepingCentre (cell.w, 30).withY (cell.y).r(), title, Hud::rgb (0xff4a566c)); });
    }
    area.removeFromTop (12);

    ui.power (UtilityFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

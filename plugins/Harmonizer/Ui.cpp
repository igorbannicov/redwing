#include "Harmonizer.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<HarmonizerFx>(); }

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "HARMONIZER", "HM-12");
    area.removeFromTop (16);

    // SHIFT, DRY and HARMONY in a row; under each its name and value: semitones with a sign, volumes in percent
    auto row = area.removeFromTop (150);
    const auto w = row.w / 3;
    auto& shift = ui.knob (HarmonizerFx::shift, "", row.removeFromLeft (w).withSizeKeepingCentre (126, 126).withY (row.y), 12.0);
    shift.caption = [plug]
    {
        const auto s = cx::roundInt (plug->value (HarmonizerFx::shift));
        return tr ("SHIFT") + "  " + (s > 0 ? "+" : "") + std::to_string (s) + " st";
    };
    auto& dry = ui.knob (HarmonizerFx::dry, "", row.removeFromLeft (w).withSizeKeepingCentre (126, 126).withY (row.y), 100.0);
    dry.caption = [plug] { return tr ("DRY") + "  " + std::to_string (cx::roundInt (plug->value (HarmonizerFx::dry))) + " %"; };
    auto& level = ui.knob (HarmonizerFx::level, "", row.removeFromLeft (w).withSizeKeepingCentre (126, 126).withY (row.y), 50.0);
    level.caption = [plug] { return tr ("HARMONY") + "  " + std::to_string (cx::roundInt (plug->value (HarmonizerFx::level))) + " %"; };
    area.removeFromTop (12);

    ui.power (HarmonizerFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

#include "Clipper.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<ClipperFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "CLIPPER", "CL-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { ClipperFx::drive, "DRIVE" }, { ClipperFx::ceiling, "CEILING" },
                                              { ClipperFx::softness, "SOFTNESS" }, { ClipperFx::output, "OUTPUT" } }, 84.0f);
    area.removeFromTop (12);
    auto row = area.removeFromTop (40);
    ui.add (new ParamButton ("Match level", ui.plug, ClipperFx::matchLevel), row.removeFromRight (108).withSizeKeepingCentre (108, 30))
        .setTip ("Takes the drive back off the output, to compare the sound at the same loudness");
    row.removeFromRight (12);
    auto& fx = static_cast<ClipperFx&> (ui.fx);
    scaleBar (ui, row, "CUT", -12.0f, 0.0f, [&fx] { return fx.cut(); }, 1, " dB");
    area.removeFromTop (12);

    ui.power (ClipperFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

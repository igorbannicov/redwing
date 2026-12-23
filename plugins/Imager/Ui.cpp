#include "Imager.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<ImagerFx>(); }

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<ImagerFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "IMAGER", "IM-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { ImagerFx::lowWidth, "LOW WIDTH" }, { ImagerFx::lowMid, "LOW / MID" }, { ImagerFx::midWidth, "MID WIDTH" },
                                              { ImagerFx::midHigh, "MID / HIGH" }, { ImagerFx::highWidth, "HIGH WIDTH" } }, 88.0f);
    // Under each width knob: its band alone, a second click brings the others back
    auto row = area.removeFromTop (30);
    const auto cell = row.w / 5.0f;
    for (int b = 0; b < ImagerFx::bands; ++b)
    {
        auto& button = ui.add (new ParamButton ("Solo", ui.plug, ImagerFx::solo, (float) (b + 1)), Box (row.x + 2.0f * (float) b * cell, row.y, cell, row.h).withSizeKeepingCentre (76, 28));
        button.onClick = [&plug = ui.plug, b] { plug.set (ImagerFx::solo, cx::roundInt (plug.value (ImagerFx::solo)) == b + 1 ? 0.0f : (float) (b + 1)); };
        button.setTip ("Hear this band alone");
    }
    area.removeFromTop (12);
    scaleBar (ui, area.removeFromTop (40), "CORRELATION", -1.0f, 1.0f, [&fx] { return fx.correlation(); }, 2);
    area.removeFromTop (12);
    ui.power (ImagerFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

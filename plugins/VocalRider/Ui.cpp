#include "VocalRider.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<VocalRiderFx>(); }

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<VocalRiderFx&> (ui.fx);
    auto& plug = ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "VOCAL RIDER", "VR-01");
    area.removeFromTop (16);
    knobRow (ui, area.removeFromTop (150), { { VocalRiderFx::target, "TARGET" }, { VocalRiderFx::aboveMusic, "ABOVE MUSIC" }, { VocalRiderFx::range, "RANGE" }, { VocalRiderFx::speed, "SPEED" },
                                              { VocalRiderFx::floor, "FLOOR" }, { VocalRiderFx::output, "OUTPUT" } }, 88.0f);
    area.removeFromTop (12);

    // What the voice is held to, and the fader's place now, from -12 to 12 dB
    auto row = area.removeFromTop (40);
    for (const auto& [name, value] : { std::pair { "Fixed level", 0.0f }, std::pair { "Follow music", 1.0f } })
    {
        ui.add (new ParamButton (name, plug, VocalRiderFx::follow, value), row.removeFromLeft (112).withSizeKeepingCentre (112, 30))
            .setTip (value < 0.5f ? "Holds the voice at Target" : "Holds the voice at Above Music from the level of the music: send the music without the voice to this plugin's sidechain");
        row.removeFromLeft (8);
    }
    scaleBar (ui, row, "RIDE", -12.0f, 12.0f, [&fx] { return fx.ride(); }, 1, " dB");
    area.removeFromTop (12);

    ui.power (VocalRiderFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area).thresholdDb = [&plug] { return plug.value (VocalRiderFx::floor); };
}

#include "Denoiser.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<DenoiserFx>(); }

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (18), "DENOISER", "DN-01");
    area.removeFromTop (16);
    ui.knob (DenoiserFx::amount, "AMOUNT", area.removeFromTop (150).withSizeKeepingCentre (130, 130), 70.0);
    area.removeFromTop (20);

    // AI or Classic: a button that steps through them
    auto& button = ui.add (new TextButton (std::string()), area.removeFromTop (30).withSizeKeepingCentre (110, 30));
    button.textSize = 13.0f;
    button.dynamicText = [plug] { return cx::upper (plug->fx->params[DenoiserFx::mode].labels[(size_t) cx::roundInt (plug->value (DenoiserFx::mode))]); };
    button.onClick = [plug] { plug->set (DenoiserFx::mode, plug->value (DenoiserFx::mode) >= 0.5f ? 0.0f : 1.0f); };
    area.removeFromTop (12);

    ui.power (DenoiserFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

#include "TubeAmp.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<TubeAmpFx>(); }

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "TUBE AMP", "TA-800");
    area.removeFromTop (16);

    // On top the model switch on the left, the signal graph, the power switch on the right
    auto top = area.removeFromTop (120);
    ui.power (TubeAmpFx::power, top.removeFromRight (90).withSizeKeepingCentre (72, 78));
    top.removeFromRight (12);
    const auto slot = top.removeFromLeft (190);
    top.removeFromLeft (12);
    auto& button = ui.add (new TextButton (std::string()), slot.withSizeKeepingCentre (170, 34).withY (top.y + 46));
    button.textSize = 14.0f;
    button.dynamicText = [plug] { return cx::upper (plug->fx->params[TubeAmpFx::model].labels[(size_t) cx::roundInt (plug->value (TubeAmpFx::model))]); };
    button.onClick = [plug]
    {
        const auto count = (int) plug->fx->params[TubeAmpFx::model].labels.size();
        plug->set (TubeAmpFx::model, (float) ((cx::roundInt (plug->value (TubeAmpFx::model)) + 1) % count));
    };
    ui.paint ([box = slot.withSizeKeepingCentre (170, 34).withY (top.y + 22)] (Canvas& g) { Hud::drawKnobLabel (g, box.r(), "MODEL", Hud::rgb (0xff4a566c)); });
    ui.scope (top);
    area.removeFromTop (14);

    // The knobs in a row
    const auto width = area.w / 8;
    const std::pair<int, const char*> knobs[] { { TubeAmpFx::input, "INPUT" }, { TubeAmpFx::gain, "GAIN" }, { TubeAmpFx::bass, "BASS" },
                                                 { TubeAmpFx::middle, "MIDDLE" }, { TubeAmpFx::treble, "TREBLE" },
                                                 { TubeAmpFx::presence, "PRESENCE" }, { TubeAmpFx::master, "MASTER" }, { TubeAmpFx::output, "OUTPUT" } };
    for (auto& [param, name] : knobs)
    {
        const auto& def = ui.fx.params[(size_t) param];
        ui.knob (param, name, area.removeFromLeft (width).withSizeKeepingCentre (130, 130), def.def);
    }
}

#include "AmpSim.h"
#include "../Shared/FxUi.h"
#include "../Shared/Ui/FilePlate.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<AmpSimFx>(); }

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<AmpSimFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "AMP SIM", "NAM CORE");
    area.removeFromTop (16);

    // On top the signal graph, the power switch on its right
    auto top = area.removeFromTop (120);
    ui.power (AmpSimFx::power, top.removeFromRight (90).withSizeKeepingCentre (72, 78));
    top.removeFromRight (12);
    ui.scope (top);
    area.removeFromTop (14);

    // At the bottom the model's plate: its name or "LOAD NAM...", click to choose a model
    auto bottom = area.removeFromBottom (54);
    const auto plate = bottom.removeFromLeft (620);
    const auto inner = plate.reduced (16, 4);
    auto& p = ui.add (new FilePlate (fx, { "MODEL", tr ("LOAD NAM..."), tr ("click to change the model"), tr ("click to choose a model"), Library::ampSim() },
                                     inner.withTrimmedTop (12).withTrimmedBottom (12).r(), inner.withTrimmedTop (34).r()), plate);
    p.warning = [&fx]
    {
        // A model made for another rate sounds wrong
        if (! fx.hasModel() || fx.anyRate || fx.modelRate <= 0.0 || std::abs (fx.modelRate - fx.sampleRate) < 1.0)
            return std::string();
        auto text = tr ("model is for %1 kHz but audio runs at %2 kHz, so it will sound wrong");
        text.replace (text.find ("%1"), 2, cx::fixed (fx.modelRate / 1000.0, 1));
        text.replace (text.find ("%2"), 2, cx::fixed (fx.sampleRate / 1000.0, 1));
        return text;
    };
    area.removeFromBottom (18);

    // The knobs in a row
    const auto width = area.w / 7;
    const std::pair<int, const char*> knobs[] { { AmpSimFx::input, "INPUT" }, { AmpSimFx::bass, "BASS" }, { AmpSimFx::lowMid, "LOW MID" },
                                                 { AmpSimFx::highMid, "HIGH MID" }, { AmpSimFx::treble, "HIGH" },
                                                 { AmpSimFx::presence, "PRESENCE" }, { AmpSimFx::output, "OUTPUT" } };
    for (auto& [param, name] : knobs)
        ui.knob (param, name, area.removeFromLeft (width).withSizeKeepingCentre (130, 130), 0.0);
}

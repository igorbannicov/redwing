#include "NoiseGate.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<NoiseGateFx>(); }

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<NoiseGateFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "NOISE GATE", "GT-01");
    area.removeFromTop (14);

    // THRESHOLD large on top, ATTACK and RELEASE under it
    auto top = area.removeFromTop (130);
    ui.knob (NoiseGateFx::threshold, "THRESHOLD", top.withSizeKeepingCentre (130, 130), -60.0);
    area.removeFromTop (8);
    auto row = area.removeFromTop (110);
    ui.knob (NoiseGateFx::attack, "ATTACK", row.removeFromLeft (row.w / 2).withSizeKeepingCentre (110, 110), 1.0);
    ui.knob (NoiseGateFx::release, "RELEASE", row.withSizeKeepingCentre (110, 110), 100.0);
    area.removeFromTop (24);

    // The signal graph with the threshold, the gate lamp, the power switch at the bottom
    ui.power (NoiseGateFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    const auto ledArea = area.removeFromTop (16);
    ui.add (new Painter ([&fx] (Canvas& g, const Rect& r)
    {
        const auto on = fx.gateOpen.load();
        const Rect led (r.L + 1.0f, r.MH() - 3.0f, r.L + 13.0f, r.MH() + 3.0f);
        if (on)
            g.FillRect (Hud::alpha (Hud::orange, 0.3f), led.GetPadded (4.0f));
        g.FillRect (on ? Hud::orange : Hud::alpha (Soft::inkDim, 0.35f), led);
        Hud::spacedText (g, Hud::font (11.0f, true, on ? Soft::ink : Soft::inkDim, Align::Near), on ? "GATE OPEN" : "GATE CLOSED",
                         Rect (r.L + 20.0f, r.T, r.R, r.B), 0.25f);
    }, [&fx] { return std::string (fx.gateOpen ? "1" : "0"); }), ledArea);
    area.removeFromTop (4);
    auto* plug = &ui.plug;
    ui.scope (area).thresholdDb = [plug] { return plug->value (NoiseGateFx::threshold); };
}

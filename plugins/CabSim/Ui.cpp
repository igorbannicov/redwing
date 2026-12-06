#include "CabSim.h"
#include "../Shared/FxUi.h"
#include "../Shared/Ui/FilePlate.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<CabSimFx>(); }

void buildUi (FxUi& ui)
{
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "CAB SIM", "IR LOADER");
    area.removeFromTop (16);

    // At the bottom the two impulses' plates, each with its level on the right, and the power switch at the far right;
    // the signal graph above them
    auto bottom = area.removeFromBottom (160);
    ui.power (CabSimFx::power, bottom.removeFromRight (90).withSizeKeepingCentre (72, 78));
    bottom.removeFromRight (12);
    const struct { int slot, level; const char* frame; std::string load, hintEmpty; } rows[] {
        { 0, CabSimFx::levelA, "IMPULSE A", tr ("LOAD IR..."), tr ("click the plate to choose an IR") },
        { 1, CabSimFx::levelB, "IMPULSE B", tr ("ADD IR..."), tr ("optional: click to add a second IR") } };
    for (auto& row : rows)
    {
        auto line = bottom.removeFromTop (76);
        bottom.removeFromTop (8);
        ui.knob (row.level, "LEVEL", line.removeFromRight (76), 0.0);
        line.removeFromRight (8);
        const auto plate = line.withSizeKeepingCentre (line.w, 58);
        const auto inner = plate.reduced (16, 4);
        ui.add (new FilePlate (ui.fx, { row.frame, row.load, tr ("click the plate to change the IR"), row.hintEmpty, Library::cabSim(), row.slot, row.slot > 0 },
                               inner.withTrimmedTop (12).withTrimmedBottom (14).r(), inner.withTrimmedTop (36).r()), plate);
    }
    area.removeFromBottom (14);
    ui.scope (area);
}

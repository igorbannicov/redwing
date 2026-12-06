#include "Delay.h"
#include "../Shared/FxUi.h"
#include "../Shared/Ui/FileMenu.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<DelayFx>(); }

namespace
{
    // The note for Sync: a click drops down the list
    class NoteButton final : public TextButton
    {
    public:
        explicit NoteButton (FxPlugin& p) : TextButton (std::string()), plug (p)
        {
            onClick = [this]
            {
                menu = std::make_unique<ActionMenu>();
                const auto current = cx::roundInt (plug.value (DelayFx::division));
                for (int i = 0; i < (int) std::size (DelayFx::divisions); ++i)
                    menu->item (menu->root, DelayFx::divisions[(size_t) i].first, [this, i] { plug.set (DelayFx::division, (float) i); }, i == current);
                menu->show (*this, mRECT);
            };
        }

        void Draw (Canvas& g) override
        {
            TextButton::Draw (g);
            const auto x = mTargetRECT.R - 12.0f, y = mTargetRECT.MH();
            g.FillTriangle (Hud::orange, x - 4.0f, y - 2.0f, x + 4.0f, y - 2.0f, x, y + 3.0f);
        }

    private:
        FxPlugin& plug;
        std::unique_ptr<ActionMenu> menu;
    };
}

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "DELAY", "DL-01");
    area.removeFromTop (16);

    // TIME, FEEDBACK, TONE and MIX in a row; under each its name and value
    auto row = area.removeFromTop (150);
    const auto w = row.w / 4;
    const std::tuple<int, const char*, double> knobs[] { { DelayFx::time, "TIME", 400.0 }, { DelayFx::feedback, "FEEDBACK", 35.0 },
                                                          { DelayFx::tone, "TONE", 6.0 }, { DelayFx::mix, "MIX", 35.0 } };
    for (auto& [param, name, reset] : knobs)
    {
        auto& k = ui.knob (param, name, row.removeFromLeft (w).withSizeKeepingCentre (108, 108).withY (row.y), reset);
        const auto p = param;
        k.valueLine = [plug, p]
        {
            const auto v = plug->value (p);
            if (p == DelayFx::time && plug->value (DelayFx::sync) >= 0.5f)   // synced: the note, the knob is idle
                return std::string (DelayFx::divisions[(size_t) cx::roundInt (plug->value (DelayFx::division))].first);
            return p == DelayFx::time ? std::to_string (cx::roundInt (v)) + " ms"
                 : p == DelayFx::tone ? cx::fixed (v, 1)
                                      : std::to_string (cx::roundInt (v)) + " %";
        };
    }
    area.removeFromTop (14);

    // TAP under TIME: TIME = the gap between the last two taps (if it isn't longer than the longest delay). PING-PONG on the right.
    auto controls = area.removeFromTop (30);
    auto& tap = ui.add (new TextButton ("TAP"), controls.removeFromLeft (w).withSizeKeepingCentre (90, 30));
    auto lastTap = std::make_shared<double> (0.0);
    tap.onClick = [plug, lastTap]
    {
        const auto now = cx::millisHiRes();
        const auto interval = (float) (now - *lastTap);
        *lastTap = now;
        if (interval >= 20.0f && interval <= DelayFx::maxTimeMs)
            plug->set (DelayFx::time, interval);
    };
    // SYNC: the time follows the tempo as a note, chosen from the list under the button
    auto syncArea = controls.removeFromLeft (controls.w - (w + 20));
    const auto syncLabel = syncArea.removeFromLeft (w).withTrimmedLeft (34);
    ui.add (new LedToggle ([plug] { return plug->value (DelayFx::sync) >= 0.5f; },
                           [plug] (bool on) { plug->set (DelayFx::sync, on ? 1.0f : 0.0f); }),
            Box (syncLabel.x - 34, controls.y, 30, 30));
    ui.paint ([syncLabel] (Canvas& g)
    {
        Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink, Align::Near), "SYNC", syncLabel.r(), 0.25f);
    });
    auto& note = ui.add (new NoteButton (*plug), syncArea.withSizeKeepingCentre (std::min (syncArea.w - 16.0f, 80.0f), 30).translated (-14.0f, 0.0f));
    note.dynamicText = [plug] { return std::string (DelayFx::divisions[(size_t) cx::roundInt (plug->value (DelayFx::division))].first); };
    const auto pingPongLabel = controls.removeFromRight (w + 20).withTrimmedLeft (34);
    ui.add (new LedToggle ([plug] { return plug->value (DelayFx::pingpong) >= 0.5f; },
                           [plug] (bool on) { plug->set (DelayFx::pingpong, on ? 1.0f : 0.0f); }),
            Box (pingPongLabel.x - 34, controls.y, 30, 30));
    ui.paint ([pingPongLabel] (Canvas& g)
    {
        Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink, Align::Near), "PING-PONG", pingPongLabel.r(), 0.25f);
    });
    area.removeFromTop (14);

    ui.power (DelayFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

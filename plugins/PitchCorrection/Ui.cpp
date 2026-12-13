#include "PitchCorrection.h"
#include "../Shared/FxRow.h"
#include "../Shared/Ui/FileMenu.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<PitchCorrectionFx>(); }

namespace
{
    // A choice parameter as a button that drops its values down
    class Picker final : public TextButton
    {
    public:
        Picker (FxPlugin& p, int parameter) : TextButton (std::string()), plug (p), param (parameter)
        {
            onClick = [this]
            {
                menu = std::make_unique<ActionMenu>();
                const auto& labels = plug.fx->params[(size_t) param].labels;
                for (size_t i = 0; i < labels.size(); ++i)
                    menu->item (menu->root, labels[i], [this, i] { plug.set (param, (float) i); }, cx::roundInt (plug.value (param)) == (int) i);
                menu->show (*this, mRECT);
            };
            dynamicText = [this] { return cx::upper (plug.fx->params[(size_t) param].labels[(size_t) cx::roundInt (plug.value (param))]); };
        }

    private:
        FxPlugin& plug;
        int param;
        std::unique_ptr<ActionMenu> menu;
    };

    std::string noteName (int note)
    {
        static constexpr const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[(size_t) (note % 12)] + std::to_string (note / 12 - 1);
    }
}

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto& fx = static_cast<PitchCorrectionFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "PITCH CORRECTION", "PC-01");
    area.removeFromTop (16);

    // The note heard, how far off it is, and where it is pulled
    const auto text = [&fx]
    {
        const auto note = fx.heard.load();
        const auto to = fx.target.load();
        if (note < 0.0f || to < 0)
            return std::pair { std::string ("--"), std::string() };
        const auto cents = cx::roundInt ((note - (float) to) * 100.0f);
        return std::pair { noteName (to), std::string (cents > 0 ? "+" : "") + std::to_string (cents) + " cent" };
    };
    ui.add (new Painter ([text] (Canvas& g, const Rect& b)
    {
        Soft::raised (g, b, 10.0f);
        const auto [name, cents] = text();
        Hud::drawText (g, Hud::font (44.0f, true, Soft::ink), name.c_str(), Rect (b.L, b.T + 8.0f, b.R, b.T + 62.0f));
        Hud::drawText (g, Hud::font (13.0f, false, Soft::inkDim), cents.c_str(), Rect (b.L, b.T + 66.0f, b.R, b.T + 84.0f));
    }, [text] { const auto [name, cents] = text(); return name + cents; }), area.removeFromTop (92));
    area.removeFromTop (14);

    auto pickers = area.removeFromTop (30);
    const auto third = pickers.w / 3.0f;
    ui.add (new Picker (*plug, PitchCorrectionFx::key), pickers.removeFromLeft (third).withSizeKeepingCentre (116, 30));
    ui.add (new Picker (*plug, PitchCorrectionFx::scale), pickers.removeFromLeft (third).withSizeKeepingCentre (116, 30));
    ui.add (new Picker (*plug, PitchCorrectionFx::voice), pickers.withSizeKeepingCentre (116, 30));
    area.removeFromTop (20);

    knobRow (ui, area.removeFromTop (150), { { PitchCorrectionFx::speed, "SPEED" }, { PitchCorrectionFx::amount, "AMOUNT" } }, 130.0f);
    area.removeFromTop (12);
    ui.power (PitchCorrectionFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}

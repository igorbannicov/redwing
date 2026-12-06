#include "Tuner.h"
#include "../Shared/FxUi.h"
#include "../Shared/Ui/FileMenu.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<TunerFx>(); }

namespace
{
// A button that drops down a list: the same orange triangle as the Delay's note button
class ListButton final : public TextButton
{
public:
    ListButton() : TextButton (std::string()) {}

    void Draw (Canvas& g) override
    {
        TextButton::Draw (g);
        const auto x = mTargetRECT.R - 12.0f, y = mTargetRECT.MH();
        g.FillTriangle (Hud::orange, x - 4.0f, y - 2.0f, x + 4.0f, y - 2.0f, x, y + 3.0f);
    }
};
}

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<TunerFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "TUNER", "TN-440");
    area.removeFromTop (16);

    // Chromatic or Guitar, under it the guitar tuning; at the bottom the switch (on: silent)
    ui.power (TunerFx::mute, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (12);
    auto* plug = &ui.plug;

    auto* tuningButton = new ListButton();
    tuningButton->dynamicText = [plug, tuningButton]
    {
        tuningButton->enabled = plug->value (TunerFx::mode) >= 0.5f;
        const auto& t = guitarTunings[(size_t) cx::clamp (0, (int) std::size (guitarTunings) - 1, cx::roundInt (plug->value (TunerFx::tuning)))];
        std::string text = std::string (t.name) + "  -  ";
        static const char* const names[] { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        for (auto note : t.notes)
            text += std::string (names[note % 12]) + " ";
        text.pop_back();
        return text;
    };
    tuningButton->onClick = [tuningButton, plug, menu = std::make_shared<std::unique_ptr<ActionMenu>>()]
    {
        *menu = std::make_unique<ActionMenu>();
        for (int i = 0; i < (int) std::size (guitarTunings); ++i)
            (*menu)->item ((*menu)->root, guitarTunings[(size_t) i].name, [plug, i] { plug->set (TunerFx::tuning, (float) i); },
                           cx::roundInt (plug->value (TunerFx::tuning)) == i);
        (*menu)->show (*tuningButton, tuningButton->mRECT);
    };
    ui.add (tuningButton, area.removeFromBottom (30).withSizeKeepingCentre (280, 30));
    area.removeFromBottom (10);

    auto modes = area.removeFromBottom (30).withSizeKeepingCentre (280, 30);
    int index = 0;
    for (const auto* name : { "CHROMATIC", "GUITAR" })
    {
        auto* button = new TextButton (name);
        button->dynamicText = [plug, button, index, name]
        {
            button->textColour = cx::roundInt (plug->value (TunerFx::mode)) == index ? Hud::orange : Hud::text;
            return std::string (name);
        };
        button->onClick = [plug, index] { plug->set (TunerFx::mode, (float) index); };
        ui.add (button, index == 0 ? modes.removeFromLeft (136) : modes.removeFromRight (136));
        ++index;
    }
    area.removeFromBottom (12);
    const auto displayArea = area;
    ui.paint ([displayArea] (Canvas& g) { Hud::drawFrame (g, displayArea.r(), Hud::cyan, "PITCH"); });
    ui.add (new TunerDisplay ([&fx] { return fx.pitch.detect (fx.sampleRate); },
                              [plug] { return TunerFx::currentTuning (plug->value (TunerFx::mode), plug->value (TunerFx::tuning)); }),
            displayArea.reduced (18, 14).withTrimmedTop (8));
}

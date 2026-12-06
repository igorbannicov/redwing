#include "VocalStrip.h"
#include "../Shared/FxUi.h"
#include "../Shared/Ui/FileMenu.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<VocalStripFx>(); }

namespace
{
    // The preset list: a click drops it down. A preset sets every parameter (the ones it doesn't mention go back to
    // their defaults), except the power switch, the input trim and the channel pickers, which belong to the microphone, not the sound.
    class PresetButton final : public TextButton
    {
    public:
        PresetButton (FxPlugin& p, std::shared_ptr<std::string> current) : TextButton (std::string()), plug (p), name (std::move (current))
        {
            onClick = [this]
            {
                menu = std::make_unique<ActionMenu>();
                const auto& list = VocalStripFx::presets();
                for (size_t i = 0; i < list.size(); ++i)
                    menu->item (menu->root, list[i].name, [this, i] { apply (i); }, *name == list[i].name);
                menu->show (*this, mRECT);
            };
            dynamicText = [n = name] { return n->empty() ? std::string ("PRESET") : *n; };
        }

        void Draw (Canvas& g) override
        {
            TextButton::Draw (g);
            const auto x = mTargetRECT.R - 14.0f, y = mTargetRECT.MH();
            g.FillTriangle (Hud::orange, x - 4.0f, y - 2.0f, x + 4.0f, y - 2.0f, x, y + 3.0f);
        }

    private:
        void apply (size_t index)
        {
            const auto& preset = VocalStripFx::presets()[index];
            for (int i = 0; i < (int) plug.fx->params.size(); ++i)
            {
                const auto& def = plug.fx->params[(size_t) i];
                if (def.id == "power" || def.id == "trim" || def.id == "inCh" || def.id == "outCh")
                    continue;
                auto value = def.def;
                for (auto& [id, v] : preset.values)
                    if (def.id == id)
                        value = v;
                plug.set (i, value);
            }
            *name = preset.name;
        }

        FxPlugin& plug;
        std::shared_ptr<std::string> name;
        std::unique_ptr<ActionMenu> menu;
    };

    struct Knobs { int param; const char* label; };
    struct Card
    {
        const char* title;
        int on;                       // the module's switch, -1: none
        std::vector<Knobs> knobs;
        std::function<float()> meter;  // 0..1 for the bar by the title, empty: none
        Color colour;
        int choice = -1;              // a parameter with a few named values: a button that steps through them, after the knobs
    };
}

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "VOCAL STRIP", "VS-01");
    area.removeFromTop (22);

    // Under the header: the presets on the left, the power switch on the right
    auto top = area.removeFromTop (30);
    auto currentPreset = std::make_shared<std::string>();
    ui.add (new PresetButton (*plug, currentPreset), top.removeFromLeft (260));
    // Next to the presets: which input channel feeds the strip (a stereo input) and which output side carries the sound
    const auto picker = [&] (const char* title, int param)
    {
        top.removeFromLeft (22);
        const auto label = top.removeFromLeft (title[0] == 'I' ? 24 : 34);
        auto& button = ui.add (new TextButton (std::string()), top.removeFromLeft (92));
        button.textSize = 13.0f;
        button.dynamicText = [plug, param] { return cx::upper (plug->fx->params[(size_t) param].labels[(size_t) cx::roundInt (plug->value (param))]); };
        button.onClick = [plug, param]
        {
            const auto count = (int) plug->fx->params[(size_t) param].labels.size();
            plug->set (param, (float) ((cx::roundInt (plug->value (param)) + 1) % count));
        };
        ui.paint ([label, title] (Canvas& g) { Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink, Align::Near), title, label.r(), 0.25f); });
    };
    picker ("IN", VocalStripFx::inCh);
    picker ("OUT", VocalStripFx::outCh);
    const auto powerLabel = top.removeFromRight (90);
    ui.add (new LedToggle ([plug] { return plug->value (VocalStripFx::power) >= 0.5f; },
                           [plug] (bool on) { plug->set (VocalStripFx::power, on ? 1.0f : 0.0f); }),
            Box (powerLabel.x - 14, powerLabel.y, 44, 30)).colour = ui.accent;
    ui.paint ([powerLabel] (Canvas& g)
    {
        Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink, Align::Near), "POWER", powerLabel.withTrimmedLeft (38).r(), 0.25f);
    });
    area.removeFromTop (16);

    // The bars by the titles: the voice the denoiser hears, the gate, the gain reduction of the de-esser and compressor.
    // They rise at once and fall back slowly.
    auto& fx = static_cast<VocalStripFx&> (ui.fx);
    auto smoothed = [] (std::function<float()> source)
    {
        auto shown = std::make_shared<float> (0.0f);
        return [source, shown]
        {
            *shown = std::max (source(), *shown - 0.04f);
            return *shown;
        };
    };
    const auto blue = Hud::rgb (0xff3d9bff), green = Hud::rgb (0xff5fcf6a), orange = Hud::rgb (0xffff7a2e), pink = Hud::rgb (0xffff5c8a),
               violet = Hud::rgb (0xffa35cff), teal = Hud::rgb (0xff19c6b7), amber = Hud::rgb (0xffffb020);
    using V = VocalStripFx;
    const std::vector<std::vector<Card>> rows
    {
        { { "INPUT", -1, { { V::trim, "TRIM" } }, {}, blue },
          { "LOW CUT", V::lcOn, { { V::lcFreq, "FREQ" } }, {}, blue },
          { "DENOISE", V::dnOn, { { V::dnAmt, "AMOUNT" } }, smoothed ([&fx] { return fx.voiceProbability(); }), green, V::dnMode },
          { "GATE", V::gtOn, { { V::gtThr, "THRESH" }, { V::gtRange, "RANGE" }, { V::gtRel, "RELEASE" } },
            [&fx, plug] { return plug->value (V::gtOn) >= 0.5f && fx.gateOpen.load() ? 1.0f : 0.0f; }, green },
          { "DE-ESSER", V::dsOn, { { V::dsFreq, "FREQ" }, { V::dsThr, "THRESH" }, { V::dsAmt, "RANGE" } },
            smoothed ([&fx] { return fx.takeEssReduction() / 12.0f; }), pink } },
        { { "TONE EQ", V::eqOn, { { V::eqLow, "BODY" }, { V::eqMud, "MUD" }, { V::eqPres, "PRESENCE" }, { V::eqAir, "AIR" } }, {}, amber },
          { "LEVELER", V::lvOn, { { V::lvAmt, "AMOUNT" } }, {}, amber },
          { "COMPRESSOR", V::cpOn, { { V::cpThr, "THRESH" }, { V::cpRatio, "RATIO" }, { V::cpAtt, "ATTACK" }, { V::cpRel, "RELEASE" }, { V::cpMakeup, "MAKEUP" } },
            smoothed ([&fx] { return fx.takeCompReduction() / 20.0f; }), orange } },
        { { "SATURATION", V::saOn, { { V::saDrive, "DRIVE" }, { V::saMix, "MIX" } }, {}, orange },
          { "REVERB", V::rvOn, { { V::rvSize, "SIZE" }, { V::rvDamp, "DAMP" }, { V::rvPre, "PRE-DLY" }, { V::rvMix, "MIX" } }, {}, violet },
          { "DELAY", V::dlOn, { { V::dlTime, "TIME" }, { V::dlFb, "FEEDBACK" }, { V::dlMix, "MIX" } }, {}, violet },
          { "LIMITER", V::limOn, { { V::limCeil, "CEILING" }, { V::outGain, "OUTPUT" } }, {}, teal } },
    };

    auto slotsOf = [] (const Card& c) { return (int) c.knobs.size() + (c.choice >= 0 ? 1 : 0); };
    constexpr float rowHeight = 150.0f, gap = 14.0f;
    for (auto& row : rows)
    {
        auto cards = area.removeFromTop (rowHeight);
        area.removeFromTop (gap);
        float weights = 0.0f;
        for (auto& c : row)
            weights += (float) slotsOf (c) + 1.4f;
        const auto usable = cards.w - gap * (float) (row.size() - 1);
        for (auto& card : row)
        {
            const auto r = cards.removeFromLeft (usable * ((float) slotsOf (card) + 1.4f) / weights);
            cards.removeFromLeft (gap);
            const auto title = card.title;
            const auto colour = card.colour;
            const auto hasOn = card.on >= 0;
            const auto on = card.on;
            const auto hasMeter = (bool) card.meter;
            ui.paint ([r, title, colour, hasOn, hasMeter, plug, on] (Canvas& g)
            {
                const auto lit = ! hasOn || plug->value (on) >= 0.5f;
                Soft::raised (g, r.r(), 10.0f);
                if (! hasMeter)
                    g.FillRect (Hud::alpha (colour, lit ? 0.9f : 0.3f), Rect (r.x + 14.0f, r.y + 29.0f, r.x + 14.0f + 26.0f, r.y + 31.0f));
                Hud::spacedText (g, Hud::font (12.0f, true, lit ? Soft::ink : Soft::inkDim, Align::Near), title,
                                 Rect (r.x + 14.0f, r.y + 8.0f, r.right() - 56.0f, r.y + 28.0f), 0.14f);
            });
            if (hasOn)
                ui.add (new LedToggle ([plug, on] { return plug->value (on) >= 0.5f; },
                                       [plug, on] (bool state) { plug->set (on, state ? 1.0f : 0.0f); }),
                        Box (r.right() - 52, r.y + 6, 44, 26)).colour = colour;

            if (card.meter)
            {
                const Box bar (r.x + 14, r.y + 27, r.w - 28, 5);
                auto source = std::make_shared<std::function<float()>> (card.meter);
                auto value = std::make_shared<float> (0.0f);
                ui.add (new Painter ([value, colour] (Canvas& g, const Rect& b)
                {
                    Soft::inset (g, b, 3.0f);
                    g.FillRect (Hud::alpha (colour, 0.95f), Rect (b.L + 1.0f, b.T + 1.0f, b.L + 1.0f + (b.W() - 2.0f) * cx::clamp (0.0f, 1.0f, *value), b.B - 1.0f));
                }, [source, value]
                {
                    *value = (*source)();
                    return std::to_string (cx::roundInt (*value * 30.0f));
                }), bar);
            }

            // The knobs: evenly across the card, under the title; each with its name and its value
            auto knobArea = Box (r.x + 6, r.y + 40, r.w - 12, 66);
            const auto w = knobArea.w / (float) slotsOf (card);
            for (auto& [param, label] : card.knobs)
            {
                auto& k = ui.knob (param, label, knobArea.removeFromLeft (w).withSizeKeepingCentre (62, 62).withY (r.y + 40), plug->fx->params[(size_t) param].def);
                k.colour = colour;
                const auto p = param;
                k.valueLine = [plug, p]
                {
                    const auto& d = plug->fx->params[(size_t) p];
                    return d.text (plug->value (p)) + (d.unit.empty() ? std::string() : " " + d.unit);
                };
            }
            if (card.choice >= 0)
            {
                const auto slot = knobArea.removeFromLeft (w);
                const auto choice = card.choice;
                const auto box = slot.withSizeKeepingCentre (62, 62).withY (r.y + 40);
                auto& button = ui.add (new TextButton (std::string()), slot.withSizeKeepingCentre (76, 30).withY (r.y + 40 + 16));
                button.textSize = 13.0f;
                button.dynamicText = [plug, choice] { return cx::upper (plug->fx->params[(size_t) choice].labels[(size_t) cx::roundInt (plug->value (choice))]); };
                button.onClick = [plug, choice]
                {
                    const auto count = (int) plug->fx->params[(size_t) choice].labels.size();
                    plug->set (choice, (float) ((cx::roundInt (plug->value (choice)) + 1) % count));
                };
                ui.paint ([box] (Canvas& g) { Hud::drawKnobLabel (g, box.r(), "MODE", Hud::rgb (0xff4a566c)); });
            }
        }
    }

    // The live signal graph; the gate's threshold on it while the gate is on
    auto& scope = ui.scope (area);
    scope.thresholdDb = [plug] { return plug->value (VocalStripFx::gtOn) >= 0.5f ? plug->value (VocalStripFx::gtThr) : -60.0f; };
}

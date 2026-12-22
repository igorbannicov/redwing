#include "Editor.h"
#include "Panels.h"
#include "Visuals.h"

namespace
{
    constexpr float gap = 10, headerH = 24, knobW = 72, knobH = 90, stepW = 64, keyboardH = 84, rowH = 122, modStripH = 30;
    constexpr int maxUndo = 100;
}

// The arrow between a matrix slot's source and target
class ArrowLabel : public CControl
{
public:
    explicit ArrowLabel (Editor& e) : CControl (e) { SetIgnoreMouse (true); }
    void Draw (Canvas& g) override { Hud::drawArrow (g, mRECT.MW() - 7.0f, mRECT.MH(), mRECT.MW() + 7.0f, Hud::dim); }
};

Editor::Editor (SynthPlugin& p)
    : juce::AudioProcessorEditor (p), plug (p), model (*p.model), engine (p.engine)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (content);
    content.setSize (baseWidth, baseHeight);
    layout();

    // The window takes any size at the base proportions (70-300 %); the contents scale to it
    setSize (baseWidth, baseHeight + (int) Hud::headerBand);
    setResizable (true, true);
    setResizeLimits (868, 642, 3720, 2748);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) (baseHeight + Hud::headerBand));
    startTimerHz (30);
}

Editor::~Editor()
{
    stopTimer();
    releasePianoKeys();
}

void Editor::resized()
{
    const auto s = (float) getWidth() / (float) baseWidth;
    content.setTransform (juce::AffineTransform::scale (s).translated (0.0f, Hud::headerBand * s));
}

void Editor::paint (juce::Graphics& g)
{
    const auto s = (float) getWidth() / (float) baseWidth;
    g.addTransform (juce::AffineTransform::scale (s));
    Hud::paintHeaderBand (g, (float) baseWidth, "SYNTH");
}

bool Editor::browserOpen() const { return browser != nullptr && ! browser->IsHidden(); }

//==============================================================================
void Editor::layout()
{
    auto knob = [this] (int id, Knob::Style style = Knob::rotary) -> Knob&
    {
        auto& k = make<Knob> (*this, id, style);
        knobs.push_back (&k);
        byId[Params::def (id).id] = &k;
        return k;
    };
    auto choiceButtons = [this] (int id, std::vector<std::string> labels, int columns = 0)
    {
        byId[Params::def (id).id] = &make<ButtonRow> (*this, std::move (labels), columns, id);
    };
    auto stepper = [this] (int id) -> Stepper&
    {
        auto& s = make<Stepper> (*this, id);
        byId[Params::def (id).id] = &s;
        return s;
    };
    auto addCombo = [this] (int id, const std::string& caption)
    {
        auto& box = make<ChoiceBox> (*this, id);
        if (! caption.empty())
            comboLabels.push_back ({ &box, caption });
        byId[Params::def (id).id] = &box;
    };

    // Top bar
    pageTabs = &make<ButtonRow> (*this, std::vector<std::string> { "SYNTH", "MOD", "ARP", "FX" });
    pageTabs->onPick = [this] (int i) { showPage (i); };
    auto& presetBar = make<PresetBar> (*this);
    undoButton = &make<TextButton> (*this, "Undo");
    redoButton = &make<TextButton> (*this, "Redo");
    undoButton->onClick = [this] { undo(); };
    redoButton->onClick = [this] { redo(); };
    abTabs = &make<ButtonRow> (*this, std::vector<std::string> { "A", "B" });
    abTabs->setSelected (model.getAbSlot());
    abTabs->onPick = [this] (int slot) { commitUndo(); model.selectAb (slot); commitUndo(); };
    abCopy = &make<TextButton> (*this, "A \xe2\x86\x92 B");
    abCopy->SetTooltip ("Copy this sound to the other slot");
    abCopy->onClick = [this] { model.copyAbToOther(); };
    abCopy->caption = [this] { return model.getAbSlot() == 0 ? std::string ("A \xe2\x86\x92 B") : std::string ("B \xe2\x86\x92 A"); };
    tempo = &stepper (Pid::tempo);

    // SYNTH: oscillators, filters, envelopes, voice, master
    const std::vector<std::string> oscWaves { "saw", "square", "tri", "sine", "WT" };
    for (int o = 0; o < 2; ++o)
    {
        const auto pre = "osc" + std::to_string (o + 1);
        choiceButtons (Pid::osc (o, Pid::wave), oscWaves);
        stepper (Pid::osc (o, Pid::oct));
        stepper (Pid::osc (o, Pid::semi));
        stepper (Pid::osc (o, Pid::unison));
        for (auto f : { Pid::detune, Pid::level, Pid::pos })
            knob (Pid::osc (o, f));
        auto& table = make<TableBox> (*this, o);
        comboLabels.push_back ({ &table, "Table" });
        byId[pre + "Table"] = &table;
    }
    choiceButtons (Pid::osc2Sync, { "Free", "Sync" });

    choiceButtons (Pid::filterType, { "LP", "HP", "BP", "LP24", "HP24", "Notch" }, 3);
    choiceButtons (Pid::filter2Type, { "Off", "LP", "HP", "BP", "LP24", "HP24", "Notch" }, 4);
    choiceButtons (Pid::filterRouting, { "Serial", "Parallel" });

    // One bank of ADSR + curve faders, switched between the amp, filter and mod envelopes
    for (int i = 0; i < 4; ++i)
        envFaders[i] = &knob (Pid::aAttack + i, Knob::vertical);
    envFaders[4] = &knob (Pid::aCurve, Knob::vertical);

    envGraph = &make<EnvGraph> (*this);
    envTabs = &make<ButtonRow> (*this, std::vector<std::string> { "AMP", "FILTER", "MOD" });
    envTabs->onPick = [this] (int tab)
    {
        for (int i = 0; i < 4; ++i)
            envFaders[i]->attachTo (EnvGraph::firstOf (tab) + i);
        envFaders[4]->attachTo (EnvGraph::curveOf (tab));
        envGraph->setEnvelope (tab);
    };
    byId["osc1View"] = &make<WaveView> (*this, 0);
    byId["osc2View"] = &make<WaveView> (*this, 1);

    choiceButtons (Pid::voiceMode, { "Poly", "Mono", "Leg" });
    stepper (Pid::bendRange);
    stepper (Pid::voices);
    choiceButtons (Pid::quality, { "Normal", "High" });
    choiceButtons (Pid::mpe, { "MPE off", "MPE" });
    byId["tuning"] = &make<TuningBox> (*this);
    byId["quality"]->SetTooltip ("High: the voices run at twice the sample rate (less aliasing, about twice the CPU)");
    byId["mpe"]->SetTooltip ("MPE (lower zone): channel 1 is global, every other channel is one note with its own bend (48 st), pressure and timbre (CC 74). Saved with the project, not with presets");

    // MOD: LFOs and the matrix
    const std::vector<std::string> lfoShapes { "sine", "tri", "saw", "square", "S&H" };
    choiceButtons (Pid::lfoShape, lfoShapes);
    choiceButtons (Pid::lfo2Shape, lfoShapes);
    choiceButtons (Pid::lfoTarget, { "Cutoff", "Pitch" });
    choiceButtons (Pid::lfoSync, { "Free", "Sync" });
    choiceButtons (Pid::lfo2Sync, { "Free", "Sync" });
    choiceButtons (Pid::lfoMode, { "Retrig", "Free" });
    choiceButtons (Pid::lfo2Mode, { "Retrig", "Free" });
    for (auto id : { "lfoMode", "lfo2Mode" })
        byId[id]->SetTooltip ("Retrig: the cycle starts at Phase on every note. Free: one cycle for all voices (on the beat when synced)");
    addCombo (Pid::lfoDiv, {});
    addCombo (Pid::lfo2Div, {});
    byId["lfoView"] = &make<LfoView> (*this);
    for (int m = 0; m < numMacros; ++m)
        knob (Pid::macro1 + m);

    for (int i = 0; i < numModSlots; ++i)
    {
        const auto n = std::to_string (i + 1);
        byId["mod" + n + "Num"] = &make<Label> (*this, n, 15.0f, true, Hud::dim);
        byId["mod" + n + "Arrow"] = &make<ArrowLabel> (*this);
        addCombo (Pid::modSrc (i), {});
        addCombo (Pid::modDst (i), {});
        knob (Pid::modAmt (i), Knob::horizontal);
    }

    // ARP
    choiceButtons (Pid::arpOn, { "Off", "On" });
    choiceButtons (Pid::arpLatch, { "Free", "Latch" });
    byId["signal"] = &make<LevelHistory> (*this);
    choiceButtons (Pid::arpMode, { "Up", "Down", "U/D", "Rnd" });
    stepper (Pid::arpOctaves);
    stepper (Pid::arpSteps);
    byId["arpGrid"] = &make<StepGrid> (*this);
    addCombo (Pid::arpRate, "Rate");
    addCombo (Pid::gatePattern, "Pattern");
    addCombo (Pid::gateRate, "Rate");

    // FX
    choiceButtons (Pid::distType, { "Off", "Drive", "Clip", "Crush" });
    choiceButtons (Pid::modFxType, { "Chorus", "Flanger", "Phaser" });
    choiceButtons (Pid::limiter, { "Off", "On" });
    addCombo (Pid::delaySync, "Note");
    choiceButtons (Pid::delayMode, { "Sync", "Time" });
    choiceButtons (Pid::delayPingPong, { "Stereo", "Ping-Pong" });
    choiceButtons (Pid::compOn, { "Off", "On" });
    byId["scope"] = &make<Scope> (*this);
    byId["spectrum"] = &make<Spectrum> (*this);

    for (auto id : { Pid::cutoff, Pid::reso, Pid::filterEnv, Pid::drive, Pid::cutoff2, Pid::reso2, Pid::fmAmount, Pid::subLevel,
                     Pid::noiseLevel, Pid::glide, Pid::velocity, Pid::width, Pid::master, Pid::lfoRate, Pid::lfoAmount, Pid::lfo2Rate,
                     Pid::arpLength, Pid::gateDepth, Pid::distAmount, Pid::distTone, Pid::modRate, Pid::modDepth, Pid::chorusMix,
                     Pid::delayFeedback, Pid::delayMix, Pid::reverbDecay, Pid::reverbDamp, Pid::reverbMix, Pid::eqLow, Pid::eqMidFreq,
                     Pid::eqMid, Pid::eqHigh, Pid::lfoPhase, Pid::lfoDelay, Pid::lfo2Phase, Pid::lfo2Delay, Pid::delayTime, Pid::delayTone,
                     Pid::reverbPreDelay, Pid::reverbSize, Pid::reverbWidth, Pid::compThreshold, Pid::compRatio, Pid::compAttack,
                     Pid::compRelease, Pid::compGain })
        knob (id);

    // Mod sources to drag onto knobs, above the keyboard on every page
    for (int src = srcOff + 1; src < numSources; ++src)
        modChips.push_back (&make<ModChip> (*this, src));

    auto& keyboard = make<Keyboard> (*this);
    browser = &make<PresetBrowser> (*this);
    browser->Hide (true);
    saveDialog = &make<SaveDialog> (*this);
    saveDialog->Hide (true);
    ghost = &make<DragGhost> (*this);

    //------------------------------------------------------------------ placement (base size 1240 x 880)
    auto place = [this] (CControl* c, Box r)
    {
        c->SetTargetAndDrawRECTs (r.r());
        if (layoutPage >= 0)
            pageOf[c] = layoutPage;
    };
    auto placeId = [this, &place] (const std::string& id, Box r) { place (byId.at (id), r); };
    auto knobAt = [&placeId] (const std::string& id, Box& r, float w = knobW + 6)
    {
        placeId (id, r.removeFromLeft (w).withSizeKeepingCentre (knobW, knobH));
    };

    // Lays a section out: header, then items left to right, vertically centred
    auto addSection = [this] (const std::string& title, Box bounds)
    {
        sections.push_back ({ title, bounds, layoutPage });
        return bounds.withTrimmedTop (headerH).reduced (10, 4);
    };

    // Top bar, on every page
    layoutPage = -1;
    place (pageTabs, { 196, 13, 280, 28 });
    place (&presetBar, { 488, 11, 372, 30 });
    place (undoButton, { 870, 11, 50, 30 });
    place (redoButton, { 924, 11, 50, 30 });
    place (abTabs, { 988, 13, 64, 28 });
    place (abCopy, { 1056, 11, 62, 30 });
    placeId ("tempo", { baseWidth - gap - 80, 4, 80, 46 });
    place (browser, { gap, 56, baseWidth - 2 * gap, 684 });
    place (saveDialog, { 0, 0, (float) baseWidth, (float) baseHeight });
    place (ghost, { 0, 0, (float) baseWidth, (float) baseHeight });

    const float col2 = 625, colW = 605, fullW = baseWidth - 2 * gap;
    const float contentBottom = baseHeight - keyboardH - modStripH - 3 * gap;   // pages end here; then the mod strip, the keyboard
    const float row1 = 56, row2 = row1 + rowH + gap, row3 = row2 + rowH + gap, row4 = row3 + rowH + gap, row5 = row4 + rowH + gap;

    //------------------------------------------------------------------ SYNTH
    layoutPage = 0;
    // Two oscillators side by side over two rows: controls on the left, the big wavetable display on the right
    for (int o = 0; o < 2; ++o)
    {
        const auto pre = "osc" + std::to_string (o + 1);
        auto r = addSection ("OSC " + std::to_string (o + 1), { o == 0 ? gap : col2, row1, colW, 2 * rowH + gap });
        auto left = r.removeFromLeft (320);
        r.removeFromLeft (10);

        placeId (pre + "Wave", left.removeFromTop (40).withSizeKeepingCentre (220, 30));
        // Osc 2: the steppers and Free/Sync side by side, centred together
        auto steppers = left.removeFromTop (58).withSizeKeepingCentre (3 * stepW + 2 * 8 + (o == 1 ? 108 : 0), 46);
        if (o == 1)
            placeId ("osc2Sync", steppers.removeFromRight (100).withSizeKeepingCentre (100, 28).translated (0, 8));
        for (auto id : { "Oct", "Semi", "Unison" })
        {
            placeId (pre + id, steppers.removeFromLeft (stepW));
            steppers.removeFromLeft (8);
        }

        auto knobRow = left.withSizeKeepingCentre ((o == 1 ? 4 : 3) * (knobW + 2), knobH + 6);
        for (auto id : { "Detune", "Level", "Pos" })
            knobAt (pre + id, knobRow, knobW + 2);
        if (o == 1)
            knobAt ("fmAmount", knobRow, knobW + 2);

        // Table choice on top of the display (its caption is drawn above it)
        placeId (pre + "Table", r.removeFromTop (44).removeFromBottom (26));
        r.removeFromTop (6);
        placeId (pre + "View", r.withTrimmedBottom (2));
    }

    {
        auto r = addSection ("FILTER 1", { gap, row3, colW, rowH });
        placeId ("filterType", r.removeFromLeft (156).withSizeKeepingCentre (156, 56));
        r.removeFromLeft (16);
        placeId ("cutoff", r.removeFromLeft (96).withSizeKeepingCentre (96, knobH));
        for (auto id : { "reso", "filterEnv", "drive" })
            knobAt (id, r);
    }

    {
        auto r = addSection ("FILTER 2", { col2, row3, colW, rowH });
        placeId ("filter2Type", r.removeFromLeft (200).withSizeKeepingCentre (200, 56));
        r.removeFromLeft (16);
        placeId ("cutoff2", r.removeFromLeft (96).withSizeKeepingCentre (96, knobH));
        knobAt ("reso2", r);
        r.removeFromLeft (16);
        placeId ("filterRouting", r.removeFromLeft (150).withSizeKeepingCentre (150, 28));
    }

    {
        const Box bounds { gap, row4, colW, 2 * rowH + gap };
        auto r = addSection ("ENVELOPE", bounds);
        place (envTabs, { bounds.right() - 220, bounds.y + 4, 210, 22 });
        r.removeFromLeft (4);
        for (auto* f : envFaders)
            place (f, r.removeFromLeft (78).withSizeKeepingCentre (72, r.h - 10));
        r.removeFromLeft (10);
        place (envGraph, r.reduced (0, 14));
    }

    {
        auto r = addSection ("SUB / NOISE", { col2, row4, 200, rowH });
        r.removeFromLeft (6);
        knobAt ("subLevel", r, knobW + 14);
        knobAt ("noiseLevel", r);
    }

    {
        auto r = addSection ("VOICE", { col2 + 210, row4, 395, rowH });
        placeId ("voiceMode", r.removeFromLeft (120).withSizeKeepingCentre (120, 28));
        r.removeFromLeft (4);
        knobAt ("glide", r);
        placeId ("bendRange", r.removeFromLeft (stepW + 10).withSizeKeepingCentre (stepW + 10, 46));
        placeId ("voices", r.removeFromLeft (stepW + 10).withSizeKeepingCentre (stepW + 10, 46));
    }

    {
        // Velocity, width and volume; then the quality, MPE and the tuning, stacked
        auto r = addSection ("MASTER", { col2, row5, colW, rowH });
        for (auto id : { "velocity", "width", "master" })
            knobAt (id, r, knobW + 8);
        r.removeFromLeft (12);
        auto column = r.removeFromLeft (150);
        placeId ("quality", column.removeFromTop (column.h / 2).withSizeKeepingCentre (150, 28));
        placeId ("mpe", column.withSizeKeepingCentre (150, 28));
        r.removeFromLeft (12);
        comboLabels.push_back ({ byId.at ("tuning"), "Tuning" });
        placeId ("tuning", r.withSizeKeepingCentre (r.w, 26).translated (0, 8));
    }

    //------------------------------------------------------------------ MOD
    layoutPage = 1;
    // The LFOs full width: shape (and LFO 1's own target), rate, amount, phase, fade-in delay, sync, retrig/free
    for (int n = 0; n < 2; ++n)
    {
        const std::string pre = n == 0 ? "lfo" : "lfo2";
        auto r = addSection (n == 0 ? "LFO 1" : "LFO 2  (matrix only)", { gap, n == 0 ? row1 : row2, fullW, rowH });
        auto column = r.removeFromLeft (200);
        placeId (pre + "Shape", (n == 0 ? column.removeFromTop (column.h / 2) : column).withSizeKeepingCentre (200, 28));
        if (n == 0)
            placeId ("lfoTarget", column.withSizeKeepingCentre (140, 28));
        r.removeFromLeft (30);
        knobAt (pre + "Rate", r, knobW + 20);
        if (n == 0)
            knobAt ("lfoAmount", r, knobW + 20);
        else
            r.removeFromLeft (knobW + 20);
        knobAt (pre + "Phase", r, knobW + 20);
        knobAt (pre + "Delay", r, knobW + 20);
        r.removeFromLeft (30);
        auto sync = r.removeFromLeft (110);
        placeId (pre + "Sync", sync.removeFromTop (sync.h / 2).withSizeKeepingCentre (110, 28));
        placeId (pre + "Div", sync.withSizeKeepingCentre (110, 28));
        r.removeFromLeft (30);
        placeId (pre + "Mode", r.removeFromLeft (150).withSizeKeepingCentre (150, 28));
    }

    {
        auto r = addSection ("MACROS  (matrix sources)", { gap, row3, colW, rowH });
        r.removeFromLeft (30);
        for (int m = 1; m <= numMacros; ++m)
            knobAt ("macro" + std::to_string (m), r, knobW + 60);
    }

    {
        auto r = addSection ("LFO VIEW", { col2, row3, colW, rowH });
        placeId ("lfoView", r.reduced (0, 2));
    }

    {
        auto r = addSection ("MOD MATRIX", { gap, row4, fullW, contentBottom - row4 });
        const auto slotH = std::floor (r.h / numModSlots);
        for (int i = 1; i <= numModSlots; ++i)
        {
            const auto n = std::to_string (i);
            auto line = r.removeFromTop (slotH);
            placeId ("mod" + n + "Num", line.removeFromLeft (40).withSizeKeepingCentre (40, 28));
            placeId ("mod" + n + "Src", line.removeFromLeft (190).withSizeKeepingCentre (190, 28));
            placeId ("mod" + n + "Arrow", line.removeFromLeft (40).withSizeKeepingCentre (40, 28));
            placeId ("mod" + n + "Dst", line.removeFromLeft (190).withSizeKeepingCentre (190, 28));
            line.removeFromLeft (30);
            placeId ("mod" + n + "Amt", line.removeFromLeft (560).withSizeKeepingCentre (560, 30));
        }
    }

    //------------------------------------------------------------------ ARP
    layoutPage = 2;
    {
        auto r = addSection ("ARP", { gap, row1, 780, rowH });
        auto column = r.removeFromLeft (150);
        placeId ("arpOn", column.removeFromTop (column.h / 2).withSizeKeepingCentre (90, 28));
        placeId ("arpMode", column.withSizeKeepingCentre (150, 28));
        r.removeFromLeft (24);
        placeId ("arpOctaves", r.removeFromLeft (stepW).withSizeKeepingCentre (stepW, 46));
        r.removeFromLeft (24);
        placeId ("arpRate", r.removeFromLeft (90).withSizeKeepingCentre (90, 26).translated (0, 8));
        r.removeFromLeft (24);
        knobAt ("arpLength", r);
        r.removeFromLeft (16);
        placeId ("arpLatch", r.removeFromLeft (120).withSizeKeepingCentre (120, 28));
    }

    {
        auto r = addSection ("GATE", { 800, row1, 430, rowH });
        auto column = r.removeFromLeft (110);
        placeId ("gatePattern", column.removeFromTop (column.h / 2).withTrimmedTop (18).withSizeKeepingCentre (110, 24));
        placeId ("gateRate", column.withTrimmedTop (18).withSizeKeepingCentre (110, 24));
        r.removeFromLeft (40);
        knobAt ("gateDepth", r);
    }

    {
        auto r = addSection ("ARP STEPS", { gap, row2, fullW, 130 });
        placeId ("arpSteps", r.removeFromLeft (stepW + 10).withSizeKeepingCentre (stepW + 10, 46));
        r.removeFromLeft (10);
        placeId ("arpGrid", r.withSizeKeepingCentre (r.w, 86));
    }

    {
        const auto top = row2 + 130 + gap;
        auto r = addSection ("OUTPUT LEVEL  (last 3 s)", { gap, top, fullW, contentBottom - top });
        placeId ("signal", r.reduced (0, 2));
    }

    //------------------------------------------------------------------ FX
    layoutPage = 3;
    {
        auto r = addSection ("DIST", { gap, row1, 350, rowH });
        placeId ("distType", r.removeFromLeft (170).withSizeKeepingCentre (170, 30));
        r.removeFromLeft (10);
        knobAt ("distAmount", r);
        knobAt ("distTone", r);
    }

    {
        auto r = addSection ("MOD FX", { 370, row1, 470, rowH });
        placeId ("modFxType", r.removeFromLeft (200).withSizeKeepingCentre (200, 30));
        r.removeFromLeft (10);
        for (auto id : { "modRate", "modDepth", "chorusMix" })
            knobAt (id, r, knobW + 8);
    }

    {
        auto r = addSection ("LIMITER", { 850, row1, 380, rowH });
        placeId ("limiter", r.withSizeKeepingCentre (120, 30));
    }

    {
        // Sync/Time over the note choice; the time knob counts in Time mode
        auto r = addSection ("DELAY", { gap, row2, colW, rowH });
        auto column = r.removeFromLeft (120);
        placeId ("delayMode", column.removeFromTop (column.h / 2).withSizeKeepingCentre (120, 28));
        placeId ("delaySync", column.withSizeKeepingCentre (100, 26).translated (0, 6));
        r.removeFromLeft (6);
        for (auto id : { "delayTime", "delayFeedback", "delayTone", "delayMix" })
            knobAt (id, r, knobW + 4);
        r.removeFromLeft (6);
        placeId ("delayPingPong", r.withSizeKeepingCentre (r.w, 28));
    }

    {
        auto r = addSection ("REVERB", { col2, row2, colW, rowH });
        r.removeFromLeft (16);
        for (auto id : { "reverbPreDelay", "reverbSize", "reverbDecay", "reverbDamp", "reverbWidth", "reverbMix" })
            knobAt (id, r, knobW + 22);
    }

    {
        auto r = addSection ("EQ", { gap, row3, colW, rowH });
        r.removeFromLeft (40);
        for (auto id : { "eqLow", "eqMidFreq", "eqMid", "eqHigh" })
            knobAt (id, r, knobW + 60);
    }

    {
        auto r = addSection ("COMPRESSOR", { col2, row3, colW, rowH });
        placeId ("compOn", r.removeFromLeft (100).withSizeKeepingCentre (100, 28));
        r.removeFromLeft (14);
        for (auto id : { "compThreshold", "compRatio", "compAttack", "compRelease", "compGain" })
            knobAt (id, r, knobW + 20);
    }

    {
        const auto height = contentBottom - row4;
        auto r = addSection ("OSCILLOSCOPE", { gap, row4, colW, height });
        placeId ("scope", r.reduced (0, 2));
        r = addSection ("SPECTRUM", { col2, row4, colW, height });
        placeId ("spectrum", r.reduced (0, 2));
    }

    layoutPage = -1;
    {
        // Mod strip: caption, then the source chips
        Box strip { gap, contentBottom + gap, fullW, modStripH };
        modStripCaption = strip.removeFromLeft (176);
        const auto chipW = std::floor (strip.w / (float) modChips.size());
        for (auto* chip : modChips)
            place (chip, strip.removeFromLeft (chipW));
    }
    place (&keyboard, { gap, baseHeight - keyboardH - gap, fullW, keyboardH });

    lastState = model.snapshot();
    showPage (0);
}

//==============================================================================
void Editor::showPage (int newPage)
{
    page = newPage;
    pageTabs->setSelected (page);
    for (auto& [control, p] : pageOf)
        control->Hide (p != page);
    content.repaint();
}

void Editor::toggleBrowser()
{
    const auto open = ! browserOpen();
    browser->Hide (! open);
    if (open)
    {
        browser->search.text.clear();
        browser->refresh();
        focus = &browser->search;
    }
    else if (focus == &browser->search)
        focus = nullptr;
    content.repaint();
}

void Editor::openSaveDialog()
{
    saveDialog->open();
    content.repaint();
}

//==============================================================================
void Editor::commitUndo()
{
    auto now = model.snapshot();
    if (now == lastState)
        return;

    undoStack.push_back (std::move (lastState));
    if ((int) undoStack.size() > maxUndo)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
    lastState = std::move (now);
}

void Editor::restoreState (const Model::Snapshot& state)
{
    model.restore (state);
    lastState = model.snapshot();
}

void Editor::undo()
{
    commitUndo();
    if (undoStack.empty())
        return;

    redoStack.push_back (lastState);
    auto state = std::move (undoStack.back());
    undoStack.pop_back();
    restoreState (state);
}

void Editor::redo()
{
    if (redoStack.empty())
        return;

    undoStack.push_back (lastState);
    auto state = std::move (redoStack.back());
    redoStack.pop_back();
    restoreState (state);
}

//==============================================================================
void Editor::dragSourceMoved (int source, float x, float y)
{
    dragSource = source;
    dragX = x;
    dragY = y;

    Knob* target = nullptr;
    for (auto* k : knobs)
        if (! k->IsHidden() && k->getDest() != dstOff && k->GetRECT().Contains (x, y))
            target = k;
    dropTarget = target;
}

void Editor::dragSourceDropped (int source, float x, float y)
{
    dragSourceMoved (source, x, y);
    auto* target = dropTarget;
    dropTarget = nullptr;
    dragSource = -1;

    if (target == nullptr)
        return;
    if (ModMatrix::assign (plug, source, target->getDest()) == 0)
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, juce::String::fromUTF8 (tr ("Modulation")),
                                                juce::String::fromUTF8 (tr ("All matrix slots are in use. Free one on the MOD page or double-click a dot next to a knob.")));
    target->refreshMods();
    commitUndo();
}

//==============================================================================
// Typing: our own text fields get the keys; Ctrl+Z / Ctrl+Y / Escape work otherwise
bool Editor::typeKey (const KeyPress& key)
{
    if (focus != nullptr)
    {
        if (browserOpen() && focus == &browser->search)
            return browser->key (key);
        return focus->key (key);
    }
    if (key.C && key.VK == kVK_Z && ! key.S) { undo(); return true; }
    if (key.C && (key.VK == kVK_Y || (key.VK == kVK_Z && key.S))) { redo(); return true; }
    if (key.VK == kVK_ESCAPE && browserOpen()) { toggleBrowser(); return true; }
    return false;
}

// Computer keyboard as a piano: A W S E D F T G Y H U J K O L P ; from C5
static const int pianoKeys[] { 'A', 'W', 'S', 'E', 'D', 'F', 'T', 'G', 'Y', 'H', 'U', 'J', 'K', 'O', 'L', 'P', ';' };

bool Editor::keyPressed (const juce::KeyPress& k)
{
    KeyPress key;
    const auto code = k.getKeyCode();
    key.VK = code == juce::KeyPress::returnKey ? kVK_RETURN : code == juce::KeyPress::escapeKey ? kVK_ESCAPE
           : code == juce::KeyPress::backspaceKey ? kVK_BACK : code == juce::KeyPress::upKey ? kVK_UP
           : code == juce::KeyPress::downKey ? kVK_DOWN : code >= 32 && code < 127 ? std::toupper (code) : code;
    const auto text = juce::String::charToString (k.getTextCharacter()).toStdString();
    text.copy (key.utf8, sizeof (key.utf8) - 1);
    key.C = k.getModifiers().isCtrlDown();
    key.A = k.getModifiers().isAltDown();
    key.S = k.getModifiers().isShiftDown();

    if (typeKey (key))
        return true;
    if (key.C || key.A)
        return forwardKeyToHost (k);
    for (auto c : pianoKeys)
        if (key.VK == c)
            return true;   // the note itself starts in keyStateChanged
    return forwardKeyToHost (k);
}

bool Editor::keyStateChanged (bool)
{
    const auto typing = focus != nullptr;
    for (int i = 0; i < (int) std::size (pianoKeys); ++i)
    {
        const auto note = qwertyBase + i;
        const auto mods = juce::ModifierKeys::currentModifiers;
        const auto held = ! typing && ! mods.isCtrlDown() && ! mods.isAltDown() && juce::KeyPress::isKeyCurrentlyDown (pianoKeys[i]);
        if (note > 127 || held == qwertyDown[note])   // NOSONAR: qwertyBase is 72, the note stays within 0..127
            continue;
        qwertyDown[note] = held;
        plug.sendNote (note, held ? 127 : 0);
    }
    return false;
}

void Editor::releasePianoKeys()
{
    for (int note = 0; note < 128; ++note)
        if (qwertyDown[note])
        {
            qwertyDown[note] = false;
            plug.sendNote (note, 0);
        }
}

//==============================================================================
// ~30 times a second: the toolbar state, then every control that shows something redraws if it changed
void Editor::timerCallback()
{
    // Inside a DAW the host's tempo wins: the Tempo stepper is greyed out and ignored
    tempo->enabled = ! engine.tempoFromHost.load();
    undoButton->enabled = canUndo();
    redoButton->enabled = canRedo();
    abTabs->setSelected (model.getAbSlot());

    // Changes without a gesture (host automation, MIDI CC) are taken in silently
    if (! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        lastState = model.snapshot();

    // The section frames hide behind the browser
    if (browserOpen() != lastBrowserOpen)
    {
        lastBrowserOpen = browserOpen();
        content.repaint();
    }

    CControl::pollTree (content);
}

void Editor::drawBackground (Canvas& g)
{
    Hud::drawBackground (g, Rect (0, 0, (float) baseWidth, (float) baseHeight));


    for (auto& sec : sections)
        if (sec.page == page && ! browserOpen())   // their glow would show around the browser
            Hud::drawFrame (g, sec.bounds.r(), Hud::cyan, sec.title);

    const auto caption = Hud::font (12.0f, true, Hud::dim, Align::Near);
    Rect measured;
    const auto sourcesW = g.MeasureText (caption, "MOD SOURCES", measured);
    if (! modChips.empty())
    {
        const auto panel = modChips.front()->GetRECT().Union (modChips.back()->GetRECT()).GetPadded (0.0f, -1.0f, 0.0f, -1.0f);
        Hud::drawPlate (g, panel, false, false);
        for (size_t i = 0; i + 1 < modChips.size(); ++i)   // thin dividers, a bit shorter than the panel
            g.DrawLine (Hud::groove, modChips[i]->GetRECT().R, panel.T + 6.0f, modChips[i]->GetRECT().R, panel.B - 6.0f, nullptr, 1.0f);
    }
    Hud::drawText (g, caption, "MOD SOURCES", modStripCaption.r());
    const auto arrowX = modStripCaption.x + sourcesW + 8.0f;
    Hud::drawArrow (g, arrowX, modStripCaption.cy(), arrowX + 10.0f, Hud::dim);
    Hud::drawText (g, caption, "KNOBS", modStripCaption.translated (sourcesW + 26.0f, 0.0f).r());

    for (auto& [box, text] : comboLabels)
        if (! box->IsHidden())
        {
            const auto b = box->GetRECT();
            Hud::drawText (g, Hud::font (15.0f, false, Hud::text), text.c_str(), Rect (b.L, b.T - 18.0f, b.R, b.T - 2.0f));
        }
}

#include "Editor.h"
#include "Pages.h"
#include <cmath>
#include "../../../Shared/Embedded.h"

#ifdef _WIN32
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace
{
    // Frames of the pages (base coordinates)
    const Box kitFrame { 16, 68, 852, 716 }, pieceFrame { 880, 68, 344, 420 }, feelFrame { 880, 500, 344, 284 };
    const Box mixerFrame { 16, 68, 1096, 716 }, masterFrame { 1124, 68, 100, 716 };
    const Box groovesFrame { 16, 68, 260, 716 }, patternFrame { 288, 68, 936, 500 }, transportFrame { 288, 580, 936, 204 };
    const Box listFrame { 16, 68, 760, 716 }, sideFrame { 788, 68, 436, 716 };

}

// The kit chooser: every drumkit XML in the kits folder (looked up when opened) and "Open kits folder..."
class KitBox : public CControl
{
public:
    explicit KitBox (Editor& e) : CControl (e) {}

    void Draw (Canvas& g) override
    {
        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), mMouseIsOver, false);
        Hud::drawText (g, Hud::font (15.0f, false, shown.empty() ? Hud::dim : Hud::text, Align::Near),
                       shown.empty() ? tr ("Choose a kit") : shown.c_str(), mRECT.GetPadded (-6.0f, 0.0f, -20.0f, 0.0f));
        const auto ax = mRECT.R - 12.0f, ay = mRECT.MH();
        g.FillTriangle (Hud::accent, ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        files = DrumsCore::findKits();
        const auto current = ed.core.getKitFile();
        std::vector<MenuItem> menu;
        for (size_t i = 0; i < files.size(); ++i)
            menu.push_back ({ DrumsCore::kitTitle (files[i]), (int) i, files[i] == current });
        menu.push_back ({ tr ("Open kits folder..."), (int) files.size() });
        showMenu (menu, mRECT, [this] (int tag)
        {
            if (tag >= 0 && tag < (int) files.size() && files[(size_t) tag] != ed.core.getKitFile())
                ed.core.loadKit (files[(size_t) tag]);
            else if (tag == (int) files.size())
                Editor::openKitsFolder();
        });
    }

protected:
    bool poll() override
    {
        const auto file = ed.core.getKitFile();
        return changed (shown, file.empty() ? std::string() : DrumsCore::kitTitle (file));
    }

private:
    std::string shown;
    std::vector<fs::path> files;
};

// MENU in the header: what doesn't belong on a page. The app has Settings in its window menu too; a plugin has only this.
class HeaderMenu : public TextButton
{
public:
    explicit HeaderMenu (Editor& e) : TextButton (e, tr ("MENU"))
    {
        onClick = [this] (const MouseMod&)
        {
            showMenu ({ { tr ("Settings..."), 0 }, { tr ("Export .drumpack pack..."), 1 }, { tr ("Open kits folder..."), 2 }, { tr ("Window size..."), 3 },
                       { ed.plug.download->busy() ? tr ("Stop download") : tr ("Download kits..."), 4 } }, mRECT, [this] (int tag)
            {
                if (tag == 0)
                    ed.showSettings();
                else if (tag == 1)
                    exportPack();
                else if (tag == 2)
                    Editor::openKitsFolder();
                else if (tag == 3)
                    ed.showWindowSizeMenu (mRECT.L, mRECT.B);
                else if (tag == 4 && ed.plug.download->busy())
                    ed.plug.download->stop();
                else if (tag == 4)
                    showKitDownloads();
            });
        };
    }

private:
    // Installed kits are ticked and greyed out; a stopped download shows how much is already here
    void showKitDownloads()
    {
        std::vector<MenuItem> menu;
        for (int i = 0; i < (int) std::size (KitDownload::kits); ++i)
        {
            const auto& k = KitDownload::kits[i];
            const auto installed = KitDownload::xmlOf (k).existsAsFile();
            const auto part = KitDownload::partOf (k);
            const auto size = part.existsAsFile() ? juce::String ((double) part.getSize() / 1.0e9, 1) + " / " : juce::String();
            menu.push_back ({ std::string (k.name) + " (" + (size + juce::String (k.gigabytes, 1)).toStdString() + " GB)" + (size.isEmpty() ? "" : tr (", continue")),
                              i, installed, ! installed });
        }
        showMenu (menu, mRECT, [this] (int i) { ed.plug.download->start (i); });
    }

    void exportPack()
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Drums", juce::String::fromUTF8 (tr ("A pack holds all of the kit's samples. Before you share one, check the licences of the kits inside: some forbid redistribution, and CC BY kits must not be shared in encrypted form only.")),
                                                {}, nullptr, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<juce::Component> (this)] (int)
        {
            if (safe == nullptr)
                return;
            const auto folder = DrumsCore::kitsFolder() / "My Kits";
            std::error_code ec;
            fs::create_directories (folder, ec);
            chooser = std::make_unique<juce::FileChooser> ("Drums", juce::File (juce::String (folder.wstring().c_str())).getChildFile (juce::String::fromUTF8 ((cx::fromPath (ed.core.getKitFile().stem()) + ".drumpack").c_str())), "*.drumpack");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this, safe] (const juce::FileChooser& fc)
            {
                if (safe == nullptr || fc.getResult() == juce::File())
                    return;
                const auto target = cx::toPath (fc.getResult().getFullPathName().toStdString()).replace_extension (".drumpack");
                ed.core.exportPack (target, cx::fromPath (target.stem()));
            });
        }));
    }

    std::unique_ptr<juce::FileChooser> chooser;
};

// Saves what's playing as a kit of its own, under a name typed in place
class SaveKitButton : public TextButton
{
public:
    explicit SaveKitButton (Editor& e) : TextButton (e, tr ("SAVE"))
    {
        setTip (tr ("Save this kit with its swapped drums, mixer and feel. It appears in the kit list under My Kits"));
        onClick = [this] (const MouseMod&)
        {
            const auto current = ed.core.getKitFile();
            CreateTextEntry (Hud::font (15.0f, false, Hud::text, Align::Near), mRECT.GetHShifted (-306.0f).GetHPadded (0.0f).GetFromLeft (300.0f), cx::fromPath (current.stem()).c_str());
        };
    }

    void OnTextEntryCompletion (const char* str) override
    {
        const auto name = cx::trim (str != nullptr ? std::string (str) : std::string());
        if (name.empty())
            return;
        if (const auto error = ed.core.saveKit (ed.core.myKitFile (name), name); ! error.empty())
            setTip (error);
    }
};

Editor::Editor (DrumsPlugin& p) : juce::AudioProcessorEditor (p), plug (p), core (*p.core)
{
    addAndMakeVisible (content);
    content.setSize (baseWidth, baseHeight);
    content.setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (baseWidth, baseHeight + (int) Hud::headerBand);
    layout();

    // The window takes any size at the base proportions; the contents scale to it
    setSize (baseWidth, baseHeight + (int) Hud::headerBand);
    setResizable (true, false);
    setResizeLimits (744, 502, 3720, 2508);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / (double) (baseHeight + Hud::headerBand));
    startTimerHz (30);
}

Editor::~Editor()
{
    stopTimer();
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
    Hud::paintHeaderBand (g, (float) baseWidth, "DRUMS");
}

void Editor::timerCallback()
{
    refresh();
    CControl::pollTree (content);
}

// Right-click anywhere on the background: pick one of three window sizes (multiples of the base 1240 x 800)
void Editor::showWindowSizeMenu (float x, float y)
{
    const auto cur = scale();
    juce::PopupMenu menu;
    const std::pair<const char*, float> sizes[] { { tr ("Small window"), 0.8f }, { tr ("Medium window"), 1.0f }, { tr ("Large window"), 1.3f } };
    for (const auto& s : sizes)
        menu.addItem ((int) std::lround (s.second * 100.0f), juce::String::fromUTF8 (s.first), true, std::abs (cur - s.second) < 0.01f);
    const auto at = content.localPointToGlobal (juce::Point<float> (x, y)).toInt();
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ at.x, at.y, 1, 1 }),
                        [safe = juce::Component::SafePointer<juce::Component> (this), this] (int result)
                        {
                            if (safe != nullptr && result > 0)
                                setSize ((int) std::lround (baseWidth * result / 100.0f), (int) std::lround ((baseHeight + Hud::headerBand) * result / 100.0f));
                        });
}

//==============================================================================
void Editor::layout()
{
    auto at = [] (CControl& c, float x, float y, float w, float h) { c.SetTargetAndDrawRECTs (Rect (x, y, x + w, y + h)); };

    // Top bar: kit, status, pages, About
    at (make<KitBox> (-1, *this), 238, 18, 280, 32);
    at (make<HeaderMenu> (-1, *this), 156, 18, 72, 32);
    at (make<SaveKitButton> (-1, *this), 524, 18, 56, 32);
    at (make<TextLabel> (-1, *this, [this] { const auto d = plug.download->status(); return d.empty() ? core.getKitStatus() : d; }, Hud::font (13.0f, false, Hud::dim, Align::Near)), 586, 18, 170, 32);
    const std::pair<const char*, float> tabs[] { { tr ("KIT"), 760.0f }, { tr ("MIXER"), 842.0f }, { tr ("GROOVES"), 934.0f }, { tr ("MAP"), 1040.0f } };
    const float tabWidths[] { 76, 86, 100, 76 };
    for (int i = 0; i < 4; ++i)
    {
        auto& tab = make<TextButton> (-1, *this, tabs[i].first);
        tab.lit = [this, i] { return page == i; };
        tab.onClick = [this, i] (const MouseMod&) { showPage (i); };
        at (tab, tabs[i].second, 18, tabWidths[i], 32);
    }

    // KIT: the kit, the selected piece, feel
    kitView = &make<KitView> (0, *this);
    at (*kitView, 32, 96, 820, 600);
    piecePanel = &make<PiecePanel> (0, *this);
    at (*piecePanel, pieceFrame.x + 20, pieceFrame.y + 28, pieceFrame.w - 40, pieceFrame.h - 52);
    kitView->onSelect = [this] (int i)
    {
        const auto& pieces = kitView->getPieces();
        piecePanel->show (kit.get(), i >= 0 && i < (int) pieces.size() ? &pieces[(size_t) i] : nullptr);
    };
    auto feelKnob = [&] (int param, const char* title, int col, int row, const char* tipText)
    {
        auto& k = make<Knob> (0, *this, param, title);
        at (k, feelFrame.x + 14 + (float) col * 106, feelFrame.y + 30 + (float) row * 124, 104, 118);
        if (tipText != nullptr)
            k.setTip (tipText);
    };
    feelKnob (Pid::velCurve, tr ("VEL CURVE"), 0, 0, tr ("How loudness grows with velocity: lower = louder mid hits"));
    feelKnob (Pid::humanVel, tr ("HUMAN VEL"), 1, 0, tr ("Random velocity spread of incoming MIDI notes"));
    feelKnob (Pid::humanTime, tr ("HUMAN TIME"), 2, 0, tr ("Random delay of incoming MIDI notes"));
    feelKnob (Pid::bleed, tr ("BLEED"), 0, 1, tr ("How loud the mics not aimed at the hit drum play"));
    feelKnob (Pid::master, tr ("MASTER"), 1, 1, nullptr);

    // MIXER: a strip per mic (shown for the kit's channels), master, bleed, glue
    for (int m = 0; m < DrumsCore::numMics; ++m)
    {
        const auto x = mixerFrame.x + 12 + (float) m * 67, y = mixerFrame.y + 28, w = 67.0f, h = mixerFrame.h - 42;
        auto& strip = make<MicStrip> (1, *this, m);
        at (strip, x, y, w, h);
        strips.push_back (&strip);
        auto& own = stripControls.emplace_back (std::vector<CControl*> { &strip });

        auto r = Box (x, y, w, h).reduced (4, 0);
        r.removeFromTop (36);
        const std::tuple<int, const char*, const char*> knobs[] {
            { Pid::low, tr ("LOW"), tr ("EQ: low shelf, 100 Hz") }, { Pid::mid, tr ("MID"), tr ("EQ: bell, 800 Hz") }, { Pid::high, tr ("HIGH"), tr ("EQ: high shelf, 6 kHz") },
            { Pid::comp, tr ("COMP"), tr ("Compressor: more = lower threshold, higher ratio, some makeup") }, { Pid::pan, tr ("PAN"), tr ("Pan") } };
        for (auto& [field, title, tipText] : knobs)
        {
            auto& k = make<Knob> (1, *this, Pid::mic (m, field), title, Knob::rotary, true);
            const auto b = r.removeFromTop (54);
            at (k, b.x, b.y, b.w, b.h);
            k.setTip (tipText);
            own.push_back (&k);
            if (field == Pid::high || field == Pid::comp)   // a little air between EQ, compressor and pan
                r.removeFromTop (8);
        }
        r.removeFromTop (4);

        const auto out = r.removeFromBottom (26);
        auto& output = make<ChoiceBox> (1, *this, Pid::mic (m, Pid::out));
        at (output, out.x, out.y, out.w, out.h);
        output.setTip (tr ("Output (Out 2-9 have to be enabled in the DAW)"));
        own.push_back (&output);
        r.removeFromBottom (6);
        auto row = r.removeFromBottom (24);
        const auto bw = row.w / 3;
        const std::tuple<int, const char*, const char*> buttons[] { { Pid::mute, "M", tr ("Mute") }, { Pid::solo, "S", tr ("Solo") }, { Pid::phase, "\xc3\x98", tr ("Invert phase") } };
        for (auto& [field, text, tipText] : buttons)
        {
            auto& b = make<ToggleButton> (1, *this, Pid::mic (m, field), text);
            const auto cell = field == Pid::phase ? row : row.removeFromLeft (bw);
            at (b, cell.x + 1, cell.y, cell.w - 2, cell.h);
            b.setTip (tipText);
            own.push_back (&b);
        }
        r.removeFromBottom (8);

        const auto meter = r.removeFromRight (5).withTrimmedTop (9).withTrimmedBottom (27);
        strip.meterArea = meter.r();
        auto& fader = make<Knob> (1, *this, Pid::mic (m, Pid::vol), "", Knob::vertical);
        at (fader, r.x, r.y, r.w, r.h);
        own.push_back (&fader);
    }
    at (make<Knob> (1, *this, Pid::master, tr ("MASTER"), Knob::vertical), masterFrame.x + 10, masterFrame.y + 34, 80, 390);
    at (make<Knob> (1, *this, Pid::bleed, tr ("BLEED")), masterFrame.x + 6, masterFrame.y + 440, 88, 118);
    auto& glue = make<Knob> (1, *this, Pid::glue, tr ("GLUE"));
    at (glue, masterFrame.x + 6, masterFrame.y + 576, 88, 118);
    glue.setTip (tr ("Bus compressor on the main mix: glues the kit together"));

    // GROOVES: styles as a 2-column grid, the chosen style's grooves under it, the pattern, transport, MIDI out
    const auto categories = Grooves::categories();
    const auto colW = (groovesFrame.w - 46) / 2;
    for (size_t i = 0; i < categories.size(); ++i)
    {
        const auto name = categories[i];
        auto& b = make<TextButton> (2, *this, name);
        b.lit = [this, name] { return category == name; };
        b.onClick = [this, name] (const MouseMod&) { showCategory (name); };
        at (b, groovesFrame.x + 20 + (float) (i % 2) * (colW + 6), groovesFrame.y + 32 + (float) (i / 2) * 38, colW, 32);
    }
    const auto listTop = groovesFrame.y + 32 + (float) ((categories.size() + 1) / 2) * 38 + 16;
    std::map<std::string, int> rowInCategory, inCategory;
    for (const auto& gr : Grooves::all())
        ++inCategory[gr.category];
    for (int i = 0; i < (int) Grooves::all().size(); ++i)
    {
        const auto& gr = Grooves::all()[(size_t) i];
        auto& b = make<TextButton> (2, *this, gr.name);
        b.lit = [this, i] { return choice (Pid::groove) == i; };
        b.onClick = [this, i] (const MouseMod&) { set (Pid::groove, (float) i); };
        const auto row = rowInCategory[gr.category]++;
        // A long style goes in two columns of low buttons so that it still fits the frame
        const auto halfW = (groovesFrame.w - 14) / 2;
        if (inCategory[gr.category] > 10)
            at (b, groovesFrame.x + 6 + (float) (row % 2) * (halfW + 2), listTop + (float) (row / 2) * 22, halfW, 20);
        else
            at (b, groovesFrame.x + 20, listTop + (float) row * 44, groovesFrame.w - 40, 36);
        grooveButtons.push_back ({ &b, gr.category });
    }
    grooveGrid = &make<GrooveGrid> (2, *this);
    at (*grooveGrid, patternFrame.x + 24, patternFrame.y + 30, patternFrame.w - 48, patternFrame.h - 56);
    at (make<ToggleButton> (2, *this, Pid::grooveOn, tr ("PLAY"), tr ("STOP")), transportFrame.x + 24, transportFrame.y + 36, 160, 48);
    auto& fillBox = make<ChoiceBox> (2, *this, Pid::grooveFill, std::vector<std::string> { tr ("Fills off"), tr ("Fill every 4 bars"), tr ("Fill every 8 bars") });
    at (fillBox, transportFrame.x + 200, transportFrame.y + 44, 200, 32);
    tempoKnob = &make<Knob> (2, *this, Pid::tempo, tr ("TEMPO"));
    at (*tempoKnob, transportFrame.x + 420, transportFrame.y + 34, 100, 118);
    tempoKnob->setTip (tr ("Tempo when there's no host tempo (standalone); in a DAW the groove takes the DAW's tempo"));
    at (make<Knob> (2, *this, Pid::humanVel, tr ("HUMAN VEL")), transportFrame.x + 524, transportFrame.y + 34, 100, 118);
    at (make<Knob> (2, *this, Pid::humanTime, tr ("HUMAN TIME")), transportFrame.x + 628, transportFrame.y + 34, 100, 118);
    at (make<TextLabel> (2, *this, [this]
        {
            const auto host = core.hostBpm.load();
            return host > 0.0f ? tr ("Following the DAW: ") + cx::fixed (host, 1) + tr (" BPM, in sync while the DAW plays")
                               : std::string (tr ("Standalone: runs on its own clock at the Tempo knob"));
        }, Hud::font (13.0f, false, Hud::dim, Align::Near)), transportFrame.x + 24, transportFrame.y + 96, 380, 20);
    at (make<MidiDrag> (2, *this), transportFrame.right() - 196, transportFrame.y + 34, 172, 78);
    auto& saveMidi = make<TextButton> (2, *this, tr ("SAVE MIDI..."));
    saveMidi.onClick = [this] (const MouseMod&)
    {
        const auto suggested = core.writeGrooveMidi();
        midiChooser = std::make_unique<juce::FileChooser> ("Drums", juce::File (juce::String (suggested.wstring().c_str())), "*.mid");
        midiChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File())
                core.writeGrooveMidi (cx::toPath (fc.getResult().getFullPathName().toStdString()).replace_extension (".mid"));
        });
    };
    at (saveMidi, transportFrame.right() - 196, transportFrame.y + 124, 172, 32);

    // MAP: preset, the note list, the last note in
    mapList = &make<MapList> (3, *this);
    at (*mapList, listFrame.x + 16, listFrame.y + 32, listFrame.w - 32, listFrame.h - 48);
    std::vector<std::string> presetNames;
    for (auto& p : DrumMaps::presets())
        presetNames.push_back (p.name);
    presetNames.push_back ("Custom");
    auto& presetBox = make<ChoiceBox> (3, *this, -1, presetNames);
    presetBox.disabled = { (int) presetNames.size() - 1 };
    presetBox.selected = [this]
    {
        const auto name = core.getDrumMapName();
        for (int i = 0; i < (int) DrumMaps::presets().size(); ++i)
            if (name == DrumMaps::presets()[(size_t) i].name)
                return i;
        return (int) DrumMaps::presets().size();
    };
    presetBox.onPick = [this] (int i)
    {
        if (i < 0 || i >= (int) DrumMaps::presets().size())
            return;
        const auto& preset = DrumMaps::presets()[(size_t) i];
        core.setDrumMap (DrumMaps::fromPreset (preset), preset.name);
        mapList->extra.clear();
        mapList->rebuild();
    };
    at (presetBox, sideFrame.x + 24, sideFrame.y + 36, sideFrame.w - 48, 34);
    auto& addButton = make<TextButton> (3, *this, tr ("+ ADD LAST NOTE"));
    addButton.onClick = [this] (const MouseMod&) { mapList->addLastNote(); };
    at (addButton, sideFrame.x + 24, sideFrame.y + 196, sideFrame.w - 48, 34);
    at (make<MapInfo> (3, *this, *mapList), sideFrame.x + 24, sideFrame.y + 104, sideFrame.w - 48, 420);

    // About over everything
    about = &make<AboutBox> (-1, *this);
    at (*about, 0, 0, (float) baseWidth, (float) baseHeight);
    about->Hide (true);
    settings = &make<SettingsBox> (-1, *this);
    at (*settings, 0, 0, (float) baseWidth, (float) baseHeight);
    settings->Hide (true);
    const auto& list = Grooves::all();
    category = list[(size_t) cx::clamp (0, (int) list.size() - 1, choice (Pid::groove))].category;
    shownGroove = choice (Pid::groove);
    refresh();
    showPage (0);
}

void Editor::showPage (int newPage)
{
    page = newPage;
    for (auto& [control, onPage] : pageOf)
        control->Hide (onPage != page);
    // Strips only for the kit's channels
    for (size_t m = 0; m < stripControls.size(); ++m)
        for (auto* control : stripControls[m])
            control->Hide (page != 1 || kit == nullptr || (int) m >= kit->numChannels());
    for (auto& [control, style] : grooveButtons)
        control->Hide (page != 2 || style != category);
    content.repaint();
}

void Editor::showCategory (const std::string& name)
{
    category = name;
    showPage (page);
}

void Editor::showSettings()
{
    settings->show();
}

void Editor::openKitsFolder()
{
    const auto folder = DrumsCore::kitsFolder();
    std::error_code ec;
    fs::create_directories (folder, ec);
#ifdef _WIN32
    ShellExecuteW (nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    juce::File (juce::String::fromUTF8 (folder.c_str())).startAsProcess();
#endif
}

void Editor::showAbout()
{
    about->show (kit.get());
}

void Editor::refresh()
{
    const auto selectedGroove = cx::clamp (0, (int) Grooves::all().size() - 1, choice (Pid::groove));
    if (selectedGroove != shownGroove)
    {
        shownGroove = selectedGroove;
        const auto& selectedCategory = Grooves::all()[(size_t) selectedGroove].category;
        if (selectedCategory != category)
            showCategory (selectedCategory);
    }

    if (const auto arrived = plug.download->takeFinished(); arrived != juce::File() && core.getKitFile().empty())
        core.loadKit (cx::toPath (arrived.getFullPathName().toStdString()));

    if (auto k = core.getKit(); k != kit)
    {
        kit = std::move (k);
        ++kitGeneration;
        kitView->setKit (kit.get());
        kitView->onSelect (kitView->getSelected());
        for (auto* s : strips)
            s->setName (kit != nullptr && s->mic < kit->numChannels() ? kit->channels[(size_t) s->mic] : std::string());
        showPage (page);
    }

    // Hits light the kit on the other pages too (it isn't shown, but the flashes mustn't pile up)
    kitView->updateGlow();
    if (page == 1 && kit != nullptr)
        for (auto* s : strips)
            if (s->mic < kit->numChannels())
                s->setLevel (core.takeChannelPeak (s->mic));

    tempoKnob->enabled = core.hostBpm.load() <= 0.0f;
}

void Editor::drawBackground (Canvas& g)
{
    Hud::drawBackground (g, Rect (0.0f, 0.0f, (float) baseWidth, (float) baseHeight));

    if (page == 0)
    {
        Hud::drawFrame (g, kitFrame.r(), Hud::cyan, tr ("KIT"));
        Hud::drawFrame (g, pieceFrame.r(), Hud::accentText, tr ("PIECE"));
        Hud::drawFrame (g, feelFrame.r(), Hud::cyan, tr ("FEEL"));
        Hud::drawText (g, Hud::font (12.0f, false, Hud::dim, Align::Near), tr ("Click a drum or cymbal to play it (Shift: softly). Hits from MIDI light it up."),
                       kitFrame.withTrimmedLeft (20).removeFromBottom (26).r());
    }
    else if (page == 1)
    {
        Hud::drawFrame (g, mixerFrame.r(), Hud::cyan, tr ("MICS"));
        Hud::drawFrame (g, masterFrame.r(), Hud::accentText, tr ("OUT"));
    }
    else if (page == 2)
    {
        Hud::drawFrame (g, groovesFrame.r(), Hud::cyan, tr ("GROOVES"));
        Hud::drawFrame (g, patternFrame.r(), Hud::accentText, tr ("PATTERN"));
        Hud::drawFrame (g, transportFrame.r(), Hud::cyan, tr ("PLAY"));
    }
    else
    {
        Hud::drawFrame (g, listFrame.r(), Hud::cyan, tr ("INCOMING NOTE -> DRUMS"));
        Hud::drawFrame (g, sideFrame.r(), Hud::accentText, tr ("DRUM MAP"));
    }
}

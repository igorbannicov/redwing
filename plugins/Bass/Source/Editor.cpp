#include "Editor.h"

namespace
{
juce::String presetPath (const db::LibraryInfo& lib, const db::PresetInfo& p, const juce::File& root)
{
    return p.file.getRelativePathFrom (root.getChildFile (lib.id)).replace ("\\", "/");
}
}

BassEditor::BassEditor (BassProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    wasDark = soft::dark();
    look.applyColours();

    for (auto* c : std::initializer_list<juce::Component*> { &libraryBox, &presetBox, &getButton, &folderButton, &statusLabel, &drive, &tone, &level })
        addAndMakeVisible (c);
    driveAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "drive", drive.slider);
    toneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "tone", tone.slider);
    levelAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "level", level.slider);
    level.slider.setTextValueSuffix (" dB");
    getButton.setColour (juce::TextButton::buttonOnColourId, soft::orange);
    folderButton.setColour (juce::TextButton::buttonOnColourId, soft::orange);

    statusLabel.setColour (juce::Label::textColourId, soft::pal().ink);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setFont (soft::font (15.0f, true));

    libraryBox.onChange = [this]
    {
        const int i = libraryBox.getSelectedItemIndex();
        if (i >= 0 && i < (int) libs.size() && libs[(size_t) i].id != proc.selectedLibrary())
            proc.select (libs[(size_t) i].id, {});
        refreshLists();
    };
    presetBox.onChange = [this]
    {
        const int l = libraryBox.getSelectedItemIndex(), i = presetBox.getSelectedItemIndex();
        if (l >= 0 && l < (int) libs.size() && i >= 0 && i < (int) libs[(size_t) l].presets.size())
            proc.select (libs[(size_t) l].id, presetPath (libs[(size_t) l], libs[(size_t) l].presets[(size_t) i], proc.librariesRoot()));
    };
    getButton.onClick = [this] { showCatalog(); };
    folderButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (soft::tr ("Folder for the bass libraries"), proc.librariesRoot(), "", true);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File())
                proc.setLibrariesRoot (fc.getResult());
        });
    };

    setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (760, 470);
    startTimerHz (4);
    timerCallback();
}

BassEditor::~BassEditor() { setLookAndFeel (nullptr); }

void BassEditor::paint (juce::Graphics& g)
{
    soft::paintWindow (g, getWidth(), getHeight(), "BASS", "BS-01", soft::green);
    soft::screen (g, screenArea, soft::teal);
    soft::card (g, toneCard, "TONE", soft::orange);
    soft::card (g, outputCard, "OUTPUT", soft::teal);
    soft::card (g, infoCard, "LIBRARY", soft::blue);

    // what is loaded
    const auto& pal = soft::pal();
    const auto root = proc.librariesRoot();
    juce::String name = proc.selectedLibrary().isEmpty() ? "-" : proc.selectedLibrary();
    juce::String info[][2] = { { "LIBRARY", name }, { "MEMORY", proc.status() == BassProcessor::Status::ready ? juce::String (proc.loadedMegabytes()) + " MB" : juce::String ("-") },
                               { "FOLDER", root.getFullPathName() } };
    float y = infoCard.getY() + 54.0f;
    for (auto& row : info)
    {
        soft::drawSpaced (g, row[0], { infoCard.getX() + 22.0f, y, 80.0f, 22.0f }, soft::font (11.5f, true), pal.inkDim, 2.0f);
        g.setColour (pal.ink);
        g.setFont (soft::font (13.0f));
        g.drawText (row[1], (int) infoCard.getX() + 104, (int) y, (int) infoCard.getWidth() - 124, 22, juce::Justification::centredLeft, true);
        y += 30.0f;
    }
    soft::drawSpaced (g, "LIBRARIES: KARORYFER LECOLDS, D. SMOLKEN (CC0, SFZINSTRUMENTS.GITHUB.IO)", { 22.0f, (float) getHeight() - 30.0f, (float) getWidth() - 44.0f, 20.0f },
                      soft::font (10.5f), pal.inkDim, 1.6f, juce::Justification::centredRight);
}

void BassEditor::resized()
{
    libraryBox.setBounds (22, 92, 200, 40);
    presetBox.setBounds (232, 92, 250, 40);
    getButton.setBounds (492, 92, 130, 40);
    folderButton.setBounds (632, 92, getWidth() - 22 - 632, 40);

    screenArea = { 22.0f, 148.0f, (float) getWidth() - 44.0f, 50.0f };
    statusLabel.setBounds (screenArea.reduced (18.0f, 4.0f).toNearestInt());

    const float top = 214.0f, h = 212.0f;
    toneCard = { 22.0f, top, 300.0f, h };
    outputCard = { 336.0f, top, 140.0f, h };
    infoCard = { 490.0f, top, (float) getWidth() - 512.0f, h };
    const int knobTop = (int) top + 56, knobH = 150;
    drive.setBounds ((int) toneCard.getX() + 25, knobTop, 110, knobH);
    tone.setBounds ((int) toneCard.getRight() - 25 - 110, knobTop, 110, knobH);
    level.setBounds ((int) outputCard.getCentreX() - 55, knobTop, 110, knobH);
}

void BassEditor::refreshLists()
{
    libs = proc.libraries();
    juce::String sig;
    for (auto& l : libs)
        sig << l.id << ":" << (int) l.presets.size() << ";";
    sig << proc.selectedLibrary() << "|" << proc.selectedPreset();
    if (sig == listSignature)
        return;
    listSignature = sig;

    libraryBox.clear (juce::dontSendNotification);
    presetBox.clear (juce::dontSendNotification);
    int selectedLib = -1;
    for (size_t i = 0; i < libs.size(); ++i)
    {
        libraryBox.addItem (libs[i].id, (int) i + 1);
        if (libs[i].id == proc.selectedLibrary())
            selectedLib = (int) i;
    }
    if (selectedLib < 0 && ! libs.empty())
        selectedLib = 0;
    libraryBox.setSelectedItemIndex (selectedLib, juce::dontSendNotification);
    if (selectedLib >= 0)
    {
        auto& lib = libs[(size_t) selectedLib];
        int selectedPreset = 0;
        for (size_t i = 0; i < lib.presets.size(); ++i)
        {
            presetBox.addItem (lib.presets[i].name, (int) i + 1);
            if (presetPath (lib, lib.presets[i], proc.librariesRoot()) == proc.selectedPreset())
                selectedPreset = (int) i;
        }
        presetBox.setSelectedItemIndex (selectedPreset, juce::dontSendNotification);
    }
}

void BassEditor::showCatalog()
{
    juce::PopupMenu m;
    m.addSectionHeader (soft::tr ("Free bass libraries (CC0), downloaded from GitHub"));
    const auto root = proc.librariesRoot();
    const bool busy = proc.downloader.busy();
    int id = 1;
    for (auto& e : db::catalog())
    {
        const bool installed = root.getChildFile (e.id).isDirectory();
        m.addItem (id++, juce::String (e.name) + "  (" + juce::String (e.megabytes) + " MB)", ! installed && ! busy, installed);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&getButton), [this] (int r)
    {
        if (r > 0)
            proc.downloader.start (proc.librariesRoot(), db::catalog()[(size_t) r - 1]);
    });
}

void BassEditor::timerCallback()
{
    if (soft::dark() != wasDark)
    {
        wasDark = soft::dark();
        look.applyColours();
        statusLabel.setColour (juce::Label::textColourId, soft::pal().ink);
        sendLookAndFeelChange();
    }
    using S = BassProcessor::Status;
    juce::String s;
    if (proc.downloader.busy())
        s = soft::tr ("Downloading ") + proc.downloader.currentId() + "... " + juce::String (juce::roundToInt (proc.downloader.fraction() * 100.0f)) + "%";
    else if (proc.downloader.lastError().isNotEmpty())
        s = soft::tr ("Download failed: ") + proc.downloader.lastError();
    else if (proc.status() == S::noLibraries)
        s = soft::tr ("No bass libraries yet. Press \"Get samples\" (free, CC0), or put them in") + proc.librariesRoot().getFullPathName();
    else if (proc.status() == S::loading)
        s = soft::tr ("Loading samples... ") + juce::String (juce::roundToInt (proc.loadProgress() * 100.0f)) + "%";
    else
        s = soft::tr ("Ready, ") + juce::String (proc.loadedMegabytes()) + soft::tr (" MB in memory")
            + (proc.missingSamples() > 0 ? ", " + juce::String (proc.missingSamples()) + soft::tr (" samples missing") : juce::String());

    if (proc.downloader.takeFinished() && proc.downloader.lastError().isEmpty())
        proc.select (proc.downloader.currentId(), {});
    statusLabel.setText (s, juce::dontSendNotification);
    refreshLists();
    repaint (infoCard.toNearestInt());
}

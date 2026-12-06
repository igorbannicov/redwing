#include "Editor.h"

namespace
{
const char* const libraryUrl = "https://github.com/sfzinstruments/karoryfer.black-and-green-guitars/releases/download/v1.000/Karoryfer_Black_And_Green_Guitars_1000.zip";
constexpr int libraryMegabytes = 459;
}

GuitarEditor::GuitarEditor (GuitarProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    wasDark = soft::dark();
    look.applyColours();

    guitarBox.addItemList (proc.apvts.getParameter ("guitar")->getAllValueStrings(), 1);
    artBox.addItemList (proc.apvts.getParameter ("art")->getAllValueStrings(), 1);
    guitarAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "guitar", guitarBox);
    artAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "art", artBox);
    legatoAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "legato", legatoButton);
    cabAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "cab", cabButton);
    noiseAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "noise", noise.slider);
    crunchAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "crunch", crunch.slider);
    toneAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "tone", tone.slider);
    levelAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "level", level.slider);
    level.slider.setTextValueSuffix (" dB");
    legatoButton.setColour (juce::ToggleButton::tickColourId, soft::blue);
    cabButton.setColour (juce::ToggleButton::tickColourId, soft::orange);
    getButton.setColour (juce::TextButton::buttonOnColourId, soft::orange);
    folderButton.setColour (juce::TextButton::buttonOnColourId, soft::orange);

    for (auto* c : std::initializer_list<juce::Component*> { &guitarBox, &artBox, &getButton, &folderButton, &legatoButton, &cabButton, &statusLabel, &noise, &crunch, &tone, &level })
        addAndMakeVisible (c);

    statusLabel.setColour (juce::Label::textColourId, soft::pal().ink);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setFont (soft::font (15.0f, true));

    getButton.onClick = [this] { showSamplesMenu(); };
    folderButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (soft::tr ("Folder with Samples/green and Samples/black"), juce::File(), "", true);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File())
                proc.setSamplesRoot (fc.getResult());
        });
    };

    setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (760, 540);
    startTimerHz (4);
    timerCallback();
}

GuitarEditor::~GuitarEditor() { setLookAndFeel (nullptr); }

void GuitarEditor::paint (juce::Graphics& g)
{
    soft::paintWindow (g, getWidth(), getHeight(), "GUITAR", "GT-01", soft::green);
    soft::screen (g, screenArea, soft::orange);
    soft::card (g, playingCard, "PLAYING", soft::blue);
    soft::card (g, ampCard, "AMP", soft::orange);
    soft::card (g, outputCard, "OUTPUT", soft::teal);
    soft::drawSpaced (g, "SAMPLES: KARORYFER LECOLDS, BLACK AND GREEN GUITARS (CC0)", { 22.0f, (float) getHeight() - 30.0f, (float) getWidth() - 44.0f, 20.0f },
                      soft::font (10.5f), soft::pal().inkDim, 1.6f, juce::Justification::centredRight);
}

void GuitarEditor::resized()
{
    guitarBox.setBounds (22, 92, 200, 40);
    artBox.setBounds (232, 92, 250, 40);
    getButton.setBounds (492, 92, 130, 40);
    folderButton.setBounds (632, 92, getWidth() - 22 - 632, 40);

    screenArea = { 22.0f, 148.0f, (float) getWidth() - 44.0f, 50.0f };
    statusLabel.setBounds (screenArea.reduced (18.0f, 4.0f).toNearestInt());

    const float top = 214.0f, h = 270.0f;
    playingCard = { 22.0f, top, 240.0f, h };
    ampCard = { 276.0f, top, 318.0f, h };
    outputCard = { 608.0f, top, (float) getWidth() - 630.0f, h };

    legatoButton.setBounds ((int) playingCard.getX() + 22, (int) top + 56, 200, 26);
    cabButton.setBounds ((int) ampCard.getX() + 22, (int) top + 56, 200, 26);
    const int knobTop = (int) top + 98, knobH = 160;
    noise.setBounds ((int) playingCard.getCentreX() - 55, knobTop, 110, knobH);
    crunch.setBounds ((int) ampCard.getX() + 40, knobTop, 110, knobH);
    tone.setBounds ((int) ampCard.getRight() - 40 - 110, knobTop, 110, knobH);
    level.setBounds ((int) outputCard.getCentreX() - 55, knobTop, 110, knobH);
}

void GuitarEditor::showSamplesMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (soft::tr ("Free guitar samples (CC0), downloaded from GitHub"));
    const bool installed = GuitarProcessor::libraryFolder().getChildFile ("Samples").isDirectory();
    m.addItem (1, "Karoryfer Black And Green Guitars: Gretsch and Hofner  (" + juce::String (libraryMegabytes) + " MB)", ! installed && ! proc.downloader.busy(), installed);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&getButton), [this] (int r)
    {
        if (r == 1)
            proc.downloader.start (GuitarProcessor::libraryFolder(), libraryUrl, libraryMegabytes);
    });
}

void GuitarEditor::timerCallback()
{
    if (soft::dark() != wasDark)
    {
        wasDark = soft::dark();
        look.applyColours();
        statusLabel.setColour (juce::Label::textColourId, soft::pal().ink);
        sendLookAndFeelChange();
    }
    using S = GuitarProcessor::Status;
    if (proc.downloader.takeFinished() && proc.downloader.lastError().isEmpty())
        proc.startLoad();

    juce::String s;
    if (proc.downloader.busy())
        s = soft::tr ("Downloading samples... ") + juce::String (juce::roundToInt (proc.downloader.fraction() * 100.0f)) + "%";
    else if (proc.downloader.lastError().isNotEmpty())
        s = soft::tr ("Download failed: ") + proc.downloader.lastError();
    else if (proc.status() == S::noSamples)
        s = soft::tr ("No guitar samples yet. Press \"Get samples\" (free, CC0, ") + juce::String (libraryMegabytes) + soft::tr (" MB), or point to a folder.");
    else if (proc.status() == S::loading)
        s = soft::tr ("Loading samples... ") + juce::String (juce::roundToInt (proc.loadProgress() * 100.0f)) + "%";
    else
        s = soft::tr ("Ready");
    statusLabel.setText (s, juce::dontSendNotification);
}

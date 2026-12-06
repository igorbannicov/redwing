#include "MixDoctor.h"
#include "Theme.h"

namespace daw
{
using namespace theme;

namespace
{
class Content : public juce::Component,
                private juce::ListBoxModel
{
public:
    explicit Content (AppState& a) : app (a)
    {
        list.setModel (this);
        list.setRowHeight (58);
        list.setColour (juce::ListBox::backgroundColourId, bodyTop);
        addAndMakeVisible (list);

        summary.setFont (mono (12.5f));
        summary.setColour (juce::Label::textColourId, inkDim);
        addAndMakeVisible (summary);

        analyse.onClick = [this] { run(); };
        apply.onClick = [this] { applySelected(); };
        balance.onClick = [this] { autoBalance(); };
        reference.onClick = [this] { chooseReference(); };
        balance.setTooltip (TRANS ("Sets the faders of all the tracks to a sensible balance of one mix at about -14 LUFS, then keeps the peaks under -1 dB. One Ctrl+Z (or two) undoes it."));
        reference.setTooltip (TRANS ("Compares the mix with a song you like: loudness and where the energy sits"));
        analyse.setTooltip (TRANS ("Renders the project (or the time selection) and measures it again"));
        apply.setTooltip (TRANS ("Applies the suggested fader change of the selected finding. Ctrl+Z undoes it."));
        match.onClick = [this] { matchEq(); };
        match.setTooltip (TRANS ("Adds bell cuts and boosts to the master EQ until the mix's spectrum is close to the reference's (needs a reference first). One Ctrl+Z undoes it."));
        match.setEnabled (false);
        for (auto* b : { &analyse, &balance, &reference, &match, &apply })
            addAndMakeVisible (b);
        setSize (720, 500);
        updateButtons();
    }

    void run()
    {
        const auto error = app.analyzeMix (report);
        analysed = error.isEmpty();
        if (! analysed)
        {
            report = {};
            summary.setText (error, juce::dontSendNotification);
        }
        else
        {
            auto& m = report.master;
            summary.setText (m.silent ? TRANS ("The mix is silent")
                                      : TRANS ("Master: ") + juce::String (m.lufs, 1) + TRANS (" LUFS   peak ") + juce::String (m.peakDb, 1) + TRANS (" dB   crest ")
                                            + juce::String (m.crestDb, 1) + TRANS (" dB   correlation ") + juce::String (m.correlation, 2)
                                            + "   (" + juce::String ((int) report.signals.size()) + TRANS (" tracks)"),
                             juce::dontSendNotification);
        }
        if (analysed && hasRef)
        {
            curveMix = spectrumCurve (report.master);
            curveAfter.clear();
        }
        list.updateContent();
        list.deselectAllRows();
        repaint();
        updateButtons();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        summary.setBounds (r.removeFromTop (24));
        auto row = r.removeFromBottom (28);
        r.removeFromBottom (6);
        graphArea = {};
        if (hasRef)
        {
            graphArea = r.removeFromTop (170);
            r.removeFromTop (6);
        }
        list.setBounds (r);
        analyse.setBounds (row.removeFromLeft (100).reduced (2, 0));
        balance.setBounds (row.removeFromLeft (100).reduced (2, 0));
        reference.setBounds (row.removeFromLeft (170).reduced (2, 0));
        match.setBounds (row.removeFromLeft (130).reduced (2, 0));
        apply.setBounds (row.reduced (2, 0));
    }

    void paint (juce::Graphics& g) override
    {
        if (hasRef)
            paintGraph (g);
        if (analysed && report.findings.empty())
        {
            g.setColour (green);
            g.setFont (font (15.0f, true));
            g.drawText (TRANS ("Nothing wrong found."), list.getBounds(), juce::Justification::centred);
        }
    }

    void chooseReference()
    {
        if (! analysed)
            run();
        if (! analysed || report.master.silent)
            return;
        chooser = std::make_shared<juce::FileChooser> (TRANS ("A reference song"), juce::File(), "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, safe = juce::Component::SafePointer<Content> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File())
                return;
            std::unique_ptr<juce::AudioFormatReader> reader (app.media.formatManager().createReaderFor (fc.getResult()));
            if (reader == nullptr || reader->sampleRate <= 0.0)
            {
                summary.setText (TRANS ("Cannot read ") + fc.getResult().getFileName(), juce::dontSendNotification);
                return;
            }
            juce::MouseCursor::showWaitCursor();
            const int length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 480.0));   // 8 minutes are plenty
            juce::AudioBuffer<float> audio ((int) juce::jmin (2u, reader->numChannels), length);
            reader->read (&audio, 0, length, 0, true, true);
            const auto ref = analyzeSignal (audio, reader->sampleRate);
            juce::MouseCursor::hideWaitCursor();
            refMetrics = ref;
            hasRef = true;
            curveRef = spectrumCurve (ref);
            curveMix = spectrumCurve (report.master);
            curveAfter.clear();
            match.setEnabled (true);
            resized();
            showReferenceFindings();
            repaint();
        });
    }

private:
    // The long-term spectrum (dB per third octave, the average taken out) of the reference, of the mix as it was, and of the mix after the match
    void paintGraph (juce::Graphics& g)
    {
        auto area = graphArea.toFloat();
        g.setColour (bodyTop.darker (0.04f));
        g.fillRoundedRectangle (area, 5.0f);
        auto plot = area.reduced (34.0f, 22.0f);
        plot.removeFromTop (4.0f);
        const float range = 15.0f;
        auto xOf = [&] (float index) { return plot.getX() + plot.getWidth() * (index - 3.0f) / 25.0f; };
        auto yOf = [&] (float db) { return plot.getCentreY() - juce::jlimit (-range, range, db) / range * plot.getHeight() * 0.5f; };

        g.setFont (mono (10.5f));
        for (int db = -12; db <= 12; db += 6)
        {
            g.setColour (db == 0 ? inkDim.withAlpha (0.6f) : groove.withAlpha (0.5f));
            g.drawHorizontalLine ((int) yOf ((float) db), plot.getX(), plot.getRight());
            g.setColour (inkDim);
            g.drawText (juce::String (db), (int) area.getX() + 2, (int) yOf ((float) db) - 7, 28, 14, juce::Justification::centredRight, false);
        }
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = xOf (3.0f * std::log2 (hz / 20.0f) - 0.5f);
            g.setColour (groove.withAlpha (0.5f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (inkDim);
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + TRANS (" kHz") : juce::String ((int) hz) + TRANS (" Hz"), (int) x - 30, (int) plot.getBottom() + 3, 60, 14, juce::Justification::centred, false);
        }

        auto draw = [&] (const std::vector<float>& curve, juce::Colour colour, float thickness)
        {
            if (curve.size() < 29)
                return;
            juce::Path path;
            for (int i = 3; i <= 28; ++i)
            {
                const auto point = juce::Point<float> (xOf ((float) i), yOf (curve[(size_t) i]));
                i == 3 ? path.startNewSubPath (point) : path.lineTo (point);
            }
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved));
        };
        draw (curveRef, green, 2.4f);
        draw (curveMix, amber, 1.8f);
        draw (curveAfter, blue, 2.4f);

        g.setFont (font (11.5f, true));
        float x = area.getX() + 38.0f;
        for (auto [text, colour, on] : { std::tuple<juce::String, juce::Colour, bool> { TRANS ("Reference"), green, true },
                                         { curveAfter.empty() ? TRANS ("Your mix") : TRANS ("Your mix before"), amber, true },
                                         { TRANS ("Your mix after the match"), blue, ! curveAfter.empty() } })
            if (on)
            {
                g.setColour (colour);
                g.fillRect (x, area.getY() + 8.0f, 14.0f, 3.0f);
                g.setColour (ink);
                juce::GlyphArrangement glyphs;
                glyphs.addLineOfText (font (11.5f, true), text, 0.0f, 0.0f);
                const int w = (int) glyphs.getBoundingBox (0, -1, true).getWidth() + 6;
                g.drawText (text, (int) x + 18, (int) area.getY() + 2, w, 14, juce::Justification::centredLeft, false);
                x += 18.0f + (float) w + 10.0f;
            }
    }

    void matchEq()
    {
        if (! analysed || ! hasRef)
            return;
        AppState::MatchResult result;
        const auto error = app.matchMasterEq (refMetrics, report, result);
        if (error.isNotEmpty())
        {
            summary.setText (error, juce::dontSendNotification);
            return;
        }
        run();
        curveMix = result.before;
        curveAfter = result.bands > 0 ? result.after : std::vector<float>();
        showReferenceFindings();
        summary.setText (summary.getText() + (result.bands > 0 ? TRANS ("   EQ match: ") + juce::String (result.rmsBefore, 1) + " -> " + juce::String (result.rmsAfter, 1) + TRANS (" dB off, ")
                                                                     + juce::String (result.bands) + TRANS (" bells")
                                                               : TRANS ("   EQ match: already close, nothing changed")),
                         juce::dontSendNotification);
        repaint();
    }

    void showReferenceFindings()
    {
        auto found = compareWithReference (report.master, refMetrics);
        if (found.empty())
            found.push_back ({ Finding::Severity::info, -1, TRANS ("Within 1 LU of the reference in loudness and within 3 dB of its balance in every band.") });
        report.findings.insert (report.findings.begin(), found.begin(), found.end());
        list.updateContent();
        list.deselectAllRows();
        updateButtons();
    }

    void autoBalance()
    {
        if (! analysed || report.signals.empty())
            return;
        app.balanceMix (report);
        run();
        // the sum of the tracks is only estimated: bring the master's peaks under -1 dB with what the measurement says
        if (analysed && ! report.master.silent && report.master.peakDb > -1.0f)
        {
            app.changeMasterGain (-(report.master.peakDb + 1.0f), false);
            run();
        }
        if (app.notify)
            app.notify (TRANS ("Balance set (Ctrl+Z undoes it)"));
    }

    const Finding* selected() const
    {
        const int row = list.getSelectedRow();
        return row >= 0 && row < (int) report.findings.size() ? &report.findings[(size_t) row] : nullptr;
    }

    void updateButtons()
    {
        auto* f = selected();
        const bool can = f != nullptr && f->fix != Finding::Fix::none;
        apply.setEnabled (can);
        apply.setButtonText (can ? TRANS ("Apply: ") + f->fixText : TRANS ("Apply the fix"));
    }

    void applySelected()
    {
        const int row = list.getSelectedRow();
        auto* f = selected();
        if (f == nullptr)
            return;
        auto trackId = [this] (int index) { return index >= 0 && index < (int) report.trackIds.size() ? report.trackIds[(size_t) index] : juce::Uuid::null(); };
        switch (f->fix)
        {
            case Finding::Fix::gain: app.changeTrackGain (trackId (f->track), f->fixValue); break;
            case Finding::Fix::masterGain: app.changeMasterGain (f->fixValue); break;
            case Finding::Fix::eqCut: app.addTrackEq (trackId (f->fixTrack), { f->fixFreq, f->fixValue, f->fixQ }); break;
            case Finding::Fix::masterEq: app.addMasterEq ({ f->fixFreq, f->fixValue, f->fixQ }); break;
            case Finding::Fix::markers: app.addMarkers (f->markerName, f->times, report.startSec); break;
            case Finding::Fix::none: return;
        }
        if (app.notify)
            app.notify (f->fixText + TRANS (" (Ctrl+Z undoes it; analyse again to check)"));
        report.findings[(size_t) row].fix = Finding::Fix::none;   // once
        list.repaint();
        updateButtons();
    }

    // ListBoxModel
    int getNumRows() override { return (int) report.findings.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool isSelected) override
    {
        if (row < 0 || row >= (int) report.findings.size())
            return;
        auto& f = report.findings[(size_t) row];
        if (isSelected)
        {
            g.setColour (blue.withAlpha (0.16f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (f.severity == Finding::Severity::warning ? red : amber);
        g.fillRoundedRectangle (8.0f, 10.0f, 10.0f, 10.0f, 2.0f);
        g.setColour (ink);
        g.setFont (font (13.0f));
        g.drawFittedText (f.text, 28, 4, w - 36, h - 8 - (f.fix != Finding::Fix::none ? 14 : 0), juce::Justification::topLeft, 3);
        if (f.fix != Finding::Fix::none)
        {
            g.setColour (blue);
            g.setFont (font (12.0f, true));
            g.drawText (TRANS ("Fix: ") + f.fixText, 28, h - 20, w - 36, 16, juce::Justification::centredLeft, true);
        }
        g.setColour (groove.withAlpha (0.5f));
        g.fillRect (0, h - 1, w, 1);
    }

    void selectedRowsChanged (int) override { updateButtons(); }

    AppState& app;
    AppState::MixReport report;
    bool analysed = false;
    juce::ListBox list;
    juce::Label summary;
    std::shared_ptr<juce::FileChooser> chooser;
    SignalMetrics refMetrics;
    bool hasRef = false;
    std::vector<float> curveRef, curveMix, curveAfter;
    juce::Rectangle<int> graphArea;
    juce::TextButton analyse { TRANS ("Analyse again") }, balance { TRANS ("Auto-balance") }, reference { TRANS ("Compare with a reference...") }, match { TRANS ("Match master EQ") }, apply { TRANS ("Apply the fix") };
};

juce::Component::SafePointer<juce::DialogWindow> openWindow;
}

void MixDoctor::show (AppState& app, bool askReference)
{
    if (openWindow == nullptr)
    {
        auto* content = new Content (app);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (content);
        o.dialogTitle = TRANS ("Mix doctor");
        o.dialogBackgroundColour = bodyTop;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        openWindow = o.launchAsync();
        if (openWindow != nullptr)
            juce::MessageManager::callAsync ([w = openWindow, c = juce::Component::SafePointer<Content> (content), askReference]
            {
                if (w != nullptr && c != nullptr)
                {
                    c->run();
                    if (askReference)
                        c->chooseReference();
                }
            });
    }
    else
    {
        openWindow->toFront (true);
        if (askReference)
            if (auto* c = dynamic_cast<Content*> (openWindow->getContentComponent()))
                c->chooseReference();
    }
}
}

#include "TroubleSpotWindow.h"
#include "Core/TroubleSpot.h"
#include "Theme.h"

namespace daw
{
using namespace theme;

namespace
{
using Audio = std::shared_ptr<const juce::AudioBuffer<float>>;

constexpr int width = 760, height = 564;
juce::Colour accentOf (int i) { return i == 0 ? orange : i == 1 ? violet : teal; }   // read when drawn: the colours follow the theme

// What a musician would call it
juce::String nickname (float hz)
{
    return hz < 120.0f ? TRANS ("Boom") : hz < 300.0f ? TRANS ("Mud") : hz < 800.0f ? TRANS ("Boxy")
         : hz < 2000.0f ? TRANS ("Honk") : hz < 5000.0f ? TRANS ("Harsh") : TRANS ("Sizzle");
}

juce::String hzText (float hz)
{
    return hz < 1000.0f ? juce::String (juce::roundToInt (hz)) : juce::String (hz / 1000.0f, 1);
}

// Everything is painted by hand; a Zone is a part of it that can be clicked
class Content : public juce::Component,
                public juce::TooltipClient,
                private juce::Timer
{
public:
    explicit Content (AppState& a) : app (a) { setSize (width, height); }
    ~Content() override { app.engine->audition (nullptr); }

    void look (double newFrom, double newTo)
    {
        from = newFrom;
        to = newTo;
        before = nullptr;
        stop();
        run();
    }

    void paint (juce::Graphics& g) override
    {
        body (g, getLocalBounds());
        zones.clear();
        auto r = getLocalBounds().toFloat().reduced (16.0f);
        paintSpectrum (g, r.removeFromTop (200.0f));
        r.removeFromTop (12.0f);
        paintTransport (g, r.removeFromTop (38.0f));
        r.removeFromTop (14.0f);
        if (report.spots.empty())
        {
            g.setColour (inkDim);
            g.setFont (font (17.0f, true));
            g.drawText (error.isNotEmpty() ? error : TRANS ("Nothing sticks out here."), r, juce::Justification::centred);
            return;
        }
        const float w = (r.getWidth() - 24.0f) / 3.0f;
        for (size_t i = 0; i < report.spots.size(); ++i)
            paintCard (g, { r.getX() + (float) i * (w + 12.0f), r.getY(), w, r.getHeight() }, (int) i);
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (e.position); }
    void mouseExit (const juce::MouseEvent&) override { hover ({ -1.0f, -1.0f }); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto& z : zones)
            if (z.area.contains (e.position))
            {
                auto action = z.action;   // it may repaint and so rebuild the zones
                action();
                repaint();
                return;
            }
    }

    juce::String getTooltip() override
    {
        for (auto& z : zones)
            if (z.area.contains (mouse))
                return z.tip;
        return {};
    }

private:
    struct Zone
    {
        juce::Rectangle<float> area;
        juce::String tip;
        std::function<void()> action;
    };

    void hover (juce::Point<float> p)
    {
        mouse = p;
        const bool over = std::any_of (zones.begin(), zones.end(), [p] (auto& z) { return z.area.contains (p); });
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void timerCallback() override { repaint(); }   // the glow of what is playing

    void run()
    {
        error = app.findTroubleSpots (from, to, report);
        levels.clear();
        if (report.mix != nullptr)
            for (auto power : troubleSpot::spectrum (*report.mix, report.sampleRate, 0, report.mix->getNumSamples()))
                levels.push_back ((float) (10.0 * std::log10 (power + 1.0e-12)));
        repaint();
    }

    //==========================================================================
    void play (const juce::String& key, const Audio& audio, float hz = 0.0f)
    {
        if (playing == key || audio == nullptr)
            return stop();
        app.engine->audition (hz > 0.0f ? std::make_shared<const juce::AudioBuffer<float>> (troubleSpot::bandOnly (*audio, report.sampleRate, hz)) : audio);
        playing = key;
        startTimerHz (30);
    }

    void stop()
    {
        app.engine->audition (nullptr);
        playing = {};
        stopTimer();
    }

    void cut (const juce::Uuid& track, float hz)
    {
        stop();
        if (before == nullptr)
            before = report.mix;
        app.addTrackEq (track, { hz, -4.0f, 2.0f });
        if (app.notify)
            app.notify (TRANS ("Cut. Ctrl+Z undoes it."));
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Content> (this)]
        {
            if (safe != nullptr)
                safe->run();
        });
    }

    float pulse() const { return 0.5f + 0.5f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.008); }

    //==========================================================================
    // A round button with a triangle, or a square while it plays
    void playButton (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour accent, const juce::String& key, const juce::String& tip, std::function<void()> action)
    {
        const auto area = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);
        const bool on = playing == key, over = area.contains (mouse);
        if (on)
        {
            g.setColour (accent.withAlpha (0.18f + 0.22f * pulse()));
            g.fillEllipse (area.expanded (4.0f + 2.0f * pulse()));
        }
        shadow (g, area, radius, over ? 6.0f : 4.0f, 0.2f, 1.5f);
        g.setGradientFill (juce::ColourGradient::vertical (on ? accent.brighter (0.15f) : cardTop, area.getY(), on ? accent.darker (0.1f) : cardBottom, area.getBottom()));
        g.fillEllipse (area);
        g.setColour (on ? juce::Colours::white : over ? accent : ink);
        const float s = radius * 0.42f;
        if (on)
            g.fillRoundedRectangle (juce::Rectangle<float> (s * 1.6f, s * 1.6f).withCentre (c), 2.0f);
        else
        {
            juce::Path triangle;
            triangle.addTriangle (c.x - s * 0.7f, c.y - s, c.x - s * 0.7f, c.y + s, c.x + s, c.y);
            g.fillPath (triangle);
        }
        zones.push_back ({ area, tip, std::move (action) });
    }

    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
    {
        screen (g, r, 12.0f, orange);
        const auto plot = r.reduced (14.0f, 12.0f).withTrimmedTop (22.0f).withTrimmedBottom (14.0f);
        auto xOf = [&] (float band) { return plot.getX() + plot.getWidth() * (band + 0.5f) / (float) troubleSpot::numBands; };
        g.setFont (mono (10.5f));
        for (float hz : { 100.0f, 250.0f, 500.0f, 1000.0f, 2500.0f, 5000.0f })
        {
            const float x = xOf (6.0f * std::log2 (hz / 60.0f) - 0.5f);
            g.setColour (groove.withAlpha (0.45f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (inkDim);
            g.drawText (hzText (hz) + (hz < 1000.0f ? "" : "k"), juce::Rectangle<float> (x - 24.0f, plot.getBottom() + 2.0f, 48.0f, 13.0f), juce::Justification::centred);
        }
        if (levels.empty())
            return;

        const float top = *std::max_element (levels.begin(), levels.end());
        auto yOf = [&] (float db) { return juce::jmap (juce::jlimit (top - 42.0f, top, db), top - 42.0f, top, plot.getBottom(), plot.getY() + 8.0f); };
        juce::Path line;
        line.startNewSubPath (xOf (0.0f), yOf (levels[0]));
        for (size_t i = 1; i < levels.size(); ++i)
        {
            const float mid = xOf ((float) i - 0.5f);
            line.cubicTo (mid, yOf (levels[i - 1]), mid, yOf (levels[i]), xOf ((float) i), yOf (levels[i]));
        }
        juce::Path area (line);
        area.lineTo (xOf ((float) levels.size() - 1.0f), plot.getBottom());
        area.lineTo (xOf (0.0f), plot.getBottom());
        area.closeSubPath();
        g.setGradientFill (juce::ColourGradient::horizontal (orange.withAlpha (0.38f), plot.getX(), teal.withAlpha (0.38f), plot.getRight()));
        g.fillPath (area);
        g.setGradientFill (juce::ColourGradient::horizontal (orange, plot.getX(), teal, plot.getRight()));
        g.strokePath (line, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (size_t i = 0; i < report.spots.size(); ++i)
        {
            const float hz = report.spots[i].hz;
            const float band = 6.0f * std::log2 (hz / 60.0f) - 0.5f;
            const auto accent = accentOf (i);
            const auto key = "band" + juce::String ((int) i);
            const juce::Point<float> at (xOf (band), yOf (levels[(size_t) juce::jlimit (0, (int) levels.size() - 1, juce::roundToInt (band))]));
            const float glow = playing == key ? 16.0f + 9.0f * pulse() : 15.0f;
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f), at.x, at.y, accent.withAlpha (0.0f), at.x + glow * 1.6f, at.y, true));
            g.fillEllipse (juce::Rectangle<float> (glow * 3.2f, glow * 3.2f).withCentre (at));
            const auto dot = juce::Rectangle<float> (16.0f, 16.0f).withCentre (at);
            g.setColour (juce::Colours::white);
            g.fillEllipse (dot.expanded (2.0f));
            g.setColour (accent);
            g.fillEllipse (dot);
            const auto label = juce::Rectangle<float> (90.0f, 18.0f).withCentre ({ at.x, at.y - 22.0f }).constrainedWithin (r.reduced (4.0f));
            g.setFont (font (12.5f, true));
            g.setColour (ink);
            g.drawText (nickname (hz), label, juce::Justification::centred);
            zones.push_back ({ dot.expanded (10.0f), TRANS ("Hear"), [this, key, hz] { play (key, report.mix, hz); } });
        }
    }

    void paintTransport (juce::Graphics& g, juce::Rectangle<float> r)
    {
        playButton (g, { r.getX() + 19.0f, r.getCentreY() }, 18.0f, green, "now", TRANS ("Play"), [this] { play ("now", report.mix); });
        g.setColour (ink);
        g.setFont (font (14.0f, true));
        float x = r.getX() + 48.0f;
        g.drawText (before != nullptr ? TRANS ("After the cut") : TRANS ("The piece"), juce::Rectangle<float> (x, r.getY(), 130.0f, r.getHeight()), juce::Justification::centredLeft);
        if (before != nullptr)
        {
            playButton (g, { x + 160.0f, r.getCentreY() }, 18.0f, inkDim, "before", TRANS ("Before"), [this] { play ("before", before); });
            g.setColour (inkDim);
            g.setFont (font (14.0f, true));
            g.drawText (TRANS ("Before"), juce::Rectangle<float> (x + 189.0f, r.getY(), 100.0f, r.getHeight()), juce::Justification::centredLeft);
        }
        auto clock = [] (double s) { return juce::String ((int) s / 60) + ":" + juce::String (std::fmod (s, 60.0), 1).paddedLeft ('0', 4); };
        g.setColour (inkDim);
        g.setFont (mono (13.0f));
        g.drawText (clock (from) + " - " + clock (to), r, juce::Justification::centredRight);
    }

    void paintCard (juce::Graphics& g, juce::Rectangle<float> r, int index)
    {
        auto& spot = report.spots[(size_t) index];
        const float hz = spot.hz;
        const auto accent = accentOf ((int) index);
        const auto key = "band" + juce::String (index);
        raised (g, r, 12.0f);
        g.setColour (accent);
        g.fillRoundedRectangle (r.withHeight (5.0f).reduced (16.0f, 0.0f), 2.5f);

        auto in = r.reduced (12.0f).withTrimmedTop (4.0f);
        auto head = in.removeFromTop (58.0f);
        playButton (g, { head.getRight() - 21.0f, head.getCentreY() }, 20.0f, accent, key, TRANS ("Hear"), [this, key, hz] { play (key, report.mix, hz); });
        g.setColour (accent);
        g.setFont (font (22.0f, true));
        g.drawText (nickname (hz), head.removeFromTop (32.0f).withTrimmedRight (46.0f), juce::Justification::centredLeft);
        g.setColour (inkDim);
        g.setFont (mono (13.0f));
        g.drawText (hzText (hz) + (hz < 1000.0f ? TRANS (" Hz") : TRANS (" kHz")), head.withTrimmedRight (46.0f), juce::Justification::centredLeft);
        in.removeFromTop (10.0f);

        int shown = 0;
        for (auto& track : spot.tracks)
        {
            if (track.share < 0.1f || shown == 3)
                break;
            auto row = in.removeFromTop (58.0f);
            in.removeFromTop (6.0f);
            const auto colour = grey (track.colour);
            const auto trackKey = key + "/" + juce::String (shown++);
            g.setColour (ink);
            g.setFont (font (13.5f, true));
            auto title = row.removeFromTop (18.0f);
            g.drawText (juce::String (juce::roundToInt (track.share * 100.0f)) + "%", title, juce::Justification::centredRight);
            g.drawText (track.name, title.withTrimmedRight (40.0f), juce::Justification::centredLeft);
            row.removeFromTop (3.0f);
            const auto meter = row.removeFromTop (7.0f);
            inset (g, meter, 3.5f);
            g.setColour (colour);
            g.fillRoundedRectangle (meter.withWidth (juce::jmax (7.0f, meter.getWidth() * track.share)), 3.5f);
            row.removeFromTop (5.0f);

            const auto audio = track.audio;
            playButton (g, { row.getX() + 12.0f, row.getCentreY() }, 11.5f, colour, trackKey, TRANS ("Hear"), [this, trackKey, audio, hz] { play (trackKey, audio, hz); });
            const auto pill = juce::Rectangle<float> (row.getRight() - 74.0f, row.getCentreY() - 11.0f, 74.0f, 22.0f);
            const bool over = pill.contains (mouse);
            shadow (g, pill, 11.0f, over ? 5.0f : 3.0f, 0.18f, 1.0f);
            g.setGradientFill (juce::ColourGradient::vertical (over ? accent.brighter (0.1f) : cardTop, pill.getY(), over ? accent.darker (0.08f) : cardBottom, pill.getBottom()));
            g.fillRoundedRectangle (pill, 11.0f);
            g.setColour (over ? juce::Colours::white : ink);
            g.setFont (font (12.0f, true));
            g.drawText (juce::String::fromUTF8 ("\xe2\x9c\x82  -4 dB"), pill, juce::Justification::centred);
            const auto id = track.id;
            zones.push_back ({ pill, TRANS ("Cut -4 dB"), [this, id, hz] { cut (id, hz); } });
        }
    }

    AppState& app;
    AppState::SpotReport report;
    Audio before;
    juce::String error, playing;
    std::vector<float> levels;
    std::vector<Zone> zones;
    juce::Point<float> mouse { -1.0f, -1.0f };
    juce::TooltipWindow tips { this, 600 };
    double from = 0.0, to = 0.0;
};

juce::Component::SafePointer<juce::DialogWindow> openWindow;
}

juce::Image TroubleSpotWindow::snapshot()
{
    if (openWindow == nullptr)
        return {};
    auto* c = openWindow->getContentComponent();
    return c != nullptr ? c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f) : juce::Image();
}

void TroubleSpotWindow::show (AppState& app, double from, double to)
{
    if (openWindow == nullptr)
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new Content (app));
        o.dialogTitle = TRANS ("Trouble Spot");
        o.dialogBackgroundColour = bodyTop;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = false;
        openWindow = o.launchAsync();
    }
    else
        openWindow->toFront (true);

    juce::MessageManager::callAsync ([w = openWindow, from, to]
    {
        if (w != nullptr)
            if (auto* c = dynamic_cast<Content*> (w->getContentComponent()))
                c->look (from, to);
    });
}
}

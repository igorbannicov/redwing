#include "WhoHumsWindow.h"
#include "Core/WhoHums.h"
#include "Theme.h"

namespace daw
{
using namespace theme;

namespace
{
using Audio = std::shared_ptr<const juce::AudioBuffer<float>>;

class Content : public juce::Component
{
public:
    explicit Content (AppState& a) : app (a) {}
    ~Content() override { app.engine->audition (nullptr); }

    void look (double newFrom, double newTo)
    {
        from = newFrom;
        to = newTo;
        before = nullptr;
        run();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        for (auto& row : rows)
        {
            auto line = r.removeFromTop (row.title != nullptr && row.buttons.empty() ? 22 : 30);
            for (int i = (int) row.buttons.size(); --i >= 0;)
                row.buttons[(size_t) i]->setBounds (line.removeFromRight (100).reduced (3, 2));
            if (row.title != nullptr)
                row.title->setBounds (line.withTrimmedLeft (row.indent));
        }
    }

private:
    struct Row
    {
        std::unique_ptr<juce::Label> title;
        int indent = 0;
        std::vector<std::unique_ptr<juce::TextButton>> buttons;
    };

    void run()
    {
        const auto error = app.findHums (from, to, report);
        rows.clear();
        auto clock = [] (double s) { return juce::String ((int) s / 60) + ":" + juce::String (std::fmod (s, 60.0), 1).paddedLeft ('0', 4); };
        addRow (error.isNotEmpty() ? error : clock (from) + " - " + clock (to), true);
        if (error.isEmpty())
        {
            button (TRANS ("Play"), [this] { app.engine->audition (report.mix); });
            if (before != nullptr)
                button (TRANS ("Before"), [this] { app.engine->audition (before); });
            button (TRANS ("Stop"), [this] { app.engine->audition (nullptr); });
            if (report.hums.empty())
                addRow (TRANS ("Nothing sticks out here."), false);
        }
        for (auto& hum : report.hums)
        {
            const float hz = hum.hz;
            addRow (juce::String (juce::roundToInt (hz)) + " Hz", true);
            button (TRANS ("Hear"), [this, hz] { hear (report.mix, hz); });
            int shown = 0;
            for (auto& track : hum.tracks)
            {
                if (track.share < 0.1f || shown++ == 3)
                    break;
                addRow (track.name + "  " + juce::String (juce::roundToInt (track.share * 100.0f)) + "%", false);
                const auto audio = track.audio;
                const auto id = track.id;
                button (TRANS ("Hear"), [this, audio, hz] { hear (audio, hz); });
                button (TRANS ("Cut -4 dB"), [this, id, hz] { cut (id, hz); });
            }
        }
        setSize (460, 24 + (int) rows.size() * 30);
        resized();
    }

    void addRow (const juce::String& text, bool strong)
    {
        Row row;
        row.title = std::make_unique<juce::Label> (juce::String(), text);
        row.title->setFont (font (strong ? 15.0f : 13.5f, strong));
        row.title->setColour (juce::Label::textColourId, strong ? ink : inkDim);
        row.indent = strong ? 0 : 18;
        addAndMakeVisible (*row.title);
        rows.push_back (std::move (row));
    }

    void button (const juce::String& text, std::function<void()> action)
    {
        auto b = std::make_unique<juce::TextButton> (text);
        b->onClick = std::move (action);
        addAndMakeVisible (*b);
        rows.back().buttons.push_back (std::move (b));
    }

    void hear (const Audio& audio, float hz)
    {
        if (audio != nullptr)
            app.engine->audition (std::make_shared<const juce::AudioBuffer<float>> (hums::bandOnly (*audio, report.sampleRate, hz)));
    }

    void cut (const juce::Uuid& track, float hz)
    {
        app.engine->audition (nullptr);
        if (before == nullptr)
            before = report.mix;
        app.addTrackEq (track, { hz, -4.0f, 2.0f });
        if (app.notify)
            app.notify (TRANS ("Cut. Ctrl+Z undoes it."));
        // the buttons go away with the new report: not while one of them is still being clicked
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Content> (this)]
        {
            if (safe != nullptr)
                safe->run();
        });
    }

    AppState& app;
    AppState::HumReport report;
    Audio before;
    std::vector<Row> rows;
    double from = 0.0, to = 0.0;
};

juce::Component::SafePointer<juce::DialogWindow> openWindow;
}

void WhoHumsWindow::show (AppState& app, double from, double to)
{
    if (openWindow == nullptr)
    {
        auto* content = new Content (app);
        content->setSize (460, 80);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (content);
        o.dialogTitle = TRANS ("Who is humming?");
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

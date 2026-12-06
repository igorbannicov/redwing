#include "Check.h"
#include "Core/Language.h"
#include "Ui/MainComponent.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <regex>

class DawApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Redwing"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String& commandLine) override
    {
        juce::SystemStats::setApplicationCrashHandler ([] (void*)
        {
            juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("redwing-crash.txt").replaceWithText (juce::SystemStats::getStackBacktrace());
        });
        if (commandLine.contains ("--check"))
        {
            setApplicationReturnValue (daw::runChecks (juce::File::getCurrentWorkingDirectory().getChildFile ("check.log")));
            quit();
            return;
        }
#if JUCE_LINUX
        applyDesktopScale();
#endif
        daw::language::load();   // after --check, which stays English
        window = std::make_unique<MainWindow> (getApplicationName());
        if (auto f = juce::File (commandLine.unquoted().trim()); f.hasFileExtension ("redwing"))
            window->openSession (f);
        if (commandLine.contains ("--options"))
            window->showOptions (commandLine.fromFirstOccurrenceOf ("--options", false, false).trim().getIntValue());
        if (commandLine.contains ("--api"))   // the remote control: --api (the usual port, or a free one) or --api=PORT
            window->startApi (commandLine.fromFirstOccurrenceOf ("--api=", false, false).getIntValue() > 0
                                  ? commandLine.fromFirstOccurrenceOf ("--api=", false, false).getIntValue() : 47615);
    }

    void shutdown() override { window.reset(); }

    void systemRequestedQuit() override
    {
        if (window == nullptr || window->prepareToQuit())
            quit();
    }

#if JUCE_LINUX
    // JUCE ignores the display scale of XWayland apps. Xft.dpi is the scale rounded up (192 for 133 %), so the real one
    // of the primary monitor is asked from mutter; Xft.dpi is the fallback outside GNOME
    static void applyDesktopScale()
    {
        const auto output = [] (const juce::String& command)
        {
            juce::ChildProcess process;
            return process.start (command) ? process.readAllProcessOutput() : juce::String();
        };
        auto scale = output ("xrdb -query").fromFirstOccurrenceOf ("Xft.dpi:", false, false).getFloatValue() / 96.0f;
        if (scale <= 1.0f)
            return;

        const auto state = output ("gdbus call --session --dest org.gnome.Mutter.DisplayConfig --object-path /org/gnome/Mutter/DisplayConfig"
                                   " --method org.gnome.Mutter.DisplayConfig.GetCurrentState").toStdString();
        std::smatch primary;   // a logical monitor: (x, y, scale, transform, primary, ...
        if (std::regex_search (state, primary, std::regex (R"(\(-?\d+, -?\d+, ([0-9.]+), (?:uint32 )?\d+, true,)")))
            scale = juce::String (primary[1].str()).getFloatValue();
        juce::Desktop::getInstance().setGlobalScaleFactor (scale);
    }
#endif

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, daw::theme::bodyTop, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            main = new daw::MainComponent();
            setContentOwned (main, true);
            setResizable (true, true);
            setResizeLimits (1000, 640, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            main->grabKeyboardFocus();
        }

        void activeWindowStatusChanged() override
        {
            DocumentWindow::activeWindowStatusChanged();
            if (isActiveWindow() && main != nullptr && juce::Component::getCurrentlyFocusedComponent() == nullptr)
                main->grabKeyboardFocus();
        }

        bool prepareToQuit() { return main->prepareToQuit(); }
        void openSession (const juce::File& f) { main->openSession (f); }
        void showOptions (int page) { main->showOptions (page); }
        void startApi (int port) { main->startApi (port); }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    private:
        daw::MainComponent* main = nullptr;
    };

    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (DawApp)

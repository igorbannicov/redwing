#include "MarkerList.h"
#include "Theme.h"

namespace daw
{
using namespace theme;

namespace
{
juce::String clock (double s)
{
    const int m = (int) (s / 60.0);
    return juce::String (m) + ":" + juce::String (s - m * 60.0, 2).paddedLeft ('0', 5);
}

class Content : public juce::Component,
                private juce::ListBoxModel,
                private Project::Listener
{
public:
    explicit Content (AppState& a) : app (a)
    {
        list.setModel (this);
        list.setRowHeight (26);
        list.setColour (juce::ListBox::backgroundColourId, bodyTop);
        addAndMakeVisible (list);

        add.onClick = [this] { app.insertMarker (app.engine->getPositionSeconds()); };
        region.onClick = [this] { app.insertRegion(); };
        go.onClick = [this] { goToSelected(); };
        rename.onClick = [this] { renameSelected(); };
        loop.onClick = [this]
        {
            if (auto* m = selected(); m != nullptr && m->isRegion())
            {
                app.selStart = m->time;
                app.selEnd = m->end;
                app.project.loopOn = true;
                app.project.sendSettings();
            }
        };
        remove.onClick = [this]
        {
            if (auto* m = selected())
            {
                const auto id = m->id;
                app.project.checkpoint();
                std::erase_if (app.project.markers, [&] (const Marker& x) { return x.id == id; });
                app.project.sendSettings();
            }
        };
        region.setTooltip (TRANS ("A region over the time selection (drag on the ruler first)"));
        loop.setTooltip (TRANS ("Sets the loop to the selected region"));
        for (auto* b : { &add, &region, &go, &rename, &loop, &remove })
            addAndMakeVisible (b);

        app.project.listeners.add (this);
        setSize (560, 380);
    }

    ~Content() override { app.project.listeners.remove (this); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        auto row2 = r.removeFromBottom (28);
        r.removeFromBottom (6);
        auto row1 = r.removeFromBottom (28);
        r.removeFromBottom (6);
        list.setBounds (r);
        for (auto* b : { &add, &region })
            b->setBounds (row1.removeFromLeft (row1.getWidth() / (b == &add ? 2 : 1)).reduced (2, 0));
        for (auto* b : { &go, &rename, &loop, &remove })
            b->setBounds (row2.removeFromLeft (row2.getWidth() / (b == &go ? 4 : b == &rename ? 3 : b == &loop ? 2 : 1)).reduced (2, 0));
    }

private:
    Marker* selected()
    {
        const int row = list.getSelectedRow();
        return row >= 0 && row < (int) app.project.markers.size() ? &app.project.markers[(size_t) row] : nullptr;
    }

    void goToSelected()
    {
        if (auto* m = selected())
            app.engine->setPosition (m->time);
    }

    void renameSelected()
    {
        auto* m = selected();
        if (m == nullptr)
            return;
        const auto id = m->id;
        auto* w = new juce::AlertWindow (m->isRegion() ? TRANS ("Rename the region") : TRANS ("Rename the marker"), {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", m->name, TRANS ("Name"));
        w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Content> (this), w, id] (int r)
        {
            if (safe == nullptr || r != 1)
                return;
            for (auto& mk : safe->app.project.markers)
                if (mk.id == id)
                {
                    safe->app.project.checkpoint();
                    mk.name = w->getTextEditorContents ("name");
                    safe->app.project.sendSettings();
                }
        }), true);
    }

    // ListBoxModel
    int getNumRows() override { return (int) app.project.markers.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool isSelected) override
    {
        if (row < 0 || row >= (int) app.project.markers.size())
            return;
        auto& m = app.project.markers[(size_t) row];
        if (isSelected)
        {
            g.setColour (blue.withAlpha (0.16f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (m.isRegion() ? violet : red);
        g.fillRoundedRectangle (8.0f, (float) h * 0.5f - 5.0f, 10.0f, 10.0f, 2.0f);
        g.setColour (ink);
        g.setFont (font (13.0f, true));
        g.drawText (m.name, 28, 0, w - 28 - 220, h, juce::Justification::centredLeft, true);
        g.setColour (inkDim);
        g.setFont (mono (12.0f));
        g.drawText (clock (m.time), w - 210, 0, 90, h, juce::Justification::centredRight, false);
        if (m.isRegion())
            g.drawText ("+ " + clock (m.end - m.time), w - 112, 0, 100, h, juce::Justification::centredRight, false);
        g.setColour (groove.withAlpha (0.5f));
        g.fillRect (0, h - 1, w, 1);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) app.project.markers.size())
            app.engine->setPosition (app.project.markers[(size_t) row].time);
    }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { renameSelected(); }
    void deleteKeyPressed (int) override { remove.triggerClick(); }

    // Project::Listener
    void settingsChanged() override
    {
        list.updateContent();
        list.repaint();
    }

    AppState& app;
    juce::ListBox list;
    juce::TextButton add { TRANS ("Marker at the cursor") }, region { TRANS ("Region from the selection") }, go { TRANS ("Go to") }, rename { TRANS ("Rename...") },
                     loop { TRANS ("Loop the region") }, remove { TRANS ("Delete") };
};

juce::Component::SafePointer<juce::DialogWindow> openWindow;
}

void MarkerList::show (AppState& app)
{
    if (openWindow == nullptr)
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new Content (app));
        o.dialogTitle = TRANS ("Markers and regions");
        o.dialogBackgroundColour = bodyTop;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        openWindow = o.launchAsync();
    }
    if (openWindow != nullptr)
        openWindow->toFront (true);
}
}

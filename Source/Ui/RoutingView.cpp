#include "RoutingView.h"
#include "Mixer.h"

namespace daw
{
using namespace theme;

namespace
{
constexpr int moduleW = 176, titleH = 24, rowH = 24, gapX = 110, gapY = 12, margin = 14;
constexpr float jackR = 6.0f, monoR = 4.5f;

juce::String pairName (int channel) { return juce::String (channel + 1) + "+" + juce::String (channel + 2); }
}

// The routing as a rack: a module for every track, the master, the sound card's inputs and outputs and the MIDI input, each with
// sockets; a cable joins an output socket (right side) to an input socket (left side). Output sockets come as a pair (stereo, the
// big one) and its left and right channels (mono); a stereo cable goes pair to pair, a mono one from a channel.
class RoutingView::Canvas : public juce::Component
{
public:
    explicit Canvas (AppState& a) : app (a)
    {
        setWantsKeyboardFocus (true);
        rebuild();
    }

    // Lays the rack out again from the project
    void rebuild()
    {
        modules.clear();
        cables.clear();
        auto& project = app.project;

        // --- what the sound card has, and what the project uses of it
        int inputs = 2, outputs = 2;
        if (auto* d = app.engine->deviceManager.getCurrentAudioDevice())
        {
            inputs = juce::jmax (2, d->getActiveInputChannels().countNumberOfSetBits());
            outputs = juce::jmax (2, d->getActiveOutputChannels().countNumberOfSetBits());
        }
        auto want = [] (int& n, int channel) { n = juce::jmax (n, channel + 2); };
        want (outputs, project.masterOut);
        for (auto& s : project.masterSends)
            if (s.to == Send::To::hardware)
                want (outputs, s.toChannel);
        for (auto& t : project.tracks)
        {
            if (t->out.kind == Output::Kind::hardware)
                want (outputs, t->out.channel);
            for (auto& s : t->sends)
                if (s.to == Send::To::hardware)
                    want (outputs, s.toChannel);
            if ((t->armed || t->inputPatched) && t->input == Track::Input::audio)
            {
                want (inputs, t->inputChannel);
                for (auto& tap : t->moreInputs)
                    want (inputs, tap.channel);
            }
        }
        inputs += inputs & 1;
        outputs += outputs & 1;

        // --- modules
        std::map<juce::String, int> moduleOf;   // track id -> module
        const int deviceIn = (int) modules.size();
        {
            Module m;
            m.type = Module::Type::deviceIn;
            m.key = "devin";
            m.name = TRANS ("Inputs");
            m.colour = inkDim;
            for (int ch = 0; ch < inputs; ch += 2)
                m.rows.push_back ({ TRANS ("In ") + pairName (ch), Jack::Group::device, ch });
            modules.push_back (std::move (m));
        }
        const int midiIn = (int) modules.size();
        {
            Module m;
            m.type = Module::Type::midiIn;
            m.key = "midiin";
            m.name = TRANS ("MIDI");
            m.colour = inkDim;
            m.rows.push_back ({ TRANS ("Keyboards"), Jack::Group::midi, 0 });
            modules.push_back (std::move (m));
        }
        for (auto& t : project.tracks)
        {
            Module m;
            m.type = Module::Type::track;
            m.id = t->id;
            m.key = t->id.toString();
            m.name = t->name;
            m.colour = t->colour;
            m.rows.push_back ({ TRANS ("In"), Jack::Group::main, 0, TRANS ("Out"), Jack::Group::main });
            m.rows.push_back ({ TRANS ("Sidechain"), Jack::Group::sidechain, 2, TRANS ("Pre fader"), Jack::Group::pre });
            for (int b : auxBuses (*t))
                m.rows.push_back ({ {}, Jack::Group::none, 0, TRANS ("Aux ") + juce::String (b + 1), Jack::Group::aux, b });
            moduleOf[t->id.toString()] = (int) modules.size();
            modules.push_back (std::move (m));
        }
        const int masterModule = (int) modules.size();
        {
            Module m;
            m.type = Module::Type::master;
            m.key = "master";
            m.name = TRANS ("Master");
            m.colour = orange;
            m.rows.push_back ({ TRANS ("In"), Jack::Group::main, 0, TRANS ("Out"), Jack::Group::main });
            modules.push_back (std::move (m));
        }
        const int deviceOut = (int) modules.size();
        {
            Module m;
            m.type = Module::Type::deviceOut;
            m.key = "devout";
            m.name = TRANS ("Outputs");
            m.colour = inkDim;
            for (int ch = 0; ch < outputs; ch += 2)
                m.rows.push_back ({ TRANS ("Out ") + pairName (ch), Jack::Group::device, ch });
            modules.push_back (std::move (m));
        }
        for (auto& m : modules)
            buildJacks (m);

        // --- cables
        auto jackIndex = [&] (int module, bool output, Jack::Group group, Jack::Part part, int index)
        {
            auto& jacks = modules[(size_t) module].jacks;
            for (size_t i = 0; i < jacks.size(); ++i)
                if (jacks[i].isOutput == output && jacks[i].group == group && jacks[i].part == part && jacks[i].index == index)
                    return (int) i;
            return -1;
        };
        auto add = [&] (Cable c)
        {
            if (c.from.jack >= 0 && c.to.jack >= 0)
                cables.push_back (std::move (c));
        };
        auto hwTarget = [&] (int channel, bool stereo, int& jack)   // the device output socket a cable to this channel plugs into
        {
            const int pair = channel & ~1;
            const auto part = stereo ? Jack::Part::pair : (channel & 1) ? Jack::Part::right : Jack::Part::left;
            jack = jackIndex (deviceOut, false, Jack::Group::device, part, pair);
        };

        for (auto& t : project.tracks)
        {
            const int from = moduleOf[t->id.toString()];
            if (t->out.kind != Output::Kind::none)
            {
                Cable c;
                c.kind = Cable::Kind::main;
                c.track = t->id;
                c.key = "m" + t->id.toString();
                c.stereo = true;
                c.colour = t->colour;
                c.from = { from, jackIndex (from, true, Jack::Group::main, Jack::Part::pair, 0) };
                if (t->out.kind == Output::Kind::track && moduleOf.count (t->out.track.toString()) > 0)
                    c.to = { moduleOf[t->out.track.toString()], jackIndex (moduleOf[t->out.track.toString()], false, Jack::Group::main, Jack::Part::pair, 0) };
                else if (t->out.kind == Output::Kind::hardware)
                {
                    c.to.module = deviceOut;
                    hwTarget (t->out.channel, true, c.to.jack);
                }
                else
                    c.to = { masterModule, jackIndex (masterModule, false, Jack::Group::main, Jack::Part::pair, 0) };
                add (c);
            }
            for (auto& s : t->sends)
            {
                Cable c;
                c.kind = Cable::Kind::send;
                c.track = t->id;
                c.send = s.id;
                c.key = "s" + s.id.toString();
                c.stereo = s.mono == 0;
                c.colour = t->colour;
                c.muted = s.mute;
                c.label = levelText (s);
                const auto part = s.mono == 1 ? Jack::Part::left : s.mono == 2 ? Jack::Part::right : Jack::Part::pair;
                c.from = { from, jackIndex (from, true, s.srcBus > 0 ? Jack::Group::aux : s.preFader ? Jack::Group::pre : Jack::Group::main, part, s.srcBus) };
                if (s.to == Send::To::master)
                    c.to = { masterModule, jackIndex (masterModule, false, Jack::Group::main, Jack::Part::pair, 0) };
                else if (s.to == Send::To::hardware)
                {
                    c.to.module = deviceOut;
                    hwTarget (s.toChannel, s.mono == 0, c.to.jack);
                }
                else if (auto dest = moduleOf.find (s.dest.toString()); dest != moduleOf.end())
                    c.to = { dest->second, jackIndex (dest->second, false, s.toChannel == 2 ? Jack::Group::sidechain : Jack::Group::main, Jack::Part::pair, s.toChannel == 2 ? 2 : 0) };
                add (c);
            }
            if (auto fed = moduleOf.find (t->fedBy.toString()); ! t->fedBy.isNull() && fed != moduleOf.end())
            {
                Cable c;
                c.kind = Cable::Kind::fed;
                c.track = t->id;
                c.key = "f" + t->id.toString();
                c.stereo = true;
                c.colour = project.findTrack (t->fedBy) != nullptr ? project.findTrack (t->fedBy)->colour : t->colour;
                c.from = { fed->second, jackIndex (fed->second, true, Jack::Group::aux, Jack::Part::pair, t->fedBus) };
                c.to = { from, jackIndex (from, false, Jack::Group::main, Jack::Part::pair, 0) };
                add (c);
            }
            if (t->armed || t->inputPatched)
            {
                Cable c;
                c.kind = Cable::Kind::input;
                c.track = t->id;
                c.key = "i" + t->id.toString();
                c.colour = inkDim;
                c.stereo = false;
                c.to = { from, jackIndex (from, false, Jack::Group::main, Jack::Part::pair, 0) };
                if (t->input == Track::Input::midi)
                    c.from = { midiIn, jackIndex (midiIn, true, Jack::Group::midi, Jack::Part::pair, 0) };
                else
                {
                    c.stereo = t->inputStereo;
                    c.from.module = deviceIn;
                    const int pair = t->inputChannel & ~1;
                    const auto part = t->inputStereo ? Jack::Part::pair : (t->inputChannel & 1) ? Jack::Part::right : Jack::Part::left;
                    c.from.jack = jackIndex (deviceIn, true, Jack::Group::device, part, pair);
                }
                add (c);
                if (t->input == Track::Input::audio)
                    for (size_t k = 0; k < t->moreInputs.size(); ++k)
                    {
                        const auto& tap = t->moreInputs[k];
                        Cable x = c;
                        x.tap = (int) k;
                        x.key = c.key + "#" + juce::String ((int) k);
                        x.stereo = tap.stereo;
                        const int pair = tap.channel & ~1;
                        const auto part = tap.stereo ? Jack::Part::pair : (tap.channel & 1) ? Jack::Part::right : Jack::Part::left;
                        x.from.jack = jackIndex (deviceIn, true, Jack::Group::device, part, pair);
                        add (x);
                    }
            }
        }
        {
            Cable c;
            c.kind = Cable::Kind::masterOut;
            c.key = "mo";
            c.stereo = true;
            c.colour = orange;
            c.from = { masterModule, jackIndex (masterModule, true, Jack::Group::main, Jack::Part::pair, 0) };
            c.to.module = deviceOut;
            hwTarget (project.masterOut, true, c.to.jack);
            add (c);
        }
        for (auto& s : project.masterSends)
        {
            Cable c;
            c.kind = Cable::Kind::masterSend;
            c.send = s.id;
            c.key = "M" + s.id.toString();
            c.stereo = s.mono == 0;
            c.colour = orange;
            c.muted = s.mute;
            c.label = levelText (s);
            const auto part = s.mono == 1 ? Jack::Part::left : s.mono == 2 ? Jack::Part::right : Jack::Part::pair;
            c.from = { masterModule, jackIndex (masterModule, true, Jack::Group::main, part, 0) };
            if (s.to == Send::To::hardware)
            {
                c.to.module = deviceOut;
                hwTarget (s.toChannel, s.mono == 0, c.to.jack);
            }
            else if (auto dest = moduleOf.find (s.dest.toString()); dest != moduleOf.end())
            {
                c.to = { dest->second, jackIndex (dest->second, false, s.toChannel == 2 ? Jack::Group::sidechain : Jack::Group::main, Jack::Part::pair, s.toChannel == 2 ? 2 : 0) };
                c.muted = s.mute || ! project.canRoute (Project::masterTrackId(), s.dest);   // silent: it would be a loop
            }
            else
                continue;
            add (c);
        }

        layoutModules (masterModule, deviceOut);
        for (auto& c : cables)
            buildPath (c);
        repaint();
    }

    // At least as big as the visible area, so the whole panel takes the mouse
    void fit (int w, int h) { setSize (juce::jmax (w, contentW), juce::jmax (h, contentH)); }

    void resized() override
    {
        if (onSize)
            onSize();
    }

    std::function<void()> onSize;
    std::function<void (juce::Point<float> anchor, float factor)> onZoom;   // mouse wheel over empty space
    std::function<void (juce::Point<float> screenDelta)> onPan;            // middle button drag: how far the mouse moved

    void paint (juce::Graphics& g) override
    {
        if (app.project.tracks.empty())
        {
            g.setColour (inkDim);
            g.setFont (font (14.0f));
            g.drawText (TRANS ("Add a track to route it here"), getLocalBounds(), juce::Justification::centred);
        }

        for (size_t i = 0; i < modules.size(); ++i)
            drawModule (g, (int) i);

        std::set<std::pair<int, int>> lit;   // the sockets that have a cable
        for (auto& c : cables)
        {
            lit.insert ({ c.from.module, c.from.jack });
            lit.insert ({ c.to.module, c.to.jack });
        }
        for (size_t m = 0; m < modules.size(); ++m)
            for (size_t j = 0; j < modules[m].jacks.size(); ++j)
                drawJack (g, (int) m, (int) j, lit.count ({ (int) m, (int) j }) > 0);

        for (size_t i = 0; i < cables.size(); ++i)
            if (! (dragging && cables[i].key == grabbedKey))
                drawCable (g, cables[i], cables[i].key == selected, (int) i == hoverCable || cutKeys.count (cables[i].key) > 0);

        if (dragging)
        {
            const auto a = jackPoint (dragFrom);
            juce::Path p;
            hang (p, a, dragPoint);
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.strokePath (p, juce::PathStrokeType (jackAt (dragPoint, true).module >= 0 ? 4.5f : 3.5f));
            g.setColour (orange.withAlpha (0.9f));
            g.strokePath (p, juce::PathStrokeType (2.5f));
            const auto target = jackAt (dragPoint, true);
            if (target.module >= 0 && canConnect (dragFrom, target))
            {
                const auto c = jackPoint (target);
                g.setColour (green);
                g.drawEllipse (c.x - 10.0f, c.y - 10.0f, 20.0f, 20.0f, 2.5f);
            }
        }

        if (banding)
        {
            g.setColour (blue.withAlpha (0.14f));
            g.fillRect (band);
            g.setColour (blue.withAlpha (0.6f));
            g.drawRect (band, 1.0f);
        }

        if (cutting && cutTrail.size() > 1)
        {
            juce::Path p;
            p.startNewSubPath (cutTrail.front());
            for (auto& pt : cutTrail)
                p.lineTo (pt);
            g.setColour (juce::Colours::red.withAlpha (0.7f));
            g.strokePath (p, juce::PathStrokeType (1.5f));
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        int newHover = -1;
        const bool overJack = jackAt (p, false).module >= 0 && jackIsOutput (jackAt (p, false));
        if (! overJack)
            newHover = cableAt (p);
        setMouseCursor (overJack ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (newHover != hoverCable)
        {
            hoverCable = newHover;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoverCable >= 0)
        {
            hoverCable = -1;
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        if (e.mods.isMiddleButtonDown())
        {
            panning = true;
            panFrom = e.getScreenPosition().toFloat();
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            return;
        }
        if (e.mods.isPopupMenu())
        {
            // right button: drag across cables to cut them on release; a plain click opens the cable's menu
            cutting = true;
            cutMoved = false;
            cutTrail = { e.position };
            cutKeys.clear();
            downCable = cableAt (e.position);
            selected = downCable >= 0 ? cables[(size_t) downCable].key : juce::String();
            if (downCable >= 0)
                cutKeys.insert (selected);
            repaint();
            return;
        }
        if (const auto jack = jackAt (e.position, false); jack.module >= 0 && jackIsOutput (jack))
        {
            dragging = true;
            dragFrom = jack;
            dragPoint = e.position;
            return;
        }
        if (const auto jack = jackAt (e.position, true); jack.module >= 0)
        {
            // the end of the only cable that arrives here: drag it to another socket
            int found = -1, count = 0;
            for (size_t k = 0; k < cables.size(); ++k)
                if (cables[k].to.module == jack.module && cables[k].to.jack == jack.jack)
                {
                    found = (int) k;
                    ++count;
                }
            if (count == 1 && movable (cables[(size_t) found]))
            {
                grabbedKey = cables[(size_t) found].key;
                dragging = true;
                dragFrom = cables[(size_t) found].from;
                dragPoint = e.position;
                repaint();
                return;
            }
        }
        for (int i = (int) modules.size() - 1; i >= 0; --i)
            if (modules[(size_t) i].r.contains (e.position.toInt()))
            {
                auto& key = modules[(size_t) i].key;
                if (e.mods.isShiftDown())
                {
                    if (! picked.erase (key))
                        picked.insert (key);
                }
                else if (picked.count (key) == 0)
                    picked = { key };
                moving = i;
                downPoint = e.position;
                moveStart.clear();   // the picked modules follow the one that is dragged
                for (auto& m : modules)
                    if (picked.count (m.key) > 0)
                        moveStart[m.key] = m.r.getPosition();
                repaint();
                return;
            }
        const int c = cableAt (e.position);
        selected = c >= 0 ? cables[(size_t) c].key : juce::String();
        if (c < 0)   // empty space: a rectangle that picks the modules it touches (shift adds to the picked ones)
        {
            banding = true;
            bandBase = e.mods.isShiftDown() ? picked : std::set<juce::String>();
            picked = bandBase;
            downPoint = e.position;
            band = {};
        }
        else
            picked.clear();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (panning)
        {
            const auto now = e.getScreenPosition().toFloat();   // screen coordinates: the canvas moves under the mouse as it scrolls
            if (onPan)
                onPan (now - panFrom);
            panFrom = now;
            return;
        }
        if (cutting)
        {
            cutMoved = cutMoved || e.getDistanceFromDragStart() > 4;
            if (const int c = cableAt (e.position); cutMoved && c >= 0)
                cutKeys.insert (cables[(size_t) c].key);
            cutTrail.push_back (e.position);
            repaint();
            return;
        }
        if (banding)
        {
            band = juce::Rectangle<float> (downPoint, e.position);
            picked = bandBase;
            for (auto& m : modules)
                if (m.r.toFloat().intersects (band))
                    picked.insert (m.key);
            repaint();
            return;
        }
        if (moving >= 0)
        {
            const auto d = (e.position - downPoint).toInt();
            int right = getWidth(), bottom = getHeight();
            for (auto& m : modules)
                if (auto it = moveStart.find (m.key); it != moveStart.end())
                {
                    m.r.setPosition (juce::jmax (0, it->second.x + d.x), juce::jmax (0, it->second.y + d.y));
                    app.project.routingLayout[m.key] = m.r.getPosition();
                    right = juce::jmax (right, m.r.getRight() + margin);
                    bottom = juce::jmax (bottom, m.r.getBottom() + margin);
                }
            for (auto& c : cables)
                buildPath (c);
            setSize (right, bottom);
            repaint();
            return;
        }
        if (dragging)
        {
            dragPoint = e.position;
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (panning)
        {
            panning = false;
            setMouseCursor (juce::MouseCursor::NormalCursor);
            return;
        }
        if (cutting)
        {
            cutting = false;
            const auto keys = cutKeys;
            cutKeys.clear();
            cutTrail.clear();
            if (cutMoved)
            {
                for (auto& key : keys)
                    for (size_t k = 0; k < cables.size(); ++k)   // a removal rebuilds the rack: find each cable again
                        if (cables[k].key == key)
                        {
                            removeCable ((int) k);
                            break;
                        }
            }
            else if (downCable >= 0 && downCable < (int) cables.size())
                showCableMenu (downCable, e.getScreenPosition());
            repaint();
            return;
        }
        if (banding)
        {
            banding = false;
            repaint();
            return;
        }
        if (moving >= 0 && e.mouseWasDraggedSinceMouseDown())
            app.project.sendSettings();   // the places are saved with the session
        moving = -1;
        if (! dragging)
            return;
        dragging = false;
        auto to = jackAt (e.position, true);
        if (to.module < 0)
            to = moduleDefaultInput (e.position);
        const auto grabbed = std::exchange (grabbedKey, juce::String());
        if (grabbed.isNotEmpty())
        {
            // moving the end of a cable: cut it and patch it again in one undo step; dropped where it was or nowhere, it stays
            int k = -1;
            for (size_t i = 0; i < cables.size(); ++i)
                if (cables[i].key == grabbed)
                    k = (int) i;
            if (k >= 0 && to.module >= 0 && (to.module != cables[(size_t) k].to.module || to.jack != cables[(size_t) k].to.jack) && canConnect (dragFrom, to))
            {
                removeCable (k);
                stepSuppressed = true;
                connect (dragFrom, to);
                stepSuppressed = false;
            }
            else
                repaint();
            return;
        }
        if (to.module >= 0 && canConnect (dragFrom, to))
            connect (dragFrom, to);
        else
            repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int c = cableAt (e.position);
        if (c < 0)
            return;
        if (editable (cables[(size_t) c]))
            showCablePanel (c, e.getScreenPosition());
        else
            showCableMenu (c, e.getScreenPosition());   // a main output, an input or an instrument output has no level of its own: only its menu
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected.isNotEmpty())
            for (size_t i = 0; i < cables.size(); ++i)
                if (cables[i].key == selected)
                {
                    removeCable ((int) i);
                    return true;
                }
        return false;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int c = cableAt (e.position);
        if (c < 0 || ! editable (cables[(size_t) c]))
        {
            if (onZoom && wheel.deltaY != 0.0f)
                onZoom (e.position, wheel.deltaY > 0 ? 1.1f : 1.0f / 1.1f);
            return;
        }
        if (auto* s = sendOf (cables[(size_t) c]))
        {
            const auto now = juce::Time::getMillisecondCounter();
            if (now - lastWheelStep > 600)
                app.project.checkpoint (false, false, false, true);
            lastWheelStep = now;
            s->db = juce::jlimit (-60.0f, 12.0f, s->db + (wheel.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f));
            app.project.sendMix();
        }
    }

private:
    juce::uint32 lastWheelStep = 0;

    struct Jack
    {
        enum class Group { none, main, pre, aux, sidechain, device, midi };
        enum class Part { pair, left, right };
        bool isOutput = false;
        Group group = Group::main;
        Part part = Part::pair;
        int index = 0;               // aux: the extra output; device: the first channel of the pair; sidechain: 2
        juce::Point<float> rel;      // from the module's corner
        juce::String label;
    };
    struct Row   // one line of a module: an input side and an output side
    {
        juce::String inLabel;
        Jack::Group inGroup = Jack::Group::none;
        int inIndex = 0;
        juce::String outLabel;
        Jack::Group outGroup = Jack::Group::none;
        int outIndex = 0;
    };
    struct Module
    {
        enum class Type { deviceIn, midiIn, track, master, deviceOut };
        Type type = Type::track;
        juce::Uuid id;
        juce::String name, key;
        juce::Colour colour;
        juce::Rectangle<int> r;
        std::vector<Row> rows;
        std::vector<Jack> jacks;
    };
    struct JackRef
    {
        int module = -1, jack = -1;
    };
    struct Cable
    {
        enum class Kind { main, send, fed, input, masterOut, masterSend };
        Kind kind = Kind::main;
        juce::String key, label;
        juce::Uuid track, send;
        int tap = -1;   // an input cable: -1 the track's own input, k its k-th further input
        JackRef from, to;
        bool stereo = true, muted = false;
        juce::Colour colour;
        juce::Path path;
        std::vector<juce::Point<float>> points;   // along the curve, for picking
        juce::Point<float> middle;
    };

    // ---------------------------------------------------------------- the model
    static juce::String levelText (const Send& s)
    {
        return (s.db <= -59.9f ? juce::String ("-inf") : juce::String (s.db, 1)) + TRANS (" dB") + (s.preFader ? TRANS (" pre") : "");
    }

    // The extra outputs of the track's instrument (counted from 1), and those the project already uses
    std::vector<int> auxBuses (const Track& t) const
    {
        std::set<int> buses;
        for (auto& slot : t.plugins)
            if (auto* p = app.engine->getPluginInstance (slot.id); p != nullptr && p->acceptsMidi())
                for (int b = 1; b < p->getBusCount (false); ++b)
                    if (p->getChannelCountOfBus (false, b) >= 2)
                        buses.insert (b);
        for (auto& s : t.sends)
            if (s.srcBus > 0)
                buses.insert (s.srcBus);
        for (auto& other : app.project.tracks)
            if (other->fedBy == t.id)
                buses.insert (other->fedBus);
        return { buses.begin(), buses.end() };
    }

    Send* sendOf (const Cable& c) const
    {
        if (c.kind == Cable::Kind::masterSend)
        {
            for (auto& s : app.project.masterSends)
                if (s.id == c.send)
                    return &s;
        }
        else if (c.kind == Cable::Kind::send)
            if (auto* t = app.project.findTrack (c.track))
                for (auto& s : t->sends)
                    if (s.id == c.send)
                        return &s;
        return nullptr;
    }

    // the cables whose end can be moved to another socket (an instrument output or the master's main pair would change meaning)
    static bool movable (const Cable& c)
    {
        return c.kind == Cable::Kind::main || c.kind == Cable::Kind::send || c.kind == Cable::Kind::masterSend || c.kind == Cable::Kind::input;
    }

    void step()   // one undo step for a routing change; moving a cable's end is one step for the removal and the new patch together
    {
        if (! stepSuppressed)
            app.project.checkpoint (false, false, false, true);
    }

    static bool editable (const Cable& c) { return c.kind == Cable::Kind::send || c.kind == Cable::Kind::masterSend; }

    bool jackIsOutput (const JackRef& r) const { return modules[(size_t) r.module].jacks[(size_t) r.jack].isOutput; }
    const Jack& jackOf (const JackRef& r) const { return modules[(size_t) r.module].jacks[(size_t) r.jack]; }

    bool canConnect (const JackRef& from, const JackRef& to) const
    {
        if (from.module == to.module || ! jackIsOutput (from) || jackIsOutput (to))
            return false;
        auto& f = modules[(size_t) from.module];
        auto& t = modules[(size_t) to.module];
        auto& fj = jackOf (from);
        auto& tj = jackOf (to);
        if (f.type == Module::Type::deviceIn || f.type == Module::Type::midiIn)
            return t.type == Module::Type::track && tj.group == Jack::Group::main;
        if (f.type == Module::Type::master)
            return t.type == Module::Type::deviceOut
                   || (t.type == Module::Type::track && app.project.canFeedFromMaster (t.id, tj.group == Jack::Group::sidechain));
        if (t.type == Module::Type::track)
            return app.project.canRoute (f.id, t.id);
        if (t.type == Module::Type::master)
            return app.project.canRoute (f.id, Project::masterTrackId());
        (void) fj;
        return t.type == Module::Type::deviceOut;
    }

    // Makes the connection in the project: the main output of a track when it has none, else a send
    void connect (const JackRef& from, const JackRef& to)
    {
        const auto f = modules[(size_t) from.module];   // copies: the change rebuilds the rack
        const auto t = modules[(size_t) to.module];
        const auto fj = jackOf (from);
        const auto tj = jackOf (to);
        auto& project = app.project;

        if (f.type == Module::Type::deviceIn || f.type == Module::Type::midiIn)
        {
            if (auto* tr = project.findTrack (t.id))
            {
                // a second input cable from the sound card adds to the first: the inputs of a track are summed
                if (f.type == Module::Type::deviceIn && (tr->armed || tr->inputPatched) && tr->input == Track::Input::audio)
                {
                    const InputTap tap { fj.index + (fj.part == Jack::Part::right ? 1 : 0), fj.part == Jack::Part::pair };
                    const auto same = [&] (int channel, bool stereo) { return channel == tap.channel && stereo == tap.stereo; };
                    if (same (tr->inputChannel, tr->inputStereo) || (int) tr->moreInputs.size() >= maxInputTaps - 1
                        || std::any_of (tr->moreInputs.begin(), tr->moreInputs.end(), [&] (auto& o) { return same (o.channel, o.stereo); }))
                        return;
                    step();
                    tr->moreInputs.push_back (tap);
                    project.sendMix();
                    return;
                }
                step();
                tr->moreInputs.clear();
                tr->input = f.type == Module::Type::midiIn ? Track::Input::midi : Track::Input::audio;
                if (f.type == Module::Type::deviceIn)
                {
                    tr->inputChannel = fj.index + (fj.part == Jack::Part::right ? 1 : 0);
                    tr->inputStereo = fj.part == Jack::Part::pair;
                }
                tr->armed = true;
                tr->inputPatched = true;
                project.sendMix();
            }
            return;
        }

        // where it goes
        Send s;
        if (t.type == Module::Type::master)
            s.to = Send::To::master;
        else if (t.type == Module::Type::deviceOut)
        {
            s.to = Send::To::hardware;
            s.toChannel = tj.index + (tj.part == Jack::Part::right ? 1 : 0);
        }
        else
        {
            s.dest = t.id;
            s.toChannel = tj.group == Jack::Group::sidechain ? 2 : 0;
        }
        s.mono = fj.part == Jack::Part::left ? 1 : fj.part == Jack::Part::right ? 2 : 0;

        if (f.type == Module::Type::master && t.type == Module::Type::track)
        {
            step();
            if (! project.feedFromMaster (s))   // that cable is there already
            {
                if (! stepSuppressed)
                    project.discardCheckpoint();
                return;
            }
            project.sendStructure();
            return;
        }

        if (f.type == Module::Type::master)
        {
            // a mono channel onto a stereo pair of outputs plays on both
            const bool both = s.mono != 0 && tj.part == Jack::Part::pair;
            step();
            for (int side = 0; side < (both ? 2 : 1); ++side)
            {
                Send m = s;
                m.toChannel += side;
                project.masterSends.push_back (m);
            }
            project.sendStructure();
            return;
        }

        auto* tr = project.findTrack (f.id);
        if (tr == nullptr)
            return;
        s.srcBus = fj.group == Jack::Group::aux ? fj.index : 0;
        s.preFader = fj.group == Jack::Group::pre;

        const bool plainMain = fj.group == Jack::Group::main && fj.part == Jack::Part::pair && s.toChannel != 2
                               && (t.type != Module::Type::deviceOut || tj.part == Jack::Part::pair);
        if (plainMain && tr->out.kind == Output::Kind::none)
        {
            step();
            tr->out = {};
            if (t.type == Module::Type::track)
            {
                tr->out.kind = Output::Kind::track;
                tr->out.track = t.id;
            }
            else if (t.type == Module::Type::deviceOut)
            {
                tr->out.kind = Output::Kind::hardware;
                tr->out.channel = s.toChannel;
            }
            project.sendStructure();
            return;
        }

        const bool both = s.mono != 0 && t.type == Module::Type::deviceOut && tj.part == Jack::Part::pair;
        bool stepped = false;
        for (int side = 0; side < (both ? 2 : 1); ++side)
        {
            Send x = s;
            x.toChannel += side;
            const bool same = std::any_of (tr->sends.begin(), tr->sends.end(), [&] (auto& o)
            {
                return o.to == x.to && o.dest == x.dest && o.toChannel == x.toChannel && o.srcBus == x.srcBus && o.mono == x.mono && o.preFader == x.preFader;
            });
            if (! same)
            {
                if (! std::exchange (stepped, true))
                    step();
                tr->sends.push_back (x);
            }
        }
        project.sendStructure();
    }

    void removeCable (int i)
    {
        const auto c = cables[(size_t) i];
        selected = {};
        auto& project = app.project;
        switch (c.kind)
        {
            case Cable::Kind::main:
                if (auto* t = project.findTrack (c.track))
                {
                    step();
                    t->out = {};
                    t->out.kind = Output::Kind::none;
                }
                project.sendStructure();
                break;
            case Cable::Kind::send:
                if (auto* t = project.findTrack (c.track))
                {
                    step();
                    std::erase_if (t->sends, [&] (auto& s) { return s.id == c.send; });
                }
                project.sendStructure();
                break;
            case Cable::Kind::fed:
                project.setOutputFeed (c.track, juce::Uuid::null(), 0);
                break;
            case Cable::Kind::input:
                if (auto* t = project.findTrack (c.track))
                {
                    step();
                    if (c.tap >= 0 && c.tap < (int) t->moreInputs.size())
                        t->moreInputs.erase (t->moreInputs.begin() + c.tap);
                    else if (! t->moreInputs.empty())   // the first of the others becomes the track's own input
                    {
                        t->inputChannel = t->moreInputs.front().channel;
                        t->inputStereo = t->moreInputs.front().stereo;
                        t->moreInputs.erase (t->moreInputs.begin());
                    }
                    else
                        t->armed = t->inputPatched = false;
                }
                project.sendMix();
                break;
            case Cable::Kind::masterSend:
                step();
                std::erase_if (project.masterSends, [&] (auto& s) { return s.id == c.send; });
                project.sendStructure();
                break;
            case Cable::Kind::masterOut:
            {
                // the master must play somewhere: another stereo cable takes over
                auto it = std::find_if (project.masterSends.begin(), project.masterSends.end(), [] (auto& s) { return s.mono == 0 && s.to == Send::To::hardware; });
                if (it == project.masterSends.end())
                {
                    if (app.notify)
                        app.notify (TRANS ("The master has to play on some outputs: add another cable first"));
                    break;
                }
                step();
                project.masterOut = it->toChannel;
                project.masterSends.erase (it);
                project.sendStructure();
                break;
            }
        }
    }

    void showCableMenu (int i, juce::Point<int> screen)
    {
        const auto c = cables[(size_t) i];
        juce::PopupMenu menu;
        if (editable (c))
            menu.addItem (1, TRANS ("Level, pan, mute..."));
        menu.addItem (2, c.kind == Cable::Kind::input ? TRANS ("Disarm the track") : TRANS ("Remove the cable"));
        menu.showMenuAsync ({}, [safe = SafePointer<Canvas> (this), key = c.key, screen] (int result)
        {
            if (safe == nullptr || result == 0)
                return;
            for (size_t k = 0; k < safe->cables.size(); ++k)
                if (safe->cables[k].key == key)
                {
                    if (result == 1)
                        safe->showCablePanel ((int) k, screen);
                    else
                        safe->removeCable ((int) k);
                    break;
                }
        });
    }

    // A small box with the cable's level, pan, mute and, for a track's own sound, before or after the fader
    class CablePanel : public juce::Component
    {
    public:
        CablePanel (AppState& a, juce::Uuid track, juce::Uuid send, bool fromTrack) : app (a), trackId (track), sendId (send)
        {
            auto* s = find();
            if (s == nullptr)
                return;
            level.setRange (-60.0, 12.0, 0.1);
            level.setSkewFactorFromMidPoint (-12.0);
            level.setDoubleClickReturnValue (true, 0.0);
            level.setTextValueSuffix (TRANS (" dB"));
            level.setValue (s->db, juce::dontSendNotification);
            pan.setRange (-1.0, 1.0, 0.01);
            pan.setDoubleClickReturnValue (true, 0.0);
            pan.setValue (s->pan, juce::dontSendNotification);
            for (auto* sl : { &level, &pan })
            {
                sl->setSliderStyle (juce::Slider::LinearHorizontal);
                sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
                addAndMakeVisible (*sl);
            }
            for (auto* l : { &levelText, &panText })
            {
                l->setFont (font (12.0f));
                addAndMakeVisible (*l);
            }
            levelText.setText (TRANS ("Level"), juce::dontSendNotification);
            panText.setText (TRANS ("Pan"), juce::dontSendNotification);
            mute.setClickingTogglesState (true);
            mute.setToggleState (s->mute, juce::dontSendNotification);
            mute.setColour (juce::TextButton::buttonOnColourId, orange);
            addAndMakeVisible (mute);
            pre.setClickingTogglesState (true);
            pre.setToggleState (s->preFader, juce::dontSendNotification);
            pre.setTooltip (TRANS ("Before the fader (on) or after it (off)"));
            pre.setEnabled (fromTrack && s->srcBus == 0);
            addAndMakeVisible (pre);
            level.onValueChange = [this] { if (auto* x = find()) { step(); x->db = (float) level.getValue(); app.project.sendMix(); } };
            pan.onValueChange = [this] { if (auto* x = find()) { step(); x->pan = (float) pan.getValue(); app.project.sendMix(); } };
            mute.onClick = [this] { if (auto* x = find()) { step(); x->mute = mute.getToggleState(); app.project.sendMix(); } };
            pre.onClick = [this] { if (auto* x = find()) { step(); x->preFader = pre.getToggleState(); app.project.sendStructure(); } };
            setSize (300, 92);
        }

        void resized() override
        {
            auto r = getLocalBounds().reduced (10, 8);
            auto row = r.removeFromTop (24);
            levelText.setBounds (row.removeFromLeft (44));
            level.setBounds (row);
            r.removeFromTop (4);
            row = r.removeFromTop (24);
            panText.setBounds (row.removeFromLeft (44));
            pan.setBounds (row);
            r.removeFromTop (4);
            row = r.removeFromTop (22);
            mute.setBounds (row.removeFromLeft (70));
            row.removeFromLeft (6);
            pre.setBounds (row.removeFromLeft (110));
        }

    private:
        Send* find() const
        {
            if (trackId.isNull())
            {
                for (auto& s : app.project.masterSends)
                    if (s.id == sendId)
                        return &s;
            }
            else if (auto* t = app.project.findTrack (trackId))
                for (auto& s : t->sends)
                    if (s.id == sendId)
                        return &s;
            return nullptr;
        }

        void step()   // one undo step for everything done in this box
        {
            if (! std::exchange (stepped, true))
                app.project.checkpoint (false, false, false, true);
        }

        AppState& app;
        bool stepped = false;
        juce::Uuid trackId, sendId;
        juce::Slider level, pan;
        juce::Label levelText, panText;
        juce::TextButton mute { TRANS ("Mute") }, pre { TRANS ("Pre fader") };
    };

    void showCablePanel (int i, juce::Point<int> screen)
    {
        const auto& c = cables[(size_t) i];
        auto content = std::make_unique<CablePanel> (app, c.kind == Cable::Kind::masterSend ? juce::Uuid::null() : c.track, c.send, c.kind == Cable::Kind::send);
        juce::CallOutBox::launchAsynchronously (std::move (content), { screen.x, screen.y, 1, 1 }, nullptr);
    }

    // ---------------------------------------------------------------- layout
    void buildJacks (Module& m)
    {
        m.jacks.clear();
        const float w = (float) moduleW;
        auto addPairJacks = [&] (bool output, float y, Jack::Group group, int index)
        {
            // the pair (big) and its left and right channels, on the module's outer edge
            auto make = [&] (Jack::Part part, float x)
            {
                Jack j;
                j.isOutput = output;
                j.group = group;
                j.part = part;
                j.index = index;
                j.rel = { x, y };
                m.jacks.push_back (j);
            };
            if (output)
            {
                make (Jack::Part::pair, w - 12.0f);
                make (Jack::Part::right, w - 32.0f);
                make (Jack::Part::left, w - 48.0f);
            }
            else
            {
                make (Jack::Part::pair, 12.0f);
                make (Jack::Part::left, 32.0f);
                make (Jack::Part::right, 48.0f);
            }
        };
        auto addOne = [&] (bool output, float y, Jack::Group group, int index)
        {
            Jack j;
            j.isOutput = output;
            j.group = group;
            j.index = index;
            j.rel = { output ? w - 12.0f : 12.0f, y };
            m.jacks.push_back (j);
        };
        float y = (float) titleH + (float) rowH * 0.5f;
        for (auto& row : m.rows)
        {
            switch (m.type)
            {
                case Module::Type::deviceIn:  addPairJacks (true, y, row.inGroup, row.inIndex); break;
                case Module::Type::midiIn:    addOne (true, y, row.inGroup, 0); break;
                case Module::Type::deviceOut: addPairJacks (false, y, row.inGroup, row.inIndex); break;
                default:
                    if (row.inGroup != Jack::Group::none)
                        addOne (false, y, row.inGroup, row.inIndex);
                    if (row.outGroup != Jack::Group::none)
                        addPairJacks (true, y, row.outGroup, row.outIndex);
                    break;
            }
            y += (float) rowH;
        }
        m.r.setSize (moduleW, titleH + (int) m.rows.size() * rowH + 6);
    }

    void layoutModules (int masterModule, int deviceOut)
    {
        // columns: a module sits one column to the right of everything that feeds it; the inputs are the first column
        std::vector<std::vector<int>> feeders (modules.size());
        for (auto& c : cables)
            if (c.kind != Cable::Kind::input)
                feeders[(size_t) c.to.module].push_back (c.from.module);
        std::vector<int> level (modules.size(), -1);
        std::function<int (int, int)> levelOf = [&] (int i, int depth) -> int
        {
            if (level[(size_t) i] >= 0 || depth > 40)
                return juce::jmax (0, level[(size_t) i]);
            int l = 0;
            for (int f : feeders[(size_t) i])
                l = juce::jmax (l, levelOf (f, depth + 1) + 1);
            return level[(size_t) i] = l;
        };
        int deepest = 0;
        for (size_t i = 0; i < modules.size(); ++i)
            if (modules[i].type == Module::Type::track)
                deepest = juce::jmax (deepest, levelOf ((int) i, 0));
        level[(size_t) masterModule] = deepest + 1;
        level[(size_t) deviceOut] = deepest + 2;

        std::map<int, int> columnY;
        for (size_t i = 0; i < modules.size(); ++i)
        {
            auto& m = modules[i];
            const int col = (m.type == Module::Type::deviceIn || m.type == Module::Type::midiIn) ? 0 : juce::jmax (0, level[i]) + 1;
            int& y = columnY[col];
            m.r.setPosition (margin + col * (moduleW + gapX), margin + y);
            y += m.r.getHeight() + gapY;
            if (auto it = app.project.routingLayout.find (m.key); it != app.project.routingLayout.end())
                m.r.setPosition (it->second);
        }
        contentW = contentH = 0;
        for (auto& m : modules)
        {
            contentW = juce::jmax (contentW, m.r.getRight() + margin);
            contentH = juce::jmax (contentH, m.r.getBottom() + margin);
        }
    }

    juce::Point<float> jackPoint (const JackRef& r) const
    {
        auto& m = modules[(size_t) r.module];
        return m.r.getPosition().toFloat() + m.jacks[(size_t) r.jack].rel;
    }

    float jackRadius (const Jack& j) const { return j.part == Jack::Part::pair ? jackR : monoR; }

    // The socket under a point, among the output ones (outputOnly false) or the input ones
    JackRef jackAt (juce::Point<float> p, bool inputsWanted) const
    {
        JackRef best;
        float bestDistance = 1.0e9f;
        for (size_t m = 0; m < modules.size(); ++m)
            for (size_t j = 0; j < modules[m].jacks.size(); ++j)
            {
                auto& jack = modules[m].jacks[j];
                if (jack.isOutput == inputsWanted)
                    continue;
                const float d = (modules[m].r.getPosition().toFloat() + jack.rel).getDistanceFrom (p);
                if (d <= jackRadius (jack) + 4.0f && d < bestDistance)
                {
                    bestDistance = d;
                    best = { (int) m, (int) j };
                }
            }
        return best;
    }

    // Dropping on a module's body plugs into its main input
    JackRef moduleDefaultInput (juce::Point<float> p) const
    {
        for (size_t m = 0; m < modules.size(); ++m)
            if (modules[m].type != Module::Type::deviceOut && modules[m].r.expanded (6, 3).toFloat().contains (p))
                for (size_t j = 0; j < modules[m].jacks.size(); ++j)
                {
                    auto& jack = modules[m].jacks[j];
                    if (! jack.isOutput && jack.part == Jack::Part::pair && jack.group != Jack::Group::sidechain)
                        return { (int) m, (int) j };
                }
        return {};
    }

    // ---------------------------------------------------------------- drawing
    // A cable hangs between its two sockets
    static void hang (juce::Path& p, juce::Point<float> a, juce::Point<float> b)
    {
        const float dx = std::abs (b.x - a.x), dist = a.getDistanceFrom (b);
        const float lead = juce::jmax (30.0f, dx * 0.35f), sag = 18.0f + dist * 0.12f;
        p.startNewSubPath (a);
        p.cubicTo (a.x + lead, a.y + sag, b.x - lead, b.y + sag, b.x, b.y);
    }

    void buildPath (Cable& c)
    {
        const auto a = jackPoint (c.from), b = jackPoint (c.to);
        c.path.clear();
        hang (c.path, a, b);
        const float dx = std::abs (b.x - a.x), dist = a.getDistanceFrom (b);
        const float lead = juce::jmax (30.0f, dx * 0.35f), sag = 18.0f + dist * 0.12f;
        const juce::Point<float> c1 (a.x + lead, a.y + sag), c2 (b.x - lead, b.y + sag);
        c.points.clear();
        for (int i = 0; i <= 24; ++i)
        {
            const float t = (float) i / 24.0f, u = 1.0f - t;
            c.points.push_back (a * (u * u * u) + c1 * (3 * u * u * t) + c2 * (3 * u * t * t) + b * (t * t * t));
        }
        c.middle = c.points[12];
    }

    void drawCable (juce::Graphics& g, const Cable& c, bool isSelected, bool hovered) const
    {
        const float thick = (c.stereo ? 4.0f : 2.5f) + (isSelected ? 1.5f : hovered ? 1.0f : 0.0f);
        if (isSelected)
        {
            g.setColour (ink.withAlpha (0.25f));
            g.strokePath (c.path, juce::PathStrokeType (thick + 5.0f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f));   // the shadow of a cable on the panel
        g.strokePath (c.path, juce::PathStrokeType (thick + 1.5f), juce::AffineTransform::translation (0.0f, 2.5f));
        g.setColour (c.colour.withAlpha (c.muted ? 0.35f : 0.95f));
        g.strokePath (c.path, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.28f));   // the shine
        g.strokePath (c.path, juce::PathStrokeType (thick * 0.3f), juce::AffineTransform::translation (0.0f, -thick * 0.25f));
        if (c.label.isNotEmpty() && (hovered || isSelected || c.kind == Cable::Kind::send || c.kind == Cable::Kind::masterSend))
        {
            g.setFont (mono (10.5f, true));
            const auto box = juce::Rectangle<float> (62.0f, 16.0f).withCentre (c.middle);
            g.setColour (cardTop);
            g.fillRoundedRectangle (box, 5.0f);
            g.setColour (c.colour.withAlpha (c.muted ? 0.4f : 1.0f));
            g.drawRoundedRectangle (box, 5.0f, 1.0f);
            g.setColour (c.muted ? inkDim : ink);
            g.drawText (c.label, box.toNearestInt(), juce::Justification::centred);
        }
    }

    void drawModule (juce::Graphics& g, int i) const
    {
        auto& m = modules[(size_t) i];
        const auto r = m.r.toFloat();
        raised (g, r, 8.0f);
        g.setColour (m.colour);
        g.fillRoundedRectangle (r.getX() + 6.0f, r.getY() + 5.0f, 4.0f, (float) titleH - 8.0f, 2.0f);
        g.setColour (ink);
        g.setFont (font (13.0f, m.type != Module::Type::track));
        g.drawFittedText (m.name, m.r.withHeight (titleH).withTrimmedLeft (16).withTrimmedRight (8), juce::Justification::centredLeft, 1);
        g.setColour (groove);
        g.fillRect (r.getX() + 8.0f, r.getY() + (float) titleH - 1.0f, r.getWidth() - 16.0f, 1.0f);
        if (picked.count (m.key) > 0)
        {
            g.setColour (blue.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 2.0f);
        }
        g.setFont (font (11.0f));
        g.setColour (inkDim);
        int y = m.r.getY() + titleH;
        for (auto& row : m.rows)
        {
            const juce::Rectangle<int> line (m.r.getX(), y, m.r.getWidth(), rowH);
            const bool inputRow = m.type == Module::Type::deviceOut;
            const bool outputOnly = m.type == Module::Type::deviceIn || m.type == Module::Type::midiIn;
            if (inputRow)
                g.drawText (row.inLabel, line.withTrimmedLeft (66), juce::Justification::centredLeft);
            else if (outputOnly)
                g.drawText (row.inLabel, line.withTrimmedRight (60), juce::Justification::centredRight);
            else
            {
                if (row.inLabel.isNotEmpty())
                    g.drawText (row.inLabel, line.withTrimmedLeft (24).withWidth (60), juce::Justification::centredLeft);
                if (row.outLabel.isNotEmpty())
                    g.drawText (row.outLabel, line.withTrimmedRight (56).withTrimmedLeft (70), juce::Justification::centredRight);
            }
            y += rowH;
        }
    }

    void drawJack (juce::Graphics& g, int m, int j, bool lit) const
    {
        auto& jack = modules[(size_t) m].jacks[(size_t) j];
        const auto c = modules[(size_t) m].r.getPosition().toFloat() + jack.rel;
        const float r = jackRadius (jack);
        const bool target = dragging && jackAt (dragPoint, true).module == m && jackAt (dragPoint, true).jack == j && canConnect (dragFrom, { m, j });
        g.setColour (juce::Colours::black.withAlpha (0.35f));   // the nut around the socket
        g.fillEllipse (c.x - r - 2.0f, c.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f);
        g.setColour (jack.isOutput ? inkDim : inkDim.darker (0.3f));
        g.drawEllipse (c.x - r - 2.0f, c.y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f, 1.2f);
        g.setColour (lit ? orange : juce::Colour (0xff1c1f26));   // the hole: dark, or lit when a cable is in it
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        if (target)
        {
            g.setColour (green);
            g.drawEllipse (c.x - r - 3.0f, c.y - r - 3.0f, (r + 3.0f) * 2.0f, (r + 3.0f) * 2.0f, 2.0f);
        }
        if (jack.part != Jack::Part::pair)
        {
            g.setColour (inkDim);
            g.setFont (font (9.0f, true));
            g.drawText (jack.part == Jack::Part::left ? "L" : "R", juce::Rectangle<float> (12.0f, 10.0f).withCentre ({ c.x, c.y - r - 7.0f }).toNearestInt(), juce::Justification::centred);
        }
    }

    int cableAt (juce::Point<float> p) const
    {
        int best = -1;
        float bestDistance = 7.0f;
        for (size_t i = 0; i < cables.size(); ++i)
            for (size_t k = 1; k < cables[i].points.size(); ++k)
            {
                juce::Point<float> nearest;
                const float d = juce::Line<float> (cables[i].points[k - 1], cables[i].points[k]).getDistanceFromPoint (p, nearest);
                if (d < bestDistance)
                {
                    bestDistance = d;
                    best = (int) i;
                }
            }
        return best;
    }

    AppState& app;
    std::vector<Module> modules;
    std::vector<Cable> cables;
    int contentW = 0, contentH = 0;
    int hoverCable = -1;
    juce::String selected;
    bool dragging = false;
    JackRef dragFrom;
    juce::String grabbedKey;       // the cable whose end is being moved ("" for a new cable)
    bool stepSuppressed = false;
    int moving = -1;                                  // a module being dragged to a new place
    juce::Point<float> downPoint;                     // where the mouse went down: a module drag or the rectangle starts here
    std::map<juce::String, juce::Point<int>> moveStart;   // the picked modules where they were when the drag began
    std::set<juce::String> picked, bandBase;          // modules picked with the rectangle (by key)
    bool banding = false;
    juce::Rectangle<float> band;
    juce::Point<float> dragPoint;
    bool panning = false;                             // middle button held: the whole canvas follows the mouse
    juce::Point<float> panFrom;
    bool cutting = false, cutMoved = false;           // right button held: cables it passes over are cut on release
    int downCable = -1;
    std::set<juce::String> cutKeys;
    std::vector<juce::Point<float>> cutTrail;
};

// What the viewport scrolls: the canvas, drawn scaled
class RoutingView::Holder : public juce::Component
{
public:
    explicit Holder (Canvas& c) { addAndMakeVisible (c); }
};

RoutingView::RoutingView (AppState& a) : app (a), canvas (std::make_unique<Canvas> (a)), holder (std::make_unique<Holder> (*canvas))
{
    app.project.listeners.add (this);
    canvas->onSize = [this] { holder->setSize ((int) (canvas->getWidth() * zoom), (int) (canvas->getHeight() * zoom)); };
    canvas->onPan = [this] (juce::Point<float> d) { viewport.setViewPosition (viewport.getViewPosition() - d.roundToInt()); };
    canvas->onZoom = [this] (juce::Point<float> anchor, float factor) { zoomAt (anchor, factor); };
    viewport.setViewedComponent (holder.get(), false);
    addAndMakeVisible (viewport);
}

RoutingView::~RoutingView()
{
    app.project.listeners.remove (this);
}

void RoutingView::paint (juce::Graphics& g) { body (g, getLocalBounds()); }

void RoutingView::resized()
{
    viewport.setBounds (getLocalBounds());
    layoutCanvas();
}

void RoutingView::layoutCanvas()
{
    canvas->setTransform (juce::AffineTransform::scale (zoom));
    canvas->fit ((int) std::ceil (viewport.getMaximumVisibleWidth() / zoom), (int) std::ceil (viewport.getMaximumVisibleHeight() / zoom));
    holder->setSize ((int) (canvas->getWidth() * zoom), (int) (canvas->getHeight() * zoom));
}

// Zooms about a point of the canvas, which stays under the mouse
void RoutingView::zoomAt (juce::Point<float> anchor, float factor)
{
    const float z = juce::jlimit (0.4f, 2.5f, zoom * factor);
    if (z == zoom)
        return;
    const auto onScreen = anchor * zoom - viewport.getViewPosition().toFloat();
    zoom = z;
    layoutCanvas();
    viewport.setViewPosition ((anchor * zoom - onScreen).roundToInt());
}

void RoutingView::structureChanged()
{
    canvas->rebuild();
    resized();
}

void RoutingView::mixChanged() { canvas->rebuild(); }
void RoutingView::foldersChanged() { canvas->rebuild(); }
}

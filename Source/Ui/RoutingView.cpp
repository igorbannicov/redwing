#include "RoutingView.h"
#include "Mixer.h"

namespace daw
{
using namespace theme;

namespace
{
constexpr int nodeW = 128, nodeH = 38, gapX = 120, gapY = 10, margin = 14;
constexpr float portR = 5.5f;
}

class RoutingView::Canvas : public juce::Component
{
public:
    explicit Canvas (AppState& a) : app (a)
    {
        setWantsKeyboardFocus (true);
        rebuild();
    }

    // Lays the graph out again from the project
    void rebuild()
    {
        nodes.clear();
        wires.clear();
        auto& project = app.project;

        std::map<juce::String, int> nodeOf;   // track id -> node
        for (auto& t : project.tracks)
        {
            Node n;
            n.type = Node::Type::track;
            n.id = t->id;
            n.key = t->id.toString();
            n.name = t->name;
            n.colour = t->colour;
            nodeOf[t->id.toString()] = (int) nodes.size();
            nodes.push_back (n);
        }

        // device output pairs, plus any pair the project uses that the device does not have right now
        std::vector<int> pairs;
        if (auto* d = app.engine->deviceManager.getCurrentAudioDevice())
        {
            const int active = d->getActiveOutputChannels().countNumberOfSetBits();
            for (int i = 0; i + 1 < active; i += 2)
                pairs.push_back (i);
        }
        auto want = [&] (int ch) { if (std::find (pairs.begin(), pairs.end(), ch) == pairs.end()) pairs.push_back (ch); };
        want (project.masterOut);
        for (auto& t : project.tracks)
            if (t->out.kind == Output::Kind::hardware)
                want (t->out.channel);
        std::sort (pairs.begin(), pairs.end());

        const int masterNode = (int) nodes.size();
        {
            Node n;
            n.type = Node::Type::master;
            n.key = "master";
            n.name = TRANS ("Master");
            n.colour = orange;
            nodes.push_back (n);
        }
        std::map<int, int> hwNode;   // first channel -> node
        for (int ch : pairs)
        {
            Node n;
            n.type = Node::Type::hardware;
            n.channel = ch;
            n.key = "hw" + juce::String (ch);
            n.name = TRANS ("Out ") + juce::String (ch + 1) + "+" + juce::String (ch + 2);
            n.colour = inkDim;
            hwNode[ch] = (int) nodes.size();
            nodes.push_back (n);
        }

        // wires
        for (auto& t : project.tracks)
        {
            const int from = nodeOf[t->id.toString()];
            Wire w;
            w.src = t->id;
            w.from = from;
            w.colour = t->colour;
            if (t->out.kind == Output::Kind::track && nodeOf.count (t->out.track.toString()) > 0)
                w.to = nodeOf[t->out.track.toString()];
            else if (t->out.kind == Output::Kind::hardware)
                w.to = hwNode[t->out.channel];
            else
                w.to = masterNode;
            wires.push_back (w);

            for (auto& s : t->sends)
                if (nodeOf.count (s.dest.toString()) > 0)
                {
                    Wire sw;
                    sw.isSend = true;
                    sw.src = t->id;
                    sw.sendId = s.id;
                    sw.from = from;
                    sw.to = nodeOf[s.dest.toString()];
                    sw.colour = t->colour;
                    sw.muted = s.mute;
                    sw.label = (s.db <= -59.9f ? juce::String ("-inf") : juce::String (s.db, 1)) + TRANS (" dB") + (s.preFader ? TRANS (" pre") : "");
                    wires.push_back (sw);
                }
        }
        {
            Wire w;
            w.src = juce::Uuid::null();
            w.from = masterNode;
            w.to = hwNode[project.masterOut];
            w.colour = orange;
            wires.push_back (w);
        }

        // columns: a box is one column to the right of everything that feeds it
        std::vector<std::vector<int>> feeders (nodes.size());
        for (auto& w : wires)
            feeders[(size_t) w.to].push_back (w.from);
        std::vector<int> level (nodes.size(), -1);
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
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].type == Node::Type::track)
                deepest = juce::jmax (deepest, levelOf ((int) i, 0));
        level[(size_t) masterNode] = deepest + 1;
        for (auto& [ch, i] : hwNode)
            level[(size_t) i] = deepest + 2;

        std::map<int, int> rows;
        int maxCol = 0, maxRow = 0;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const int col = juce::jmax (0, level[i]);
            const int row = rows[col]++;
            nodes[i].r = { margin + col * (nodeW + gapX), margin + row * (nodeH + gapY), nodeW, nodeH };
            if (auto it = layout.find (nodes[i].key); it != layout.end())
                nodes[i].r.setPosition (it->second);
            maxCol = juce::jmax (maxCol, col);
            maxRow = juce::jmax (maxRow, row);
        }
        contentW = contentH = 0;
        for (auto& n : nodes)
        {
            contentW = juce::jmax (contentW, n.r.getRight() + margin);
            contentH = juce::jmax (contentH, n.r.getBottom() + margin);
        }

        for (auto& w : wires)
            buildPath (w);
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

        for (size_t i = 0; i < wires.size(); ++i)
            drawWire (g, wires[i], keyOf (wires[i]) == selected, (int) i == hoverWire || cutKeys.count (keyOf (wires[i])) > 0);

        const int hoverNode = dragging ? targetAt (dragPoint) : -1;
        for (size_t i = 0; i < nodes.size(); ++i)
            drawNode (g, (int) i, dragging && (int) i == hoverNode && canDrop (dragFrom, dragSend, (int) i));

        if (dragging)
        {
            const auto a = portPoint (dragFrom, dragSend ? Port::send : Port::out);
            juce::Path p;
            curve (p, a, dragPoint);
            g.setColour ((dragSend ? green : orange).withAlpha (0.85f));
            g.strokePath (p, juce::PathStrokeType (2.5f));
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
        if (const auto port = portAt (p); port.first < 0)
            newHover = wireAt (p);
        setMouseCursor (portAt (p).first >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (newHover != hoverWire)
        {
            hoverWire = newHover;
            repaint();
        }
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        if (hoverWire >= 0)
        {
            hoverWire = -1;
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
            // right button: drag across wires to cut them on release; a plain click opens the wire's menu
            cutting = true;
            cutMoved = false;
            cutTrail = { e.position };
            cutKeys.clear();
            downWire = wireAt (e.position);
            selected = downWire >= 0 ? keyOf (wires[(size_t) downWire]) : juce::String();
            if (downWire >= 0)
                cutKeys.insert (selected);
            repaint();
            return;
        }
        const auto port = portAt (e.position);
        if (port.first >= 0)
        {
            dragging = true;
            dragFrom = port.first;
            dragSend = port.second == Port::send;
            dragPoint = e.position;
            return;
        }
        for (int i = (int) nodes.size() - 1; i >= 0; --i)
            if (nodes[(size_t) i].r.contains (e.position.toInt()))
            {
                if (e.mods.isShiftDown())
                {
                    if (! picked.erase (nodes[(size_t) i].key))
                        picked.insert (nodes[(size_t) i].key);
                }
                else if (picked.count (nodes[(size_t) i].key) == 0)
                    picked = { nodes[(size_t) i].key };
                moving = i;
                downPoint = e.position;
                moveStart.clear();   // the picked boxes follow the one that is dragged
                for (auto& n : nodes)
                    if (picked.count (n.key) > 0)
                        moveStart[n.key] = n.r.getPosition();
                repaint();
                return;
            }
        const int w = wireAt (e.position);
        selected = w >= 0 ? keyOf (wires[(size_t) w]) : juce::String();
        if (w < 0)   // empty space: a rectangle that picks the boxes it touches (shift adds to the picked ones)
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
            if (const int w = wireAt (e.position); cutMoved && w >= 0)
                cutKeys.insert (keyOf (wires[(size_t) w]));
            cutTrail.push_back (e.position);
            repaint();
            return;
        }
        if (banding)
        {
            band = juce::Rectangle<float> (downPoint, e.position);
            picked = bandBase;
            for (auto& n : nodes)
                if (n.r.toFloat().intersects (band))
                    picked.insert (n.key);
            repaint();
            return;
        }
        if (moving >= 0)
        {
            const auto d = (e.position - downPoint).toInt();
            int right = getWidth(), bottom = getHeight();
            for (auto& n : nodes)
                if (auto it = moveStart.find (n.key); it != moveStart.end())
                {
                    n.r.setPosition (juce::jmax (0, it->second.x + d.x), juce::jmax (0, it->second.y + d.y));
                    layout[n.key] = n.r.getPosition();
                    right = juce::jmax (right, n.r.getRight() + margin);
                    bottom = juce::jmax (bottom, n.r.getBottom() + margin);
                }
            for (auto& w : wires)
                buildPath (w);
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
                    for (size_t k = 0; k < wires.size(); ++k)   // a removal rebuilds the graph: find each wire again
                        if (keyOf (wires[k]) == key)
                        {
                            removeWire ((int) k);
                            break;
                        }
            }
            else if (downWire >= 0 && downWire < (int) wires.size())
                showWireMenu (downWire, e.getScreenPosition());
            repaint();
            return;
        }
        if (banding)
        {
            banding = false;
            repaint();
            return;
        }
        moving = -1;
        if (! dragging)
            return;
        dragging = false;
        const int to = targetAt (e.position);
        const int from = dragFrom;
        const bool send = dragSend;
        if (to >= 0 && canDrop (from, send, to))
            drop (from, send, to);
        else
            repaint();
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected.isNotEmpty())
            for (size_t i = 0; i < wires.size(); ++i)
                if (keyOf (wires[i]) == selected)
                {
                    removeWire ((int) i);
                    return true;
                }
        return false;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int w = wireAt (e.position);
        if (w < 0 || ! wires[(size_t) w].isSend)
        {
            if (onZoom && wheel.deltaY != 0.0f)
                onZoom (e.position, wheel.deltaY > 0 ? 1.1f : 1.0f / 1.1f);
            return;
        }
        if (auto* t = app.project.findTrack (wires[(size_t) w].src))
            for (auto& s : t->sends)
                if (s.id == wires[(size_t) w].sendId)
                {
                    s.db = juce::jlimit (-60.0f, 12.0f, s.db + (wheel.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f));
                    app.project.sendMix();
                    return;
                }
    }

private:
    enum class Port { none, out, send, in };

    struct Node
    {
        enum class Type { track, master, hardware };
        Type type = Type::track;
        juce::Uuid id;
        int channel = 0;
        juce::String name, key;
        juce::Colour colour;
        juce::Rectangle<int> r;
    };

    struct Wire
    {
        bool isSend = false, muted = false;
        juce::Uuid src, sendId;   // src null: the master
        int from = 0, to = 0;     // nodes
        juce::Colour colour;
        juce::String label;
        juce::Path path;
        std::vector<juce::Point<float>> points;   // along the curve, for picking
        juce::Point<float> middle;
    };

    static juce::String keyOf (const Wire& w) { return w.isSend ? "s" + w.sendId.toString() : "o" + w.src.toString(); }

    juce::Point<float> portPoint (int node, Port which) const
    {
        const auto r = nodes[(size_t) node].r.toFloat();
        switch (which)
        {
            case Port::out:  return { r.getRight(), r.getY() + r.getHeight() * 0.33f };
            case Port::send: return { r.getRight(), r.getY() + r.getHeight() * 0.74f };
            default:         return { r.getX(), r.getCentreY() };
        }
    }

    static void curve (juce::Path& p, juce::Point<float> a, juce::Point<float> b)
    {
        const float dx = juce::jmax (40.0f, std::abs (b.x - a.x) * 0.5f);
        p.startNewSubPath (a);
        p.cubicTo (a.x + dx, a.y, b.x - dx, b.y, b.x, b.y);
    }

    void buildPath (Wire& w)
    {
        const auto a = portPoint (w.from, w.isSend ? Port::send : Port::out), b = portPoint (w.to, Port::in);
        w.path.clear();
        curve (w.path, a, b);
        const float dx = juce::jmax (40.0f, std::abs (b.x - a.x) * 0.5f);
        const juce::Point<float> c1 (a.x + dx, a.y), c2 (b.x - dx, b.y);
        w.points.clear();
        for (int i = 0; i <= 24; ++i)
        {
            const float t = (float) i / 24.0f, u = 1.0f - t;
            w.points.push_back (a * (u * u * u) + c1 * (3 * u * u * t) + c2 * (3 * u * t * t) + b * (t * t * t));
        }
        w.middle = w.points[12];
    }

    void drawWire (juce::Graphics& g, const Wire& w, bool isSelected, bool hovered) const
    {
        const float thick = isSelected ? 3.5f : hovered ? 3.0f : 2.0f;
        g.setColour (w.colour.withAlpha (w.muted ? 0.3f : 0.85f));
        if (w.isSend)
        {
            juce::Path dashed;
            const float dashes[] { 7.0f, 5.0f };
            juce::PathStrokeType (thick).createDashedStroke (dashed, w.path, dashes, 2);
            g.fillPath (dashed);
            g.setFont (mono (10.5f, true));
            const auto box = juce::Rectangle<float> (62.0f, 16.0f).withCentre (w.middle);
            g.setColour (cardTop);
            g.fillRoundedRectangle (box, 5.0f);
            g.setColour (w.colour.withAlpha (w.muted ? 0.4f : 1.0f));
            g.drawRoundedRectangle (box, 5.0f, 1.0f);
            g.setColour (w.muted ? inkDim : ink);
            g.drawText (w.label, box.toNearestInt(), juce::Justification::centred);
        }
        else
            g.strokePath (w.path, juce::PathStrokeType (thick));
        if (isSelected)
        {
            g.setColour (ink.withAlpha (0.25f));
            g.strokePath (w.path, juce::PathStrokeType (thick + 4.0f));
        }
    }

    void drawNode (juce::Graphics& g, int i, bool target) const
    {
        auto& n = nodes[(size_t) i];
        const auto r = n.r.toFloat();
        raised (g, r, 8.0f);
        g.setColour (n.colour);
        g.fillRoundedRectangle (r.getX() + 6.0f, r.getY() + 5.0f, 4.0f, r.getHeight() - 10.0f, 2.0f);
        g.setColour (ink);
        g.setFont (font (13.0f, n.type != Node::Type::track));
        g.drawFittedText (n.name, n.r.withTrimmedLeft (16).withTrimmedRight (14), juce::Justification::centredLeft, 1);
        if (picked.count (n.key) > 0)
        {
            g.setColour (blue.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 2.0f);
        }
        if (target)
        {
            g.setColour (green);
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 3.0f);
        }

        auto dot = [&] (juce::Point<float> c, juce::Colour fill, bool hollow)
        {
            g.setColour (hollow ? cardTop : fill);
            g.fillEllipse (c.x - portR, c.y - portR, portR * 2, portR * 2);
            g.setColour (hollow ? fill : ink.withAlpha (0.35f));
            g.drawEllipse (c.x - portR, c.y - portR, portR * 2, portR * 2, 1.6f);
        };
        if (n.type != Node::Type::track)
            dot (portPoint (i, Port::in), inkDim, false);
        else
            dot (portPoint (i, Port::in), inkDim, true);
        if (n.type != Node::Type::hardware)
            dot (portPoint (i, Port::out), n.type == Node::Type::master ? orange : n.colour, false);
        if (n.type == Node::Type::track)
            dot (portPoint (i, Port::send), green, true);
    }

    // The node and port under a point; only output and send dots start a drag
    std::pair<int, Port> portAt (juce::Point<float> p) const
    {
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            if (nodes[i].type == Node::Type::hardware)
                continue;
            if (portPoint ((int) i, Port::out).getDistanceFrom (p) <= portR + 3.0f)
                return { (int) i, Port::out };
            if (nodes[i].type == Node::Type::track && portPoint ((int) i, Port::send).getDistanceFrom (p) <= portR + 3.0f)
                return { (int) i, Port::send };
        }
        return { -1, Port::none };
    }

    int targetAt (juce::Point<float> p) const
    {
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].r.expanded (6, 3).toFloat().contains (p))
                return (int) i;
        return -1;
    }

    int wireAt (juce::Point<float> p) const
    {
        int best = -1;
        float bestDistance = 7.0f;
        for (size_t i = 0; i < wires.size(); ++i)
            for (size_t k = 1; k < wires[i].points.size(); ++k)
            {
                juce::Point<float> nearest;
                const float d = juce::Line<float> (wires[i].points[k - 1], wires[i].points[k]).getDistanceFromPoint (p, nearest);
                if (d < bestDistance)
                {
                    bestDistance = d;
                    best = (int) i;
                }
            }
        return best;
    }

    bool canDrop (int from, bool send, int to) const
    {
        if (from == to)
            return false;
        auto& s = nodes[(size_t) from];
        auto& t = nodes[(size_t) to];
        if (s.type == Node::Type::master)
            return t.type == Node::Type::hardware;
        if (t.type == Node::Type::track)
        {
            if (! app.project.canRoute (s.id, t.id))
                return false;
            if (send)
                if (auto* tr = app.project.findTrack (s.id))
                    return std::none_of (tr->sends.begin(), tr->sends.end(), [&] (auto& x) { return x.dest == t.id; });
            return true;
        }
        return ! send;   // the master and the device outputs take an output, not a send
    }

    void drop (int from, bool send, int to)
    {
        const auto s = nodes[(size_t) from], t = nodes[(size_t) to];   // copies: the change rebuilds the graph
        auto& project = app.project;
        if (s.type == Node::Type::master)
        {
            project.masterOut = t.channel;
            project.sendStructure();
        }
        else if (t.type == Node::Type::track)
            send ? (void) project.addSend (s.id, t.id) : (void) project.routeOutput (s.id, t.id);
        else if (t.type == Node::Type::master)
            project.routeOutput (s.id, juce::Uuid::null());
        else if (auto* tr = project.findTrack (s.id))
        {
            tr->out = {};
            tr->out.kind = Output::Kind::hardware;
            tr->out.channel = t.channel;
            project.sendStructure();
        }
    }

    void removeWire (int i)
    {
        const auto w = wires[(size_t) i];
        selected = {};
        if (w.isSend)
        {
            if (auto* t = app.project.findTrack (w.src))
                std::erase_if (t->sends, [&] (auto& s) { return s.id == w.sendId; });
            app.project.sendStructure();
        }
        else if (! w.src.isNull())
            app.project.routeOutput (w.src, juce::Uuid::null());   // an output cannot be empty: back to the master
    }

    void showWireMenu (int i, juce::Point<int> screen)
    {
        const auto w = wires[(size_t) i];
        juce::PopupMenu menu;
        if (w.isSend)
        {
            menu.addItem (1, TRANS ("Edit send..."));
            menu.addItem (2, TRANS ("Remove send"));
        }
        else
        {
            const bool toMaster = nodes[(size_t) w.to].type == Node::Type::master;
            menu.addItem (2, toMaster ? TRANS ("Plays on the master") : TRANS ("Back to the master"), ! toMaster && ! w.src.isNull());
        }
        menu.showMenuAsync ({}, [safe = SafePointer<Canvas> (this), key = keyOf (w), w, screen] (int result)
        {
            if (safe == nullptr || result == 0)
                return;
            if (result == 1)
                showSendsPanel (safe->app, w.src, { screen.x, screen.y, 1, 1 });
            else
                for (size_t k = 0; k < safe->wires.size(); ++k)
                    if (keyOf (safe->wires[k]) == key)
                    {
                        safe->removeWire ((int) k);
                        break;
                    }
        });
    }

    AppState& app;
    std::vector<Node> nodes;
    std::vector<Wire> wires;
    int contentW = 0, contentH = 0;
    int hoverWire = -1;
    juce::String selected;
    bool dragging = false, dragSend = false;
    int dragFrom = -1;
    int moving = -1;                                  // a box being dragged to a new place
    juce::Point<float> downPoint;                     // where the mouse went down: a box drag or the rectangle starts here
    std::map<juce::String, juce::Point<int>> moveStart;   // the picked boxes where they were when the drag began
    std::set<juce::String> picked, bandBase;          // boxes picked with the rectangle (by key)
    bool banding = false;
    juce::Rectangle<float> band;
    std::map<juce::String, juce::Point<int>> layout;  // places the user gave the boxes (kept while the program runs)
    juce::Point<float> dragPoint;
    bool panning = false;                             // middle button held: the whole canvas follows the mouse
    juce::Point<float> panFrom;
    bool cutting = false, cutMoved = false;           // right button held: wires it passes over are cut on release
    int downWire = -1;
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

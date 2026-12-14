#pragma once

#include "Controls.h"
#include "../../../Shared/Embedded.h"
#include "KitOutlines.h"

namespace Names
{
    inline std::string channelTitle (const std::string& name)
    {
        return cx::upper (splitWords (replaceAll (replaceAll (name, "KDrum", "Kick"), "FTom", "Floor")));
    }

    // Instrument names for lists: "KDrumL" -> "Kick L", "FTom1" -> "Floor Tom 1"
    inline std::string instrumentTitle (const std::string& name)
    {
        return splitWords (replaceAll (replaceAll (name, "KDrum", "Kick"), "FTom", "FloorTom"));
    }

    // "38  D1" (middle C = C3, as in most DAWs)
    inline std::string noteText (int note)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return std::to_string (note) + "  " + names[note % 12] + std::to_string (note / 12 - 2);
    }

    inline int firstNoteOf (const DrumKit& kit, int instrument)
    {
        for (int n = 0; n < 128; ++n)
            if (kit.noteToInstrument[(size_t) n] == instrument)
                return n;
        return -1;
    }

    inline bool endsWith (const std::string& s, const std::string& end)
    {
        return s.size() >= end.size() && s.compare (s.size() - end.size(), end.size(), end) == 0;
    }

    inline bool startsWithNoCase (const std::string& s, const std::string& p) { return cx::startsWith (cx::lower (s), cx::lower (p)); }
}

// One drum or cymbal on the kit picture, with every instrument (articulation) of the kit that belongs to it
struct Piece : PieceKind
{
    Kind kind = other;
    Kind family = other;                     // what it is, also when drawn as a plain plate (kind = other)
    std::string name;                        // e.g. "CrashL", "Hihat"
    std::vector<int> instruments;            // indexes into the kit
    Box area;                                // in kit view coordinates (820 x 600)
    float glow = 0.0f;                       // lit by hits, fades out

    bool isCymbal() const { return kind == hihat || kind == ride || kind == crash || kind == china || kind == splash; }

    static bool isLeft (const std::string& key)  { return Names::endsWith (key, "L") || cx::contains (cx::lower (key), "left"); }
    static bool isRight (const std::string& key) { return Names::endsWith (key, "R") || cx::contains (cx::lower (key), "right") || cx::contains (key, "RXtra"); }

    static std::vector<Piece> fromKit (const DrumKit& kit)
    {
        std::vector<Piece> pieces;
        for (int i = 0; i < (int) kit.instruments.size(); ++i)
        {
            const auto key = DrumKit::pieceOf (kit.instruments[(size_t) i]);
            const auto kind = kindOf (key);
            auto it = std::find_if (pieces.begin(), pieces.end(), [&] (const Piece& p) { return p.name == key; });
            if (it == pieces.end())
            {
                pieces.push_back ({});
                it = pieces.end() - 1;
                it->kind = it->family = kind;
                it->name = key;
            }
            it->instruments.push_back (i);
        }

        // Place them like a right-handed kit seen from the front (view coordinates 820 x 600)
        auto place = [] (Piece& p, float cxp, float cyp, float w, float h) { p.area = { cxp - w / 2, cyp - h / 2, w, h }; };
        std::vector<Piece*> toms, floors, left, right, others;

        // One kick, snare, hi-hat and ride stand on the picture, the one on the usual note; the kit's others are plates
        auto standing = [&] (Kind kind, int note)
        {
            const auto onNote = kit.noteToInstrument[(size_t) note];
            Piece* best = nullptr;
            for (auto& p : pieces)
                if (p.kind == kind && (best == nullptr || std::find (p.instruments.begin(), p.instruments.end(), onNote) != p.instruments.end()))
                    best = &p;
            return best;
        };
        const Piece* onPicture[] = { standing (kick, 36), standing (snare, 38), standing (hihat, 42), standing (ride, 51) };
        for (auto& p : pieces)
            if ((p.kind == kick || p.kind == snare || p.kind == hihat || p.kind == ride)
                && std::find (std::begin (onPicture), std::end (onPicture), &p) == std::end (onPicture))
                others.push_back (&p);
            else switch (p.kind)
            {
                case kick:     place (p, 410, 440, 230, 230); break;
                case snare:    place (p, 245, 432, 150, 110); break;
                case hihat:    place (p, 105, 352, 160, 50); break;
                case ride:     place (p, 655, 268, 210, 46); break;
                case tom:      toms.push_back (&p); break;
                case floorTom: floors.push_back (&p); break;
                case crash: case china: case splash:
                    (isRight (p.name) ? right : isLeft (p.name) ? left : (left.size() <= right.size() ? left : right)).push_back (&p);
                    break;
                case other:    others.push_back (&p); break;
            }

        // An inch size spelled out in the tom's name ("tom 22" -> 22); 0 when the name doesn't say.
        auto nameInch = [] (const Piece* p)
        {
            int best = 0, cur = 0;
            for (char c : p->name)
                if (c >= '0' && c <= '9') cur = cur * 10 + (c - '0');
                else { if (cur >= 6 && cur <= 26) best = cur; cur = 0; }
            return cur >= 6 && cur <= 26 ? cur : best;
        };
        // How big each tom really is: the inch in its name, or — for kits that name their toms generically (tom_1..tom_4) —
        // guessed from the drum's lowest MIDI note in the midimap (lower note = bigger drum; GM 41/43 are the floor toms, so
        // they grade past 16" and move to the floor). That lets DrumGizmo kits size and split into rack/floor like a real kit.
        auto inchOf = [&] (const Piece* p) -> int
        {
            if (const int n = nameInch (p); n > 0) return n;
            int note = 0;
            for (int m = 41; m <= 50; ++m)
                if (const int inst = kit.noteToInstrument[(size_t) m]; inst >= 0
                    && std::find (p->instruments.begin(), p->instruments.end(), inst) != p->instruments.end())
                    { note = m; break; }
            switch (note) { case 41: return 18; case 43: return 17; case 45: return 16;
                            case 47: return 12; case 48: return 11; case 50: return 10; default: return 0; }
        };
        const bool sized = std::any_of (toms.begin(), toms.end(), [&] (const Piece* p) { return inchOf (p) > 0; });

        // A kit that sizes its toms but ships no floor toms: its big toms (18"+) belong on the floor beside the kick like
        // a real kit, the small ones on the rack — so the top row stays clear of the cymbals.
        if (sized && floors.empty())
        {
            std::stable_sort (toms.begin(), toms.end(), [&] (const Piece* a, const Piece* b) { return inchOf (a) > inchOf (b); });
            while (! toms.empty() && floors.size() < 2 && inchOf (toms.front()) >= 16)
            {
                toms.front()->kind = floorTom;
                floors.push_back (toms.front());
                toms.erase (toms.begin());
            }
        }

        // Rack toms across the top; too many for a clean row spill to the plate strip. A sized kit grades each width by
        // its inch and packs the row (big to the left); others keep the plain uniform row.
        const size_t maxToms = 5;
        for (size_t i = maxToms; i < toms.size(); ++i)
            others.push_back (toms[i]);
        toms.resize (std::min (toms.size(), maxToms));
        if (sized)
        {
            std::stable_sort (toms.begin(), toms.end(), [&] (const Piece* a, const Piece* b) { return inchOf (a) > inchOf (b); });
            std::vector<float> w;
            float total = 0.0f;
            for (auto* t : toms) { w.push_back (std::clamp ((float) inchOf (t) * 9.0f, 92.0f, 150.0f)); total += w.back() * 0.9f; }
            float x = 410.0f - total / 2.0f;
            for (size_t i = 0; i < toms.size(); ++i) { place (*toms[i], x + w[i] / 2.0f, 262, w[i], w[i] * 0.74f); x += w[i] * 0.9f; }
        }
        else
        {
            const auto nToms = toms.size();
            const auto tomStep = nToms > 1 ? std::min (150.0f, 680.0f / (float) (nToms - 1)) : 0.0f;
            const auto tomW = nToms > 1 ? std::min (130.0f, tomStep - 12.0f) : 130.0f;
            const auto tomX0 = 410.0f - tomStep * (float) (nToms - 1) / 2.0f;
            for (size_t i = 0; i < nToms; ++i)
                place (*toms[i], tomX0 + tomStep * (float) i, 268, tomW, tomW * 0.77f);
        }

        // Floor toms on the floor to the right of the kick, the biggest outermost; a sized kit grades them.
        if (sized && ! floors.empty())
        {
            float x = 812.0f;   // pack from the right edge inward, largest first
            std::stable_sort (floors.begin(), floors.end(), [&] (const Piece* a, const Piece* b) { return inchOf (a) < inchOf (b); });
            for (size_t k = floors.size(); k-- > 0; )
            {
                const auto fw = std::clamp ((float) inchOf (floors[k]) * 9.5f, 120.0f, 205.0f);
                place (*floors[k], x - fw / 2.0f, 470, fw, fw * 0.92f);
                x -= fw * 0.82f;
            }
        }
        else
            for (size_t i = 0; i < floors.size(); ++i)
                place (*floors[i], 600 + 138.0f * (float) i, 452, 140, 126);

        // Cymbal slots around the top, nearest first; crashes take the best places, then chinas, then splashes
        const float leftSlots[][3]  = { { 215, 168, 200 }, { 92, 236, 160 }, { 300, 92, 140 }, { 90, 120, 130 } };
        const float rightSlots[][3] = { { 545, 125, 200 }, { 712, 196, 170 }, { 455, 60, 140 }, { 735, 96, 140 } };
        auto byKind = [] (Piece* a, Piece* b) { return a->kind != b->kind ? a->kind < b->kind : a->name < b->name; };
        std::sort (left.begin(), left.end(), byKind);
        std::sort (right.begin(), right.end(), byKind);
        for (size_t i = 0; i < left.size(); ++i)
            if (i < 4) place (*left[i], leftSlots[i][0], leftSlots[i][1], leftSlots[i][2], leftSlots[i][2] * 0.22f);
            else       others.push_back (left[i]);
        for (size_t i = 0; i < right.size(); ++i)
            if (i < 4) place (*right[i], rightSlots[i][0], rightSlots[i][1], rightSlots[i][2], rightSlots[i][2] * 0.22f);
            else       others.push_back (right[i]);

        for (size_t i = 0; i < others.size(); ++i)
        {
            others[i]->kind = other;
            const auto step = std::min (95.0f, 760.0f / (float) others.size());
            place (*others[i], 50 + step * (float) i, 62, step - 11.0f, 40);   // top-left, clear of the stands
        }
        return pieces;
    }

    static std::string articulation (const Piece& p, const std::string& instrumentName)
    {
        auto rest = Names::startsWithNoCase (instrumentName, p.name) ? instrumentName.substr (p.name.size()) : instrumentName;
        rest = cx::trim (Names::splitWords (cx::trim (Names::replaceAll (rest, "_", " "))));
        if (p.kind == kick && cx::lower (rest) == "l") return tr ("Left pedal");
        if (p.kind == kick && cx::lower (rest) == "r") return tr ("Right pedal");
        if (rest.empty()) return tr ("Hit");
        rest[0] = (char) std::toupper ((unsigned char) rest[0]);
        return rest;
    }

    std::string title() const
    {
        static const std::pair<Kind, std::vector<const char*>> words[] = {
            { kick, { "KDrum", "Kick", "BD" } }, { floorTom, { "FTom", "FloorTom", "Floor" } }, { tom, { "Tom" } },
            { snare, { "Snare" } }, { hihat, { "HiHat", "Hihat", "HH" } }, { ride, { "Ride" } }, { crash, { "Crash" } },
            { china, { "China" } }, { splash, { "Splash" } } };
        static const char* labels[] = { "Kick", "Snare", "Tom", "Floor Tom", "Hi-Hat", "Ride", "Crash", "China", "Splash", "" };

        const auto titleKind = kind == other ? family : kind;
        for (auto& [k, list] : words)
            if (k == titleKind)
                for (auto* w : list)
                    if (Names::startsWithNoCase (name, w))
                    {
                        auto suffix = cx::trim (Names::splitWords (name.substr (std::strlen (w))));
                        if (titleKind == crash && cx::lower (suffix) == "r xtra")
                            suffix = "R2";
                        return cx::trim (std::string (tr (labels[titleKind])) + (suffix.empty() ? std::string() : " " + suffix));
                    }
        return Names::splitWords (name);
    }
};

// The kit drawn like the real thing: lacquered shells, coated heads, chrome hoops and lugs, bronze cymbals with a
// sheen, soft shadows on the floor; lit by every hit. Click a piece to play it (Shift: softly) and select it.
class KitView : public CControl
{
public:
    static constexpr float viewW = 820.0f, viewH = 600.0f;

    explicit KitView (Editor& e) : CControl (e) {}

    std::function<void (int)> onSelect;

    void setKit (const DrumKit* k)
    {
        // A swap reloads the kit: stay on the same piece
        const auto previous = selected >= 0 && selected < (int) pieces.size() ? pieces[(size_t) selected].name : std::string();
        kit = k;
        pieces = kit != nullptr ? Piece::fromKit (*kit) : std::vector<Piece> {};
        selected = pieces.empty() ? -1 : 0;
        for (size_t i = 0; i < pieces.size(); ++i)
            if (pieces[i].kind == Piece::snare)
                selected = (int) i;
        for (size_t i = 0; i < pieces.size(); ++i)
            if (pieces[i].name == previous)
                selected = (int) i;
        hover = -1;
        SetDirty (false);
    }

    int getSelected() const { return selected; }
    const std::vector<Piece>& getPieces() const { return pieces; }

    // From the core's hit flashes; the editor calls it ~30 times a second (also while another page shows)
    void updateGlow()
    {
        bool moved = false;
        for (auto& p : pieces)
        {
            auto hit = 0.0f;
            for (auto i : p.instruments)
                hit = std::max (hit, ed.core.takeHitFlash (i));
            const auto next = std::max (p.glow * 0.82f, hit > 0.0f ? 0.35f + 0.65f * hit : 0.0f);
            const auto glow = next < 0.02f ? 0.0f : next;
            moved = moved || glow != p.glow;
            p.glow = glow;
        }
        if (moved)
            SetDirty (false);
    }

    void OnMouseDown (float x, float y, const MouseMod& m) override
    {
        const auto i = pieceAt (x, y);
        if (i < 0 || kit == nullptr)
            return;

        selected = i;
        if (onSelect)
            onSelect (i);

        // The plain hit of the piece: the instrument named just like it, a closed hi-hat, the right kick pedal
        const auto& p = pieces[(size_t) i];
        auto main = p.instruments.front();
        for (auto inst : p.instruments)
        {
            const auto& name = kit->instruments[(size_t) inst].name;
            if (name == p.name || (p.kind == Piece::hihat && Names::endsWith (name, "Closed")) || (p.kind == Piece::kick && Names::endsWith (name, "R")))
            {
                main = inst;
                break;
            }
        }
        if (const auto note = Names::firstNoteOf (*kit, main); note >= 0)
            ed.core.playNote (note, m.S ? 0.45f : 0.85f);
        SetDirty (false);
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (const auto i = pieceAt (x, y); i != hover)
        {
            hover = i;
            setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            SetDirty (false);
        }
    }

    void OnMouseOut() override
    {
        hover = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        CControl::OnMouseOut();
    }

    void Draw (Canvas& g) override;

private:
    Box areaOf (const Piece& p) const { return p.area.translated (mRECT.L, mRECT.T); }

    int pieceAt (float x, float y) const
    {
        // Cymbals are drawn over the drums, so they're asked first; cymbals hit-test as their (thin) ellipse, padded
        for (int pass = 0; pass < 2; ++pass)
            for (int i = (int) pieces.size() - 1; i >= 0; --i)
            {
                const auto& p = pieces[(size_t) i];
                if (p.isCymbal() != (pass == 0))
                    continue;
                auto a = areaOf (p);
                if (p.isCymbal())
                    a = { a.x, a.y - 8.0f, a.w, a.h + 16.0f };
                if (p.kind == Piece::kick)
                {
                    if (std::hypot (x - a.cx(), y - a.cy()) <= a.w / 2)
                        return i;
                }
                else if (x >= a.x && x < a.right() && y >= a.y && y < a.bottom())
                    return i;
            }
        return -1;
    }

    void drawDrum (Canvas&, const Piece&, const Box&, bool sel, bool hov) const;
    void drawKick (Canvas&, const Piece&, const Box&, bool sel, bool hov) const;
    void drawCymbal (Canvas&, const Piece&, const Box&, bool sel, bool hov) const;

    // Photorealistic piece images, loaded once from the embedded PNGs (transparent background)
    void loadBitmaps()
    {
        if (bitmapsLoaded)
            return;
        bitmapsLoaded = true;
        auto load = [&] (const char* file)
        {
            const auto* f = Embedded::find (Embedded::ui, file);
            return f != nullptr ? Bitmap::load (f->data, f->size) : Bitmap();
        };
        bmpKick = load ("kit_kick.png");       bmpSnare = load ("kit_snare.png");
        bmpRackTom = load ("kit_racktom.png"); bmpFloorTom = load ("kit_floortom.png");
        bmpHihat = load ("kit_hihat.png");     bmpCrash = load ("kit_crash.png");
        bmpRide = load ("kit_ride.png");       bmpChina = load ("kit_china.png");
        bmpSplash = load ("kit_splash.png");
    }

    const Bitmap& bitmapFor (const Piece& p) const
    {
        switch (p.kind)
        {
            case Piece::kick:     return bmpKick;
            case Piece::snare:    return bmpSnare;
            case Piece::tom:      return bmpRackTom;
            case Piece::floorTom: return bmpFloorTom;
            case Piece::hihat:    return bmpHihat;
            case Piece::crash:    return bmpCrash;
            case Piece::ride:     return bmpRide;
            case Piece::china:    return bmpChina;
            case Piece::splash:   return bmpSplash;
            default:              return bmpCrash;
        }
    }

    // Draw a piece image into dest (preserving its aspect), with the hit glow added over glowArea
    void blit (Canvas& g, const Bitmap& bmp, const Rect& dest, const Rect& glowArea, float glow) const
    {
        if (bmp.W() > 0)
            g.DrawFittedBitmap (bmp, dest);
        if (glow > 0.0f)
        {
            g.PathClear();
            g.PathEllipse (glowArea);
            g.PathFill (Paint::CreateRadialGradient (glowArea.MW(), glowArea.MH(), std::max (0.5f, glowArea.W() * 0.5f),
                            { { Hud::alpha (Hud::accent, 0.5f * glow), 0.0f }, { Hud::alpha (Hud::accent, 0.0f), 1.0f } }));
        }
    }

    // Fit a bitmap's native aspect into a box of the given width, anchored by its bottom edge at bottomY
    static Rect fitByWidth (const Bitmap& bmp, float cx, float bottomY, float width)
    {
        const auto aspect = bmp.H() > 0 ? (float) bmp.W() / (float) bmp.H() : 1.0f;
        const auto h = width / std::max (0.1f, aspect);
        return Rect (cx - width / 2, bottomY - h, cx + width / 2, bottomY);
    }

    // Fit a bitmap's native aspect into a box of the given width, centred on (cx, cy)
    static Rect fitCentred (const Bitmap& bmp, float cx, float cy, float width)
    {
        const auto aspect = bmp.H() > 0 ? (float) bmp.W() / (float) bmp.H() : 1.0f;
        const auto h = width / std::max (0.1f, aspect);
        return Rect (cx - width / 2, cy - h / 2, cx + width / 2, cy + h / 2);
    }

    // Where a standing drum (snare, floor tom, kick) is drawn
    Rect drumRect (const Piece& p) const
    {
        const auto a = areaOf (p);
        const auto floorY = mRECT.T + mRECT.H() * 0.985f;
        if (p.kind == Piece::kick)
            return fitByWidth (bitmapFor (p), a.cx(), floorY, a.w * 1.12f);
        return fitByWidth (bitmapFor (p), a.cx(), p.kind == Piece::floorTom ? floorY : a.bottom(), a.w * 1.2f);
    }

    const DrumKit* kit = nullptr;
    std::vector<Piece> pieces;
    int selected = -1, hover = -1;
    bool bitmapsLoaded = false;
    Bitmap bmpKick, bmpSnare, bmpRackTom, bmpFloorTom, bmpHihat, bmpCrash, bmpRide, bmpChina, bmpSplash;
};

namespace KitDraw
{
    const Color lacquer = Hud::rgb (0xff1b2a4a), coated = Hud::rgb (0xffe6e3dc), chrome = Hud::rgb (0xffc9d3dc),
                 bronze = Hud::rgb (0xff8a6327), black = Hud::rgb (0xff000000);

    inline Paint linear (float x1, float y1, float x2, float y2, std::initializer_list<ColorStop> stops)
    {
        return Paint::CreateLinearGradient (x1, y1, x2, y2, stops);
    }

    // JUCE-style radial gradient: from the centre to a point on the outer circle
    inline Paint radial (float x, float y, float edgeX, float edgeY, const Color& inner, const Color& outer)
    {
        return Paint::CreateRadialGradient (x, y, std::max (0.5f, std::hypot (edgeX - x, edgeY - y)), { { inner, 0.0f }, { outer, 1.0f } });
    }

    // Half of an ellipse, as path points: the front (lower) half from 9 o'clock through 6 to 3, or the back (upper)
    // half from 3 o'clock through 12 to 9
    inline void halfEllipse (Canvas& g, float cxp, float cyp, float rx, float ry, bool front, bool newPath)
    {
        for (int i = 0; i <= 32; ++i)
        {
            const auto t = cx::pi * (float) i / 32.0f;
            const auto x = front ? cxp - rx * std::cos (t) : cxp + rx * std::cos (t);
            const auto y = front ? cyp + ry * std::sin (t) : cyp - ry * std::sin (t);
            if (i == 0 && newPath) g.PathMoveTo (x, y);
            else                   g.PathLineTo (x, y);
        }
    }

    inline StrokeOptions keep()
    {
        StrokeOptions o;
        o.mPreserve = true;
        return o;
    }

    // Chrome edge: a dark rim with a bright line that is lighter on top. makePath builds the path.
    template <typename MakePath>
    void chromeStroke (Canvas& g, MakePath&& makePath, float top, float bottom, float width)
    {
        g.PathClear();
        makePath();
        g.PathStroke (Paint (Hud::alpha (black, 0.55f)), width + 1.5f, keep());
        g.PathStroke (linear (0.0f, top, 0.0f, bottom, { { Hud::brighter (chrome, 0.4f), 0.0f }, { Hud::darker (chrome, 0.6f), 1.0f } }), width);
    }

    // Soft contact shadow on the floor
    inline void floorShadow (Canvas& g, float x, float floorY, float halfWidth)
    {
        g.PathClear();
        g.PathEllipse (Rect (x - halfWidth, floorY - halfWidth * 0.11f, x + halfWidth, floorY + halfWidth * 0.11f));
        g.PathFill (radial (x, floorY, x + halfWidth, floorY, Hud::alpha (black, 0.45f), Hud::alpha (black, 0.0f)));
    }

    // A round chrome rod (a cylinder) between two points: a dark contact shadow, dark edges and a bright specular
    // streak across its width — reads as real polished hardware at any length or angle.
    inline void chromeRod (Canvas& g, float x1, float y1, float x2, float y2, float width)
    {
        const auto dx = x2 - x1, dy = y2 - y1;
        const auto len = std::max (0.5f, std::hypot (dx, dy));
        const auto nx = -dy / len, ny = dx / len;                 // unit perpendicular to the rod
        const auto mx = (x1 + x2) * 0.5f, my = (y1 + y2) * 0.5f, hw = width * 0.5f;
        StrokeOptions round; round.mPreserve = true; round.mCapOption = Cap::Round;
        StrokeOptions roundEnd; roundEnd.mCapOption = Cap::Round;
        g.PathClear();
        g.PathMoveTo (x1, y1);
        g.PathLineTo (x2, y2);
        g.PathStroke (Paint (Hud::alpha (black, 0.4f)), width + 1.8f, round);
        g.PathStroke (linear (mx - nx * hw, my - ny * hw, mx + nx * hw, my + ny * hw,
                      { { Hud::darker (chrome, 0.65f), 0.0f }, { Hud::brighter (chrome, 0.6f), 0.28f },
                        { chrome, 0.5f }, { Hud::darker (chrome, 0.5f), 0.78f }, { Hud::darker (chrome, 0.8f), 1.0f } }),
                      width, roundEnd);
    }

    // A chrome tripod foot: a small hub at hubY and three splayed legs down to the floor
    inline void tripod (Canvas& g, float cx, float hubY, float floorY, float spread, float legW)
    {
        chromeRod (g, cx, hubY, cx - spread, floorY, legW);
        chromeRod (g, cx, hubY, cx + spread, floorY, legW);
        chromeRod (g, cx, hubY, cx, floorY, legW);                // the back leg, nearly straight down
        for (const auto footX : { cx - spread, cx, cx + spread })
        {
            g.PathClear();
            g.PathRect (Rect (footX - 2.4f, floorY - 2.2f, footX + 2.4f, floorY + 1.0f));
            g.PathFill (Paint (Hud::rgb (0xff141b20)));
        }
        g.PathClear();
        g.PathCircle (cx, hubY, legW * 0.95f);
        g.PathFill (radial (cx - legW * 0.3f, hubY - legW * 0.3f, cx + legW, hubY + legW,
                            Hud::brighter (chrome, 0.3f), Hud::darker (chrome, 0.4f)));
    }

    inline Color outlineColour (bool selected, bool hover, float glow)
    {
        const auto c = selected ? Hud::accent : Hud::alpha (Hud::accent, hover ? 0.7f : 0.0f);
        return Hud::mix (c, Hud::brighter (Hud::accent, 0.4f), glow);
    }

    template <typename MakePath>
    void selectionOutline (Canvas& g, MakePath&& makePath, bool sel, bool hov, float glow)
    {
        const auto c = outlineColour (sel, hov, glow);
        if (c.A > 0)
            Hud::neonStroke (g, makePath, c, sel ? 1.6f : 1.1f);
    }

    // A silhouette traced from the drum image (KitOutlines), points normalised to the image rect, mapped onto dest.
    inline void tracedOutline (Canvas& g, const float (*pts)[2], int n, const Rect& dest)
    {
        g.PathMoveTo (dest.L + pts[0][0] * dest.W(), dest.T + pts[0][1] * dest.H());
        for (int i = 1; i < n; ++i)
            g.PathLineTo (dest.L + pts[i][0] * dest.W(), dest.T + pts[i][1] * dest.H());
        g.PathClose();
    }

    // Text with extra letter spacing (kerning as a fraction of the height), centred in r (or from its left edge for
    // a left-aligned font)
    inline void spacedText (Canvas& g, const TextStyle& font, const std::string& s, const Rect& r, float kerning)
    {
        std::vector<std::string> letters;
        for (size_t i = 0; i < s.size();)
        {
            auto end = i + 1;
            while (end < s.size() && ((unsigned char) s[end] & 0xc0) == 0x80)   // UTF-8: a letter may be several bytes
                ++end;
            letters.push_back (s.substr (i, end - i));
            i = end;
        }
        std::vector<float> widths;
        float total = 0.0f;
        const auto gap = font.mSize / fontScale * kerning;
        for (const auto& letter : letters)
        {
            Rect m;
            widths.push_back (letter == " " ? font.mSize * 0.3f : g.MeasureText (font, letter.c_str(), m));   // a lone space measures 0
            total += widths.back() + gap;
        }
        total -= gap;
        auto x = font.mAlign == Align::Near ? r.L : r.MW() - total / 2.0f;
        auto left = font;
        left.mAlign = Align::Near;
        for (size_t i = 0; i < letters.size(); ++i)
        {
            Hud::drawText (g, left, letters[i].c_str(), Rect (x, r.T, x + widths[i] + 2.0f, r.B));
            x += widths[i] + gap;
        }
    }
}

inline void KitView::drawDrum (Canvas& g, const Piece& p, const Box& a, bool sel, bool hov) const
{
    using namespace KitDraw;
    // Photoreal shell image. A rack tom hangs on its arm / the snare sits on its stand (bottom at the box);
    // a floor tom stands on its own legs (bottom at the floor line).
    const auto& bmp = bitmapFor (p);
    const auto dest = drumRect (p);
    const Rect head (dest.L, dest.T, dest.R, dest.T + dest.H() * 0.42f);   // the top head, where a hit lights up
    blit (g, bmp, dest, head, p.glow);
    // Each drum's shell silhouette, traced from its own image (hardware removed) so the selection hugs it exactly.
    const auto* pts = p.kind == Piece::snare ? KitOutlines::snare : p.kind == Piece::floorTom ? KitOutlines::floorTom : KitOutlines::tom;
    const auto n   = p.kind == Piece::snare ? KitOutlines::snareN : p.kind == Piece::floorTom ? KitOutlines::floorTomN : KitOutlines::tomN;
    selectionOutline (g, [&] { tracedOutline (g, pts, n, dest); }, sel, hov, p.glow);
}

inline void KitView::drawKick (Canvas& g, const Piece& p, const Box& a, bool sel, bool hov) const
{
    using namespace KitDraw;
    // Photoreal bass drum from the front, standing on its spurs at the floor line
    const auto& bmp = bitmapFor (p);
    const auto dest = drumRect (p);
    const auto cxp = dest.MW(), cyp = dest.T + dest.W() * 0.5f;             // the front head's centre (roughly square shell)
    const auto r = dest.W() * 0.5f;
    const Rect head (cxp - r * 0.8f, cyp - r * 0.8f, cxp + r * 0.8f, cyp + r * 0.8f);
    blit (g, bmp, dest, head, p.glow);

    // Our name across the front head
    // A restrained white decal reads as ink on the resonant head; hit glow stays in the image lighting.
    spacedText (g, Hud::font (r * 0.22f, true, Hud::alpha (Hud::text, 0.78f)), "DRUMS",
                Rect (cxp - r * 0.7f, cyp - r * 0.18f, cxp + r * 0.7f, cyp + r * 0.1f), 0.18f);

    // Traced from the image: the front rim with its lugs, spurs excluded — a true fit instead of a bare circle.
    selectionOutline (g, [&] { tracedOutline (g, KitOutlines::kick, KitOutlines::kickN, dest); }, sel, hov, p.glow);
}

inline void KitView::drawCymbal (Canvas& g, const Piece& p, const Box& a, bool sel, bool hov) const
{
    using namespace KitDraw;

    // Photoreal cymbal disc, centred on the slot; width tracks the slot, height from the image aspect.
    // The stand (drawn separately in Draw) meets the disc at the slot centre.
    const auto& bmp = bitmapFor (p);
    const auto dest = fitCentred (bmp, a.cx(), a.cy(), a.w * 0.82f);
    if (p.kind == Piece::hihat)
        g.DrawFittedBitmap (bmp, dest.GetTranslated (0.0f, 10.0f));  // show the lower cymbal edge clearly
    blit (g, bmp, dest, dest, p.glow);
    // Hi-hat is a pair: the lower cymbal sits 10 px below, so its selection ellipse reaches down over both, not just the top.
    const auto outline = p.kind == Piece::hihat ? Rect (dest.L, dest.T, dest.R, dest.B + 11.0f) : dest;
    selectionOutline (g, [&] { g.PathEllipse (outline.GetPadded (-1.0f)); }, sel, hov, p.glow);
}

inline void KitView::Draw (Canvas& g)
{
    using namespace KitDraw;
    if (pieces.empty())
    {
        Hud::drawText (g, Hud::font (18.0f, false, Hud::dim), kit == nullptr ? tr ("No kit loaded") : tr ("The kit has no instruments"), mRECT);
        return;
    }
    loadBitmaps();

    const auto floorY = mRECT.T + mRECT.H() * 0.985f;

    // Floor line, the shadows of everything standing on it, then the stands in chrome (behind everything)
    const Rect floorLine (mRECT.L, floorY, mRECT.R, floorY + 1.0f);
    Hud::fillStops (g, [&] { g.PathRect (floorLine); }, floorLine, false, mRECT.L, mRECT.R,
                    { { Hud::alpha (Hud::cyan, 0.0f), 0.0f }, { Hud::alpha (Hud::cyan, 0.5f), 0.5f }, { Hud::alpha (Hud::cyan, 0.0f), 1.0f } });
    for (const auto& p : pieces)
    {
        const auto a = areaOf (p);
        if (p.isCymbal())
            floorShadow (g, a.cx(), floorY, 26.0f);
        else if (p.kind == Piece::kick)
            floorShadow (g, a.cx(), floorY, a.w * 0.6f);
        else if (p.kind == Piece::floorTom || p.kind == Piece::snare)
            floorShadow (g, a.cx(), floorY, a.w * 0.55f);
    }
    // Rack toms: one or two mount on an arm into the kick (the classic look); three or more hang from a drum rack —
    // a chrome bar on two legs — so a many-tom kit reads as a real rack instead of a tangle of arms.
    int tomCount = 0;
    float tomMinX = 1e9f, tomMaxX = -1e9f, tomBottom = 0.0f;
    for (const auto& p : pieces)
        if (p.kind == Piece::tom)
        {
            const auto a = areaOf (p);
            tomMinX = std::min (tomMinX, a.cx()); tomMaxX = std::max (tomMaxX, a.cx());
            tomBottom = std::max (tomBottom, a.bottom()); ++tomCount;
        }
    const bool tomRack = tomCount >= 3;
    if (tomRack)
    {
        const auto barY = tomBottom + 16.0f;
        chromeRod (g, tomMinX - 26.0f, barY, tomMaxX + 26.0f, barY, 6.0f);        // the rack bar
        for (auto ex : { tomMinX - 12.0f, tomMaxX + 12.0f })                      // a splayed leg to the floor at each end
            chromeRod (g, ex, barY, ex + (ex < mRECT.MW() ? -34.0f : 34.0f), floorY, 4.2f);
    }

    // Cymbal stands as on a real kit seen from the front. Neighbouring cymbals share a stand: the pole under one of them,
    // a boom arm to the other. The pole goes where its base hides behind a standing drum (it then shows only above that
    // drum, no feet poking out between legs), else where its tripod is clear of the other feet; a cymbal with no such
    // place clamps onto the nearest stand (as an extra arm on the hi-hat stand, say).
    std::vector<std::pair<Rect, bool>> drums;            // standing drums as drawn; true = the round kick
    for (const auto& p : pieces)
        if (p.kind == Piece::kick || p.kind == Piece::snare || p.kind == Piece::floorTom)
            drums.push_back ({ drumRect (p), p.kind == Piece::kick });
    auto hiddenAt = [&] (float x)                         // where a pole at x goes behind a drum; floorY if it doesn't
    {
        auto y = floorY;
        for (const auto& [r, round] : drums)
        {
            const auto margin = r.W() * (round ? 0.22f : 0.12f);
            if (x < r.L + margin || x > r.R - margin)
                continue;
            const auto rad = r.W() * 0.47f, dx = x - r.MW();
            const auto top = round ? r.T + r.W() * 0.5f - std::sqrt (std::max (0.0f, rad * rad - dx * dx)) : r.T + r.H() * 0.3f;
            y = std::min (y, top + 10.0f);
        }
        return y;
    };
    std::vector<std::pair<float, float>> feet;            // floor spans taken by drums and tripods
    for (const auto& d : drums)
        feet.push_back ({ d.first.L, d.first.R });
    std::vector<std::pair<float, float>> poles;           // stands a cymbal can clamp onto: x and the pole's top
    for (const auto& p : pieces)
        if (p.kind == Piece::hihat)
        {
            const auto a = areaOf (p);
            feet.push_back ({ a.cx() - 44.0f, a.cx() + 20.0f });   // tripod and pedal
            poles.push_back ({ a.cx(), a.cy() });
        }
    auto clearAt = [&] (float x)
    {
        return std::none_of (feet.begin(), feet.end(), [x] (const auto& f) { return x + 20.0f > f.first && x - 20.0f < f.second; });
    };

    // Pair the nearest cymbals first; one that has no near neighbour stands alone
    std::vector<const Piece*> cymbals;
    for (const auto& p : pieces)
        if (p.isCymbal() && p.kind != Piece::hihat)
            cymbals.push_back (&p);
    std::vector<std::vector<const Piece*>> groups;
    std::vector<bool> paired (cymbals.size());
    for (;;)
    {
        size_t bi = 0, bj = 0;
        auto best = 140.0f;
        for (size_t i = 0; i < cymbals.size(); ++i)
            for (size_t j = i + 1; j < cymbals.size(); ++j)
                if (const auto d = std::abs (areaOf (*cymbals[i]).cx() - areaOf (*cymbals[j]).cx()); ! paired[i] && ! paired[j] && d < best)
                    { best = d; bi = i; bj = j; }
        if (best >= 140.0f)
            break;
        paired[bi] = paired[bj] = true;
        groups.push_back ({ cymbals[bi], cymbals[bj] });
    }
    for (size_t i = 0; i < cymbals.size(); ++i)
        if (! paired[i])
            groups.push_back ({ cymbals[i] });

    for (const auto& group : groups)
    {
        // The pole under the cymbal whose base hides behind a drum, else stands clear; the higher one on a tie
        const Piece* under = nullptr;
        int score = 3;
        for (const auto* c : group)
        {
            const auto x = areaOf (*c).cx();
            const auto s = hiddenAt (x) < floorY ? 0 : clearAt (x) ? 1 : 2;
            if (s < score || (s == score && areaOf (*c).cy() < areaOf (*under).cy()))
            {
                score = s;
                under = c;
            }
        }
        if (score == 2 && ! poles.empty())
        {
            for (const auto* c : group)
            {
                const auto a = areaOf (*c);
                const auto pole = *std::min_element (poles.begin(), poles.end(), [&] (const auto& p, const auto& q)
                                                     { return std::abs (p.first - a.cx()) < std::abs (q.first - a.cx()); });
                chromeRod (g, pole.first, std::max (pole.second, a.cy()) + 40.0f, a.cx(), a.cy(), 2.8f);
            }
            continue;
        }
        const auto u = areaOf (*under);
        const auto bottom = score == 0 ? hiddenAt (u.cx()) : floorY - 30.0f;
        chromeRod (g, u.cx(), u.cy(), u.cx(), bottom, 4.2f);
        if (score != 0)
        {
            tripod (g, u.cx(), bottom, floorY, 18.0f, 2.6f);
            feet.push_back ({ u.cx() - 22.0f, u.cx() + 22.0f });
        }
        poles.push_back ({ u.cx(), u.cy() });
        for (const auto* c : group)
            if (c != under)
            {
                const auto a = areaOf (*c);
                chromeRod (g, u.cx(), std::max (u.cy() + 6.0f, a.cy() + 30.0f), a.cx(), a.cy(), 2.8f);
            }
    }

    for (const auto& p : pieces)
    {
        const auto a = areaOf (p);
        if (p.kind == Piece::hihat)
        {
            const auto hubY = floorY - 30.0f;
            chromeRod (g, a.cx(), a.cy(), a.cx(), hubY, 4.2f);
            chromeRod (g, a.cx(), hubY + 8.0f, a.cx() - 25.0f, floorY - 8.0f, 2.4f);   // pedal linkage
            const Rect pedal (a.cx() - 42.0f, floorY - 10.0f, a.cx() - 5.0f, floorY - 3.0f);
            Hud::fillChamfered (g, pedal, 2.0f, Hud::darker (chrome, 0.35f));
            Hud::strokeChamfered (g, pedal, 2.0f, Hud::brighter (chrome, 0.15f));
            tripod (g, a.cx(), hubY, floorY, 18.0f, 2.6f);
        }
        else if (p.kind == Piece::tom)
        {
            if (tomRack)                     // a short post up from the rack bar
                chromeRod (g, a.cx(), a.bottom() - 4.0f, a.cx(), tomBottom + 16.0f, 4.0f);
            else                             // rack arm down into the kick
                chromeRod (g, a.cx(), a.bottom(), mRECT.MW() + (a.cx() - mRECT.MW()) * 0.3f, mRECT.T + mRECT.H() * 0.58f, 5.0f);
        }
        else if (p.kind == Piece::snare)   // snare stand (its basket); the floor tom brings its own legs in the image
        {
            const auto hubY = floorY - 30.0f;
            chromeRod (g, a.cx(), a.bottom() - 4.0f, a.cx(), hubY, 3.8f);
            for (const auto side : { -1.0f, 1.0f })
                chromeRod (g, a.cx() + side * a.w * 0.28f, a.bottom() - 5.0f,
                           a.cx() + side * a.w * 0.14f, a.bottom() + 10.0f, 2.6f);   // basket arms under the shell
            tripod (g, a.cx(), hubY, floorY, a.w * 0.32f, 2.6f);
        }
    }

    // Drums from the back, then the kick, then cymbals on top
    auto drawKind = [&] (std::initializer_list<Piece::Kind> kinds)
    {
        for (int i = 0; i < (int) pieces.size(); ++i)
        {
            const auto& p = pieces[(size_t) i];
            if (std::find (kinds.begin(), kinds.end(), p.kind) == kinds.end())
                continue;
            const auto a = areaOf (p);
            const auto sel = i == selected, hov = i == hover;
            switch (p.kind)
            {
                case Piece::kick:   drawKick (g, p, a, sel, hov); break;
                case Piece::tom: case Piece::floorTom: case Piece::snare: drawDrum (g, p, a, sel, hov); break;
                case Piece::other:
                    Hud::fillChamfered (g, a.r(), 6.0f, Hud::mix (Hud::panel, Hud::accent, 0.4f * p.glow));
                    Hud::strokeChamfered (g, a.r(), 6.0f, Hud::alpha (Hud::cyan, 0.4f));
                    selectionOutline (g, [&] { Hud::chamfered (g, a.r(), 6.0f); }, sel, hov, p.glow);
                    break;
                default:            drawCymbal (g, p, a, sel, hov); break;
            }

        }
    };
    drawKind ({ Piece::tom });
    drawKind ({ Piece::floorTom, Piece::snare });
    drawKind ({ Piece::kick });
    drawKind ({ Piece::other });
    drawKind ({ Piece::hihat, Piece::ride, Piece::crash, Piece::china, Piece::splash });

    // Draw every label after every image so an overlapping cymbal can't paint over a kit name.
    std::vector<Rect> badges;                            // placed so far: a badge that would overlap one moves aside
    for (int i = 0; i < (int) pieces.size(); ++i)
    {
        const auto& p = pieces[(size_t) i];
        const auto a = areaOf (p);
        const auto sel = i == selected;
        auto labelY = p.kind == Piece::other ? a.cy() - 7.0f : a.bottom() + 2.0f;
        if (p.kind == Piece::floorTom)
        {
            const auto& bmp = bitmapFor (p);
            const auto floorY = mRECT.T + mRECT.H() * 0.985f;
            const auto imageH = bmp.W() > 0 ? a.w * 1.2f * (float) bmp.H() / (float) bmp.W() : a.h;
            labelY = floorY - imageH - 18.0f;  // keep the badge clear of the shell and its legs
        }
        else if (p.isCymbal())
        {
            const auto& bmp = bitmapFor (p);
            const auto imageH = bmp.W() > 0 ? a.w * 0.82f * (float) bmp.H() / (float) bmp.W() : a.h;
            labelY = a.cy() + imageH * 0.5f + (p.kind == Piece::hihat ? 8.0f : 2.0f);
        }

        auto label = cx::upper (p.title());
        const auto plate = p.kind == Piece::other;
        if (plate && p.family == Piece::snare && label.find (' ') != std::string::npos)
            label = label.substr (label.find (' ') + 1);
        const auto labelFont = Hud::font (plate ? 10.5f : 11.5f, sel, sel ? Hud::accentText : Hud::alpha (Hud::text, 0.96f));
        if (plate)                                        // the plate is its own frame
            Hud::drawText (g, labelFont, label.c_str(), Rect (a.x, labelY, a.right(), labelY + 14.0f));
        else if (p.kind != Piece::kick)
        {
            Rect measured;
            const auto textW = g.MeasureText (labelFont, label.c_str(), measured);
            const auto halfW = textW * 0.5f + 7.0f;
            Rect badge (a.cx() - halfW, labelY, a.cx() + halfW, labelY + 16.0f);
            for (const auto& other : badges)
                if (badge.GetPadded (2.0f).Intersects (other))
                    badge = badge.GetTranslated (badge.MW() < other.MW() ? other.L - 3.0f - badge.R : other.R + 3.0f - badge.L, 0.0f);
            badges.push_back (badge);
            Hud::fillChamfered (g, badge, 4.0f, Hud::alpha (Hud::background, 0.72f));
            Hud::strokeChamfered (g, badge, 4.0f, sel ? Hud::alpha (Hud::accent, 0.72f) : Hud::alpha (Hud::cyan, 0.24f));
            Hud::drawText (g, labelFont, label.c_str(), badge);
        }
    }
}

// The selected piece: its articulations as buttons (click plays, Shift softly) with their MIDI notes
class PiecePanel : public CControl
{
public:
    explicit PiecePanel (Editor& e) : CControl (e) {}

    void show (const DrumKit* kit, const Piece* piece)
    {
        buttons.clear();
        title = piece != nullptr ? cx::upper (piece->title()) : std::string();
        slot = piece != nullptr ? piece->name : std::string();
        family = piece != nullptr ? PieceKind::familyOf (piece->family) : -1;
        if (kit != nullptr && piece != nullptr)
            for (auto inst : piece->instruments)
            {
                const auto& instrument = kit->instruments[(size_t) inst];
                buttons.push_back ({ Piece::articulation (*piece, instrument.name), Names::firstNoteOf (*kit, inst),
                                     instrument.name + ", " + std::to_string (instrument.hits.size()) + tr (" hits") });
            }
        hover = pressed = -1;
        scroll = 0.0f;
        SetDirty (false);
    }

    void Draw (Canvas& g) override
    {
        Hud::drawText (g, Hud::font (24.0f, true, Hud::text, Align::Near), title.c_str(), Rect (mRECT.L, mRECT.T, mRECT.R, mRECT.T + 34.0f));
        if (! slot.empty())
        {
            const auto r = soundRect();
            Hud::drawPlate (g, r.GetPadded (-0.5f), hoverSound, false);
            Hud::drawText (g, Hud::font (14.0f, false, Hud::text, Align::Near), soundLabel().c_str(), r.GetPadded (-6.0f, 0.0f, -20.0f, 0.0f));
            g.FillTriangle (Hud::accent, r.R - 16.0f, r.MH() - 2.0f, r.R - 8.0f, r.MH() - 2.0f, r.R - 12.0f, r.MH() + 3.0f);
        }
        const Rect listArea (mRECT.L, mRECT.T + 78.0f, mRECT.R - 8.0f, mRECT.B - 20.0f);
        g.PathClipRegion (listArea);
        for (int i = 0; i < (int) buttons.size(); ++i)
        {
            const auto& b = buttons[(size_t) i];
            const auto r = buttonRect (i);
            if (r.B <= listArea.T || r.T >= listArea.B)
                continue;
            const auto enabled = b.note >= 0;
            Hud::drawPlate (g, r.GetPadded (-0.5f), i == hover && enabled, i == pressed);
            Hud::drawText (g, Hud::font (15.0f, false, Hud::mulAlpha (Hud::text, enabled ? 1.0f : 0.55f)), b.label.c_str(), r);
            // MIDI note next to each button
            Hud::drawText (g, Hud::font (13.0f, false, enabled ? Hud::cyan : Hud::dim, Align::Near),
                           enabled ? Names::noteText (b.note).c_str() : tr ("no note"), Rect (r.R + 10.0f, r.T, r.R + 100.0f, r.B));
        }
        g.PathClipRegion();
        if (maxScroll() > 0.0f)
        {
            const auto thumbH = listArea.H() * listArea.H() / (40.0f * (float) buttons.size());
            const auto y = listArea.T + (listArea.H() - thumbH) * scroll / maxScroll();
            g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (mRECT.R - 6.0f, listArea.T, mRECT.R - 3.0f, listArea.B));
            g.FillRect (Hud::alpha (Hud::cyan, 0.55f), Rect (mRECT.R - 6.0f, y, mRECT.R - 3.0f, y + thumbH));
        }
        Hud::drawText (g, Hud::font (12.0f, false, Hud::dim, Align::Near), tr ("Click to play, Shift+click softly"), Rect (mRECT.L, mRECT.B - 16.0f, mRECT.R, mRECT.B));
    }

    void OnMouseDown (float x, float y, const MouseMod& m) override
    {
        if (! slot.empty() && soundRect().Contains (x, y))
        {
            openSoundMenu();
            return;
        }
        const auto i = buttonAt (x, y);
        if (i < 0 || buttons[(size_t) i].note < 0)
            return;
        pressed = i;
        ed.core.playNote (buttons[(size_t) i].note, m.S ? 0.45f : 0.85f);
        SetDirty (false);
    }

    void OnMouseUp (float, float, const MouseMod&) override { pressed = -1; SetDirty (false); }

    void OnMouseWheel (float, float, const MouseMod&, float d) override
    {
        const auto next = cx::clamp (0.0f, maxScroll(), scroll - d * 40.0f);
        if (next != scroll)
        {
            scroll = next;
            SetDirty (false);
        }
    }

    void chooseSound (int tag)
    {
        auto swaps = ed.core.getSwaps();
        swaps.erase (std::remove_if (swaps.begin(), swaps.end(), [this] (const KitSwap& s) { return s.slot == slot; }), swaps.end());
        if (tag >= 0 && tag < (int) sounds.size())
            swaps.push_back ({ slot, sounds[(size_t) tag].file, sounds[(size_t) tag].piece });
        if (swaps != ed.core.getSwaps())
            ed.core.setSwaps (std::move (swaps));
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (const auto s = ! slot.empty() && soundRect().Contains (x, y); s != hoverSound)
        {
            hoverSound = s;
            setTip (s ? tr ("Swap this drum for another one: the kit's others and those of your other kits") : std::string());
            SetDirty (false);
        }
        if (const auto i = buttonAt (x, y); i != hover)
        {
            hover = i;
            setTip (i >= 0 ? buttons[(size_t) i].tip : std::string());
            SetDirty (false);
        }
    }

    void OnMouseOut() override { hover = -1; hoverSound = false; CControl::OnMouseOut(); }

private:
    struct Button { std::string label; int note; std::string tip; };
    struct Sound { fs::path file; std::string piece, label; };

    Rect soundRect() const { return Rect (mRECT.L, mRECT.T + 40.0f, mRECT.R, mRECT.T + 72.0f); }

    std::string soundLabel() const
    {
        for (const auto& s : ed.core.getSwaps())
            if (s.slot == slot)
                return DrumsCore::kitTitle (s.kit) + ": " + s.piece;
        return tr ("As in the kit");
    }

    // Every piece of this family in the installed kits, the same recordings once: the fullest files first, so a
    // library's whole kit names a drum rather than a part of it
    void openSoundMenu()
    {
        std::vector<std::pair<fs::path, std::vector<DrumKit::PieceInfo>>> kits;
        for (const auto& f : DrumsCore::findKits())
            kits.push_back ({ f, DrumKit::listPieces (f) });
        std::stable_sort (kits.begin(), kits.end(), [] (const auto& a, const auto& b) { return a.second.size() > b.second.size(); });

        sounds.clear();
        std::set<std::string> seen;
        for (const auto& [file, pieces] : kits)
        {
            std::vector<const DrumKit::PieceInfo*> mine;
            for (const auto& p : pieces)
                if (PieceKind::familyOf (PieceKind::kindOf (p.key)) == family && seen.insert (p.id).second)
                    mine.push_back (&p);
            for (const auto* p : mine)
                sounds.push_back ({ file, p->key, DrumsCore::kitTitle (file) + (mine.size() > 1 ? ": " + p->key : std::string()) });
        }

        const auto swaps = ed.core.getSwaps();
        const auto current = std::find_if (swaps.begin(), swaps.end(), [this] (const KitSwap& s) { return s.slot == slot; });
        std::vector<MenuItem> menu;
        menu.push_back ({ tr ("As in the kit"), -1, current == swaps.end() });
        menu.push_back ({ {}, 0, false, true, true });
        for (size_t i = 0; i < sounds.size(); ++i)
        {
            const auto on = current != swaps.end() && current->kit == sounds[i].file && current->piece == sounds[i].piece;
            menu.push_back ({ sounds[i].label, (int) i, on });
        }
        showMenu (menu, soundRect(), [this] (int tag) { chooseSound (tag); });
    }

    float maxScroll() const
    {
        const auto listBottom = mRECT.H() - 20.0f;
        const auto contentBottom = 40.0f * (float) buttons.size() + 76.0f;
        return std::max (0.0f, contentBottom - listBottom);
    }

    Rect buttonRect (int i) const
    {
        const auto y = mRECT.T + 82.0f + 40.0f * (float) i - scroll;
        return Rect (mRECT.L, y, mRECT.L + 200.0f, y + 34.0f);
    }

    int buttonAt (float x, float y) const
    {
        if (y < mRECT.T + 78.0f || y >= mRECT.B - 20.0f)
            return -1;
        for (int i = 0; i < (int) buttons.size(); ++i)
            if (buttonRect (i).Contains (x, y))
                return i;
        return -1;
    }

    std::string title, slot;
    int family = -1;
    std::vector<Button> buttons;
    std::vector<Sound> sounds;
    bool hoverSound = false;
    int hover = -1, pressed = -1;
    float scroll = 0.0f;
};

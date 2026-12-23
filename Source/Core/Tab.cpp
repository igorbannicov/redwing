#include "Tab.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace daw::tab
{
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Guitar, standard (E A D G B E)", { 40, 45, 50, 55, 59, 64 } },
        { "Guitar, drop D", { 38, 45, 50, 55, 59, 64 } },
        { "Guitar, half a step down", { 39, 44, 49, 54, 58, 63 } },
        { "Guitar, D standard", { 38, 43, 48, 53, 57, 62 } },
        { "Guitar, open G (D G D G B D)", { 38, 43, 50, 55, 59, 62 } },
        { "Guitar, DADGAD", { 38, 45, 50, 55, 57, 62 } },
        { "Guitar, 7 strings", { 35, 40, 45, 50, 55, 59, 64 } },
        { "Bass, 4 strings (E A D G)", { 28, 33, 38, 43 } },
        { "Bass, 5 strings (B E A D G)", { 23, 28, 33, 38, 43 } },
        { "Ukulele (G C E A)", { 67, 60, 64, 69 } },
    };
    return list;
}

std::vector<int> tuningOf (const Track& t)
{
    return t.tuning.empty() ? presets().front().pitches : t.tuning;
}

namespace
{
struct Option { int string, fret; };   // string: index from the lowest, 0-based

struct Choice   // one way to play an event: an option for each head (string -1: the note cannot be played)
{
    std::vector<Option> heads;
    double cost = 0.0;   // within the event
    double centre = 0.0; // the middle of the frets pressed (0 when only open strings)
};

struct State
{
    Choice choice;
    double total = 0.0;
    double centre = 0.0;   // where the hand is: the choice's, or the last one's when this one is all open
    int back = -1;
};

double intrinsic (const std::vector<Option>& heads)
{
    int lo = 1000, hi = -1;
    double sum = 0.0;
    int pressed = 0;
    double c = 0.0;
    for (auto& o : heads)
    {
        if (o.string < 0)
            continue;
        c += 0.15 * o.fret;
        if (o.fret > 0)
        {
            lo = std::min (lo, o.fret);
            hi = std::max (hi, o.fret);
            sum += o.fret;
            ++pressed;
        }
    }
    if (pressed > 1)
    {
        const int span = hi - lo;
        c += span > 3 ? 1.5 * 3 + 6.0 * (span - 3) : 1.5 * span;
    }
    return c;
}

double centreOf (const std::vector<Option>& heads)
{
    double sum = 0.0;
    int n = 0;
    for (auto& o : heads)
        if (o.string >= 0 && o.fret > 0)
        {
            sum += o.fret;
            ++n;
        }
    return n > 0 ? sum / n : 0.0;
}

// All the ways (the best few) to play the notes of one event, `fixed` being the heads whose option is already decided
std::vector<Choice> choices (const std::vector<std::vector<Option>>& options, const std::vector<std::pair<bool, Option>>& fixed)
{
    const size_t n = options.size();
    std::vector<Choice> partial (1);
    partial[0].heads.assign (n, { -1, 0 });
    // heads with the fewest options first, so that the combinations stay few
    std::vector<size_t> order (n);
    for (size_t i = 0; i < n; ++i)
        order[i] = i;
    std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return options[a].size() < options[b].size(); });
    for (size_t k : order)
    {
        std::vector<Choice> next;
        std::vector<Option> mine;
        if (fixed[k].first)
            mine.push_back (fixed[k].second);
        else
            mine = options[k];
        for (auto& p : partial)
        {
            bool any = false;
            for (auto& o : mine)
            {
                bool taken = false;
                for (auto& h : p.heads)
                    taken = taken || h.string == o.string;
                if (taken)
                    continue;
                auto c = p;
                c.heads[k] = o;
                c.cost = intrinsic (c.heads);
                next.push_back (std::move (c));
                any = true;
            }
            if (! any)
                next.push_back (p);   // this note cannot be played in this arrangement (no string left)
        }
        std::sort (next.begin(), next.end(), [] (auto& a, auto& b) { return a.cost < b.cost; });
        if (next.size() > 60)
            next.resize (60);
        partial = std::move (next);
    }
    for (auto& c : partial)
    {
        c.cost = intrinsic (c.heads);
        for (auto& h : c.heads)
            if (h.string < 0)
                c.cost += 50.0;
        c.centre = centreOf (c.heads);
    }
    std::sort (partial.begin(), partial.end(), [] (auto& a, auto& b) { return a.cost < b.cost; });
    if (partial.size() > 30)
        partial.resize (30);
    return partial;
}
}

void finger (notation::Score& score, const std::vector<int>& tuning)
{
    struct Ref { size_t bar, index; };
    std::vector<Ref> events;
    for (size_t b = 0; b < score.bars.size(); ++b)
        for (size_t i = 0; i < score.bars[b].staff[0].size(); ++i)
            if (! score.bars[b].staff[0][i].rest)
                events.push_back ({ b, i });
    if (events.empty() || tuning.empty())
        return;
    auto eventAt = [&] (size_t k) -> notation::Event& { return score.bars[events[k].bar].staff[0][events[k].index]; };

    // what each head may be: every string that reaches its pitch, or the fingering it came with
    std::vector<std::vector<std::vector<Option>>> options (events.size());
    for (size_t k = 0; k < events.size(); ++k)
        for (auto& h : eventAt (k).heads)
        {
            std::vector<Option> list;
            if (h.string > 0 && h.string <= (int) tuning.size() && tuning[(size_t) h.string - 1] + h.fret == h.midi)
                list.push_back ({ h.string - 1, h.fret });
            else
                for (size_t s = 0; s < tuning.size(); ++s)
                    if (const int f = h.midi - tuning[s]; f >= 0 && f <= maxFret)
                        list.push_back ({ (int) s, f });
            options[k].push_back (std::move (list));
        }

    std::vector<std::vector<State>> dp (events.size());
    for (size_t k = 0; k < events.size(); ++k)
    {
        const auto& heads = eventAt (k).heads;
        std::map<std::vector<int>, std::vector<Choice>> cache;   // by the heads fixed by ties
        auto choicesFor = [&] (const std::vector<std::pair<bool, Option>>& fixed) -> const std::vector<Choice>&
        {
            std::vector<int> key;
            for (auto& f : fixed)
                key.push_back (f.first ? f.second.string * 100 + f.second.fret : -1);
            auto it = cache.find (key);
            if (it == cache.end())
                it = cache.emplace (key, choices (options[k], fixed)).first;
            return it->second;
        };
        auto add = [&] (State s)
        {
            for (auto& o : dp[k])
                if (o.choice.heads.size() == s.choice.heads.size() && std::equal (o.choice.heads.begin(), o.choice.heads.end(), s.choice.heads.begin(), [] (auto& a, auto& b) { return a.string == b.string && a.fret == b.fret; }))
                {
                    if (s.total < o.total)
                        o = std::move (s);
                    return;
                }
            dp[k].push_back (std::move (s));
        };
        if (k == 0)
            for (auto& c : choicesFor (std::vector<std::pair<bool, Option>> (heads.size(), { false, { 0, 0 } })))
                add ({ c, c.cost, c.centre, -1 });
        else
        {
            const auto& prevHeads = eventAt (k - 1).heads;
            for (size_t p = 0; p < dp[k - 1].size(); ++p)
            {
                const auto& prev = dp[k - 1][p];
                std::vector<std::pair<bool, Option>> fixed (heads.size(), { false, { 0, 0 } });
                for (size_t h = 0; h < heads.size(); ++h)   // a tied note is the same string and fret
                    for (size_t q = 0; q < prevHeads.size(); ++q)
                        if (prevHeads[q].tie && prevHeads[q].midi == heads[h].midi && prev.choice.heads[q].string >= 0)
                            fixed[h] = { true, prev.choice.heads[q] };
                for (auto& c : choicesFor (fixed))
                {
                    const double centre = c.centre > 0.0 ? c.centre : prev.centre;
                    const double move = prev.centre > 0.0 && c.centre > 0.0 ? std::abs (c.centre - prev.centre) : 0.0;
                    add ({ c, prev.total + c.cost + std::min (0.8 * move, 3.0) + (move > 5.0 ? 1.0 : 0.0), centre, (int) p });
                }
            }
        }
        std::sort (dp[k].begin(), dp[k].end(), [] (auto& a, auto& b) { return a.total < b.total; });
        if (dp[k].size() > 60)
            dp[k].resize (60);
        if (dp[k].empty())   // nothing fits: leave the notes without a string
            dp[k].push_back ({ Choice { std::vector<Option> (heads.size(), { -1, 0 }), 0.0, 0.0 }, dp[k > 0 ? k - 1 : 0].empty() ? 0.0 : dp[k - 1][0].total, 0.0, k > 0 ? 0 : -1 });
    }

    int at = 0;   // the best way out
    for (size_t i = 1; i < dp.back().size(); ++i)
        if (dp.back()[i].total < dp.back()[(size_t) at].total)
            at = (int) i;
    for (size_t k = events.size(); k-- > 0;)
    {
        const auto& s = dp[k][(size_t) at];
        auto& heads = eventAt (k).heads;
        for (size_t h = 0; h < heads.size(); ++h)
        {
            heads[h].string = s.choice.heads[h].string >= 0 ? s.choice.heads[h].string + 1 : 0;
            heads[h].fret = s.choice.heads[h].string >= 0 ? s.choice.heads[h].fret : 0;
        }
        at = s.back;
    }
}
}

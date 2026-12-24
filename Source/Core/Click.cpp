#include "Click.h"

namespace daw
{
std::shared_ptr<TempoMapRT> makeTempoMap (const Project& project, double sampleRate)
{
    auto map = std::make_shared<TempoMapRT>();
    map->sampleRate = sampleRate;
    map->polyNum = project.polyNum;
    map->polyDen = project.polyDen;
    map->polyAccents = Project::beatGroups (project.clickPolyGroups, project.polyNum).value_or (0);
    double ppq = 0.0, polyPpq = 0.0;
    for (auto& s : project.tempoSegments())
    {
        if (! (s.glide && s.joined))   // it starts again at every tempo change; a gradual one counts as one
            polyPpq = ppq;
        map->segs.push_back ({ (juce::int64) std::llround (s.start * sampleRate), s.bpm, ppq, s.num, s.den, s.firstBeat, project.accentMask (s.num, s.groups), polyPpq });
        ppq += (s.end - s.start) * s.bpm / 60.0;
    }
    return map;
}

bool ClickVoice::nextBeat (const TempoMapRT& map, juce::int64 pos, int n, int& offset, int& beatInBar, juce::uint32& accents) const
{
    auto& segs = map.segs;
    size_t si = 0;
    while (si + 1 < segs.size() && segs[si + 1].startSample <= pos)
        ++si;
    for (; si < segs.size(); ++si)
    {
        auto& s = segs[si];
        const int num = second ? map.polyNum : s.num, den = second ? map.polyDen : s.den;
        const double quarter = map.sampleRate * 60.0 / s.bpm, beat = quarter * 4.0 / (double) den;
        const double zero = (double) s.startSample + (second ? (s.polyPpq - s.startPpq) * quarter : -(double) s.firstBeat * beat);   // where beat 0 is, or would be
        const bool fromStart = si > 0 && pos <= s.startSample;
        // the first beat that rounds to this sample or a later one; the start of a segment is rounded itself, so a beat on it may seem a little earlier
        const double b = std::ceil (((double) (fromStart ? s.startSample : pos) - (fromStart ? 2.5 : 0.5) - zero) / beat);
        auto t = (juce::int64) std::llround (zero + b * beat);
        if (fromStart)
            t = juce::jmax (t, s.startSample);
        if (si + 1 < segs.size() && t >= segs[si + 1].startSample - 1)   // it belongs to the next one
        {
            if (segs[si + 1].startSample >= pos + n)
                return false;
            continue;
        }
        if (t < pos || t >= pos + n)
            return false;
        offset = (int) (t - pos);
        beatInBar = (int) ((((juce::int64) b % num) + num) % num);
        accents = second ? map.polyAccents : s.accents;
        return true;
    }
    return false;
}

void ClickVoice::render (const TempoMapRT* map, juce::int64 pos, int n, int sound, bool accentBars, float gain, float* const* out, int numOut)
{
    int trigger = -1, beatInBar = 0;
    juce::uint32 accents = 0;
    if (map != nullptr && ! map->segs.empty() && (! second || map->polyNum > 0))
        if (! nextBeat (*map, pos, n, trigger, beatInBar, accents))
            trigger = -1;
    if (trigger < 0 && left <= 0)
        return;
    if (second)
        gain *= 0.7f;
    for (int i = 0; i < n; ++i)
    {
        if (i == trigger)
        {
            const bool accent = accentBars && beatInBar == 0, group = beatInBar > 0 && ((accents >> beatInBar) & 1u) != 0;
            freq = second ? (sound == 1 ? (accent ? 1900.0f : group ? 1600.0f : 1300.0f) : (accent ? 800.0f : group ? 650.0f : 500.0f))
                          : (sound == 1 ? (accent ? 3500.0f : group ? 3000.0f : 2500.0f) : (accent ? 1600.0f : group ? 1300.0f : 1000.0f));
            rate = (float) map->sampleRate;
            total = left = (int) (map->sampleRate * (sound == 1 ? 0.012 : 0.03));
        }
        if (left > 0)
        {
            const float env = (float) left / (float) total;
            const float s = gain * env * env * std::sin (juce::MathConstants<float>::twoPi * freq * (float) (total - left) / rate);
            for (int ch = 0; ch < numOut; ++ch)
                out[ch][i] += s;
            --left;
        }
    }
}
}

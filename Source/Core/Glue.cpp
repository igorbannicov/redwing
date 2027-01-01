#include "Glue.h"

namespace daw
{
int healSplits (Project& project, const std::vector<juce::Uuid>& clipIds)
{
    if (project.syncClipPlugins)
        project.syncClipPlugins();
    auto isSelected = [&] (const juce::Uuid& id) { return std::find (clipIds.begin(), clipIds.end(), id) != clipIds.end(); };

    // Work out the joins first, so that nothing is changed (and no undo step made) when there is nothing to do
    struct Join { juce::Uuid track, keep, drop; };
    std::vector<Join> joins;
    for (auto& t : project.tracks)
    {
        std::vector<const Clip*> picked;
        for (auto& c : t->clips)
            if (c.type == Clip::Type::audio && isSelected (c.id))
                picked.push_back (&c);
        std::sort (picked.begin(), picked.end(), [] (auto* a, auto* b) { return a->start < b->start; });

        for (size_t i = 0; i + 1 < picked.size(); ++i)
        {
            auto& a = *picked[i];
            auto& b = *picked[i + 1];
            const bool touching = std::abs (a.end() - b.start) < 1.0e-4
                && std::equal (a.plugins.begin(), a.plugins.end(), b.plugins.begin(), b.plugins.end(),   // and the same plugins, set the same
                               [] (auto& x, auto& y) { return x.desc.createIdentifierString() == y.desc.createIdentifierString() && x.bypassed == y.bypassed && x.state == y.state; });
            const bool contiguous = a.file == b.file && ! a.processed() && ! b.processed() && std::abs (a.offset + a.length - b.offset) < 1.0e-4;
            if (touching && contiguous && std::abs (a.gain - b.gain) < 1.0e-6f)
                joins.push_back ({ t->id, a.id, b.id });
        }
    }
    if (joins.empty())
        return 0;

    project.checkpoint();
    int done = 0;
    for (auto& j : joins)
    {
        auto* t = project.findTrack (j.track);
        auto* keep = project.findClip (j.keep);
        auto* drop = project.findClip (j.drop);
        if (t == nullptr || keep == nullptr || drop == nullptr)
            continue;
        keep->length += drop->length;
        keep->fadeOut = drop->fadeOut;
        keep->fadeOutShape = drop->fadeOutShape;
        keep->fadeOutLowPass = drop->fadeOutLowPass;
        std::erase_if (t->clips, [&] (auto& c) { return c.id == j.drop; });
        ++done;
    }
    project.sendClips();
    return done;
}

GlueResult glueClips (Project& project, Engine& engine, const std::vector<juce::Uuid>& clipIds)
{
    GlueResult result;
    auto isSelected = [&] (const juce::Uuid& id) { return std::find (clipIds.begin(), clipIds.end(), id) != clipIds.end(); };

    if (project.syncClipPlugins)
        project.syncClipPlugins();   // the plugins are rendered as they are set now
    struct Group { juce::Uuid track; std::vector<Clip> audio, midi; };
    std::vector<Group> groups;
    for (auto& t : project.tracks)
    {
        Group g;
        g.track = t->id;
        for (auto& c : t->clips)
            if (isSelected (c.id))
                (c.type == Clip::Type::audio ? g.audio : g.midi).push_back (c);
        if (! g.audio.empty() || g.midi.size() > 1)
            groups.push_back (std::move (g));
    }
    if (groups.empty())
    {
        result.error = TRANS ("Select the clips to glue (two or more MIDI clips, or any audio clips)");
        return result;
    }

    project.checkpoint();
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
    project.mediaFolder().createDirectory();

    for (auto& g : groups)
    {
        auto* track = project.findTrack (g.track);
        if (track == nullptr)
            continue;

        if (! g.audio.empty())
        {
            double start = 1.0e12, end = 0.0;
            for (auto& c : g.audio)
            {
                start = juce::jmin (start, c.start);
                end = juce::jmax (end, c.end());
            }
            std::sort (g.audio.begin(), g.audio.end(), [] (auto& a, auto& b) { return a.start < b.start; });
            const auto file = project.mediaFolder().getNonexistentChildFile (juce::File::createLegalFileName (g.audio.front().name) + TRANS (" glued ") + stamp, ".wav");
            // the clips' plugins ring on in the new file, up to the next clip on the track: an overlap would become a crossfade
            double room = ClipSleep::longest, tail = 0.0;
            for (auto& c : track->clips)
                if (! isSelected (c.id) && c.start >= end - 1.0e-4)
                    room = juce::jmin (room, juce::jmax (0.0, c.start - end));
            if (! engine.renderClips (g.audio, start, end, file, room, &tail))
            {
                result.error = TRANS ("Could not render the clips (is the audio still loading?)");
                continue;
            }

            Clip glued;
            glued.type = Clip::Type::audio;
            glued.file = file;
            glued.name = g.audio.front().name + TRANS (" glued");
            glued.start = start;
            glued.length = end - start + tail;
            std::erase_if (track->clips, [&] (auto& c) { return std::any_of (g.audio.begin(), g.audio.end(), [&] (auto& a) { return a.id == c.id; }); });
            result.newClips.push_back (glued.id);
            result.glued += (int) g.audio.size();
            track->clips.push_back (std::move (glued));
        }

        if (g.midi.size() > 1)
        {
            double start = 1.0e12, end = 0.0;
            for (auto& c : g.midi)
            {
                start = juce::jmin (start, c.start);
                end = juce::jmax (end, c.end());
            }
            std::sort (g.midi.begin(), g.midi.end(), [] (auto& a, auto& b) { return a.start < b.start; });

            Clip glued;
            glued.type = Clip::Type::midi;
            glued.name = g.midi.front().name + TRANS (" glued");
            glued.start = start;
            glued.length = end - start;
            for (auto& c : g.midi)
                for (auto n : c.notes)
                    if (n.start < c.length)   // notes past the end of their clip were never played
                    {
                        n.length = juce::jmin (n.length, c.length - n.start);
                        n.start += c.start - start;
                        glued.notes.push_back (n);
                    }
            std::erase_if (track->clips, [&] (auto& c) { return std::any_of (g.midi.begin(), g.midi.end(), [&] (auto& m) { return m.id == c.id; }); });
            result.newClips.push_back (glued.id);
            result.glued += (int) g.midi.size();
            track->clips.push_back (std::move (glued));
        }
    }

    project.sendClips();
    return result;
}
}

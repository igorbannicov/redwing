#include "MidiControl.h"

#include "AppState.h"
#include "Core/Engine.h"
#include "Core/Model.h"

namespace daw
{
MidiControl::MidiControl (AppState& a) : app (a) {}

MidiControl::~MidiControl() { *alive = false; }

void MidiControl::load (juce::PropertiesFile* file)
{
    settings = file;
    if (settings == nullptr)
        return;
    const std::lock_guard<std::mutex> l (lock);
    list.clear();
    for (auto& line : juce::StringArray::fromLines (settings->getValue ("midiBindings")))
    {
        const auto parts = juce::StringArray::fromTokens (line, "|", "");
        if (parts.size() == 4 && parts[3].isNotEmpty())
            list.push_back ({ parts[0].getIntValue(), parts[1] == "n", parts[2].getIntValue(), parts[3] });
    }
}

void MidiControl::save()
{
    if (settings == nullptr)
        return;
    juce::StringArray lines;
    for (auto& b : list)
        lines.add (juce::String (b.channel) + "|" + (b.note ? "n" : "c") + "|" + juce::String (b.number) + "|" + b.target);
    settings->setValue ("midiBindings", lines.joinIntoString ("\n"));
    settings->saveIfNeeded();
}

std::vector<MidiControl::Binding> MidiControl::bindings() const
{
    const std::lock_guard<std::mutex> l (lock);
    return list;
}

juce::String MidiControl::describe (const juce::String& target) const
{
    const std::lock_guard<std::mutex> l (lock);
    for (auto& b : list)
        if (b.target == target)
            return juce::String (b.note ? "Note " : "CC ") + juce::String (b.number) + (b.channel > 0 ? " (ch " + juce::String (b.channel) + ")" : juce::String());
    return {};
}

void MidiControl::bind (const Binding& b)
{
    // The bindings are for all sessions: one of a plugin that is not in this session stays
    auto elsewhere = [this] (const juce::String& target)
    {
        return target.startsWith ("plugin:") && app.engine->getPluginInstance (juce::Uuid (target.fromFirstOccurrenceOf (":", false, false).upToFirstOccurrenceOf (":", false, false))) == nullptr;
    };
    {
        const std::lock_guard<std::mutex> l (lock);
        std::erase_if (list, [&] (auto& o) { return o.target == b.target || (o.note == b.note && o.number == b.number && o.channel == b.channel && ! elsewhere (o.target)); });
        list.push_back (b);
    }
    save();
}

void MidiControl::unbind (const juce::String& target)
{
    {
        const std::lock_guard<std::mutex> l (lock);
        std::erase_if (list, [&] (auto& o) { return o.target == target; });
    }
    save();
}

void MidiControl::incoming (const juce::MidiMessage& m)
{
    if (! (m.isController() || m.isNoteOn()))
        return;
    MidiControl* self = this;
    juce::MessageManager::callAsync ([self, m, flag = alive]
    {
        if (*flag)
            self->handle (m);
    });
}

double MidiControl::decibels (int value)
{
    if (value <= 0)
        return -60.0;
    const double skew = std::log (0.5) / std::log ((-12.0 + 60.0) / 72.0);
    return -60.0 + 72.0 * std::pow ((double) value / 127.0, 1.0 / skew);
}

void MidiControl::handle (const juce::MidiMessage& m)
{
    const bool note = m.isNoteOn();
    if (! (note || m.isController()))
        return;
    const int number = note ? m.getNoteNumber() : m.getControllerNumber();
    const int value = note ? 127 : m.getControllerValue();
    const int channel = m.getChannel();

    juce::String learned;
    {
        const std::lock_guard<std::mutex> l (lock);
        learned = learning;
        learning = {};
    }
    if (learned.isNotEmpty())
    {
        bind ({ channel, note, number, learned });
        if (onLearned)
            onLearned (learned);
        return;
    }

    std::vector<Binding> hits;
    {
        const std::lock_guard<std::mutex> l (lock);
        for (auto& b : list)
            if (b.note == note && b.number == number && (b.channel == 0 || b.channel == channel))
                hits.push_back (b);
    }
    const int key = channel * 256 + number + (note ? 65536 : 0);
    const int before = last.count (key) ? last[key] : 0;
    last[key] = value;
    for (auto& b : hits)
    {
        if (b.target.startsWith ("cmd:") && ! note && ! (before < 64 && value >= 64))   // a knob or a pedal runs a command once, when it crosses the middle
            continue;
        apply (b, m);
    }
}

void MidiControl::apply (const Binding& b, const juce::MidiMessage& m)
{
    const bool note = b.note;
    const int value = note ? 127 : m.getControllerValue();
    const auto kind = b.target.upToFirstOccurrenceOf (":", false, false);
    const auto what = b.target.fromFirstOccurrenceOf (":", false, false);
    auto& project = app.project;

    if (kind == "cmd")
    {
        if (runCommand)
            runCommand (what.getIntValue());
        return;
    }
    if (kind == "plugin")
    {
        const juce::Uuid slot (what.upToFirstOccurrenceOf (":", false, false));
        const int index = what.fromFirstOccurrenceOf (":", false, false).getIntValue();
        if (auto* instance = app.engine->getPluginInstance (slot); instance != nullptr && index >= 0 && index < instance->getParameters().size())
            app.moveParam (slot, index, ! note ? (float) value / 127.0f : instance->getParameters()[index]->getValue() < 0.5f ? 1.0f : 0.0f);
        return;
    }
    const bool master = what == "master";
    Track* t = master ? nullptr : project.findTrack (juce::Uuid (what));
    if (! master && t == nullptr)
        return;
    if (kind == "vol")
    {
        if (note)
            return;
        const float db = (float) decibels (value);
        (master ? project.masterDb : t->volumeDb) = db;
    }
    else if (master)
        return;
    else if (kind == "pan")
    {
        if (note)
            return;
        t->pan = value == 64 ? 0.0f : (float) juce::jlimit (-1.0, 1.0, (value - 64.0) / (value < 64 ? 64.0 : 63.0));
    }
    else if (kind == "mute" || kind == "solo")
    {
        bool& flag = kind == "mute" ? t->mute : t->solo;
        flag = note ? ! flag : value >= 64;
    }
    else
        return;
    project.sendMix();
}
}

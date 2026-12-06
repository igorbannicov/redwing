#pragma once

#include <juce_core/juce_core.h>
#include "../Core.h"
#include "../Lang.h"
#include <mutex>

// The free DrumGizmo kits (all CC BY 4.0; the same list as installer/Drums.iss), fetched into the kits folder with the
// system's curl and unpacked with unzip (Linux) or tar (Windows, macOS). One at a time; one downloader per process
// (SharedResourcePointer), so closing the editor doesn't stop it and unloading the plugin does. A stopped or failed
// download keeps its .zip.part and continues from there next time; curl also retries a dropped connection by itself.
class KitDownload : private juce::Thread
{
public:
    struct Kit { const char* name; const char* folder; const char* xml; const char* url; double gigabytes; };

    static constexpr Kit kits[] {
        { "CrocellKit", "CrocellKit", "CrocellKit_full.xml", "https://drumgizmo.org/kits/CrocellKit/CrocellKit1_1.zip", 5.6 },
        { "DRSKit", "DRSKit", "DRSKit_full.xml", "https://drumgizmo.org/kits/DRSKit/DRSKit2_1.zip", 2.8 },
        { "MuldjordKit", "MuldjordKit3", "MuldjordKit3.xml", "https://drumgizmo.org/kits/MuldjordKit/MuldjordKit3.zip", 2.5 },
        { "The Aasimonster", "aasimonster2", "aasimonster.xml", "https://drumgizmo.org/kits/Aasimonster/aasimonster2_1.zip", 2.4 } };

    KitDownload() : juce::Thread ("Drum kit download") {}
    ~KitDownload() override { stopThread (10000); }

    static juce::File folder() { return juce::File (juce::String (DrumsCore::kitsFolder().wstring().c_str())); }
    static juce::File xmlOf (const Kit& k) { return folder().getChildFile (k.folder).getChildFile (k.xml); }
    static juce::File partOf (const Kit& k) { return folder().getChildFile (juce::String (k.folder) + ".zip.part"); }

    bool busy() const { return isThreadRunning(); }
    void stop() { signalThreadShouldExit(); }

    void start (int index)
    {
        if (busy())
            return;
        kit = &kits[index];
        target = folder();
        state = downloading;
        startThread();
    }

    // For the header's status line; empty when there is nothing to say (a failure stays for 20 seconds)
    std::string status() const
    {
        const std::string name = kit != nullptr ? kit->name : "";
        if (state == downloading)
            return name + ": " + juce::String ((double) zip().getSize() / 1.0e9, 1).toStdString() + " / " + juce::String (kit->gigabytes, 1).toStdString() + " GB";
        if (state == unpacking)
            return tr ("Unpacking ") + name + "...";
        if (state == failed && juce::Time::getMillisecondCounter() - failedAt < 20000)
            return name + tr (": download failed");
        return {};
    }

    // The XML of a kit that has just arrived, once
    juce::File takeFinished()
    {
        const std::scoped_lock l (lock);
        return std::exchange (finished, juce::File());
    }

private:
    enum State { idle, downloading, unpacking, failed };

    juce::File zip() const { return target.getChildFile (partOf (*kit).getFileName()); }   // the folder as it was at start

    bool runTool (const juce::StringArray& command)
    {
        juce::ChildProcess process;
        if (! process.start (command, 0))
            return false;
        while (process.isRunning())
        {
            if (threadShouldExit())
            {
                process.kill();
                return false;
            }
            wait (200);
        }
        return process.getExitCode() == 0;
    }

    void run() override
    {
        const auto dir = target.getChildFile (kit->folder);
        const auto xml = dir.getChildFile (kit->xml);
        const auto existed = dir.exists();
        const auto pictures = juce::String (kit->folder) + "/_pictures";
        target.createDirectory();

        // -C - continues the .part; a connection stalled under 1 KB/s for a minute counts as dropped and is retried
        bool ok = runTool ({ "curl", "-fsSL", "-C", "-", "--retry", "10", "--retry-all-errors", "--speed-limit", "1024", "--speed-time", "60",
                             "-o", zip().getFullPathName(), kit->url });
        if (ok)
        {
            state = unpacking;
           #if JUCE_LINUX
            ok = runTool ({ "unzip", "-qo", zip().getFullPathName(), "-d", target.getFullPathName(), "-x", pictures + "/*" });
           #else
            ok = runTool ({ "tar", "-xf", zip().getFullPathName(), "-C", target.getFullPathName(), "--exclude", pictures });
           #endif
            ok = ok && xml.existsAsFile();
            if (! ok && ! existed)
                dir.deleteRecursively();   // a half-unpacked kit would show up in the list
            zip().deleteFile();            // unpacked, or broken: either way not worth continuing
        }

        if (ok)
        {
            const std::scoped_lock l (lock);
            finished = xml;
        }
        failedAt = juce::Time::getMillisecondCounter();
        state = ok || threadShouldExit() ? idle : failed;
    }

    const Kit* kit = nullptr;
    juce::File target, finished;
    std::mutex lock;
    std::atomic<State> state { idle };
    std::atomic<juce::uint32> failedAt { 0 };
};

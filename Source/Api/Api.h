#pragma once

#include "Ui/AppState.h"
#include <deque>
#include <stdexcept>

namespace daw
{
class ApiServer;

// A request that cannot be done: the text goes back to the caller as the error
struct ApiError : std::runtime_error
{
    explicit ApiError (const juce::String& message) : std::runtime_error (message.toStdString()) {}
};

// The remote control of Redwing: every method is a JSON in, JSON out call that does what a person would do with the mouse and the
// menus. All calls run on the message thread. Times are seconds, levels are dB, plugin parameters are 0..1, ids are the strings the
// project JSON uses. A track can be named by its id, its exact name, "master", or its index (a number, from 0).
class Api
{
public:
    struct Hooks
    {
        std::function<void (int command)> menuCommand;           // runs a menu command (only the ones without a dialog)
        std::function<void (const juce::String& dock)> setDock;   // as the parameters of ui.dock
        std::function<juce::String()> dock;                       // the dock that is showing
        std::function<juce::Image()> screenshot;                  // the main window
    };
    using Handler = std::function<juce::var (const juce::var&)>;

    Api (AppState&, Hooks);
    ~Api();

    AppState& app;
    Hooks hooks;

    // One call: throws ApiError when it fails
    juce::var call (const juce::String& method, const juce::var& params);
    // A whole request {"method": ..., "params": {...}}; the answer is {"ok": true, "result": ..., "messages": [...]} or {"ok": false, "error": ...}
    juce::String handleJson (const juce::String& body);

    // The HTTP server on 127.0.0.1 (port 0 picks a free one); the port and the secret go to api.json in the settings folder
    bool startServer (int port, juce::String& error);
    void stopServer();
    int serverPort() const;
    juce::String token() const { return secret; }
    juce::File infoFile() const;

    void add (const juce::String& name, const juce::String& doc, Handler);

    // What the methods say they changed in the app (the "Saved" and "Cannot read ..." texts), newest last
    struct LogLine { int seq; juce::String text; };
    std::deque<LogLine> log;
    int logSeq = 0;
    // The loudest meter reading since the last reset, for "meters.get"
    std::map<juce::String, float> peakHold;
    float masterHold = 0.0f;

    // ---- helpers for the methods
    static bool has (const juce::var&, const char* key);
    static juce::String str (const juce::var&, const char* key, const juce::String& fallback = {});
    static double num (const juce::var&, const char* key, double fallback);
    static int integer (const juce::var&, const char* key, int fallback);
    static bool flag (const juce::var&, const char* key, bool fallback);
    static double needNum (const juce::var&, const char* key);
    static juce::String needStr (const juce::var&, const char* key);
    Track& track (const juce::var& params, const char* key = "track") const;   // the master too ("master")
    Track& realTrack (const juce::var& params, const char* key = "track") const;   // not the master
    Track& trackFrom (const juce::var& value) const;
    Clip& clip (const juce::var& params, const char* key = "clip") const;
    Clip& clipFrom (const juce::var& value) const;
    // The clips named in "clips" (a list of ids or one id), or the current selection when it is not given; they become the selection
    std::vector<juce::Uuid> useClips (const juce::var& params);
    PluginSlot& slot (const juce::var& params, juce::Uuid* owner = nullptr, const char* key = "slot") const;   // owner: whose chain it is in
    juce::Uuid chainOwner (const juce::var& params) const;   // "clip" or "track" (the master too)
    juce::AudioPluginInstance* instance (const PluginSlot&) const;   // throws while the plugin is still loading
    juce::File file (const juce::var& params, const char* key = "file") const;
    static juce::var ok (juce::var extra = {});   // {"done": true}
    // Audio files load on a background thread: waits (up to a minute) until every file the clips use is in memory
    void waitForMedia();

private:
    class Timer;
    std::map<juce::String, std::pair<juce::String, Handler>> methods;
    juce::String secret;
    std::unique_ptr<ApiServer> server;
    std::unique_ptr<Timer> meterTimer;
    std::function<void (const juce::String&)> previousNotify;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    friend class ApiServer;

    void registerAll();
};

void registerStateMethods (Api&);
void registerEditMethods (Api&);
void registerPluginMethods (Api&);
void registerMixMethods (Api&);

namespace apijson
{
// A JSON object built in one expression
struct Obj
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    Obj& set (const char* name, const juce::var& v) { o->setProperty (name, v); return *this; }
    operator juce::var() const { return juce::var (o.get()); }
};
inline juce::var array (const juce::Array<juce::var>& a) { return juce::var (a); }
juce::var clipJson (const Clip&, const Track&, bool notes);
juce::var trackJson (const Project&, const Track&, int index, Engine*, bool clips, bool notes);
juce::var sendJson (const Send&);
juce::var slotJson (const PluginSlot&, Engine*);
juce::var metricsJson (const SignalMetrics&);
juce::String colourText (juce::Colour);
}
}

#pragma once

#include <juce_core/juce_core.h>
#include <functional>

namespace daw
{
// A tiny HTTP server on 127.0.0.1 for the remote control. POST /call with {"method", "params"} and the header
// "Authorization: Bearer <token>"; GET /ping answers without the token. Requests come one at a time; each is handed to the message
// thread by `onRequest` and the caller waits for the answer.
class ApiServer : private juce::Thread
{
public:
    // handle gets the body and returns the JSON text to send back; it runs on the message thread
    ApiServer (std::function<juce::String (const juce::String& body)> handle, std::weak_ptr<bool> alive);
    ~ApiServer() override;

    bool start (int port, const juce::String& token, juce::String& error);
    void stop();
    int port() const { return boundPort; }

private:
    void run() override;
    void serve (juce::StreamingSocket&);

    std::function<juce::String (const juce::String&)> handle;
    std::weak_ptr<bool> alive;
    juce::StreamingSocket listener;
    juce::String token;
    int boundPort = 0;
};
}

#include "ApiServer.h"
#include <juce_events/juce_events.h>

namespace daw
{
namespace
{
constexpr int maxBody = 16 * 1024 * 1024;
constexpr int maxHeader = 32 * 1024;
constexpr int waitMs = 30 * 60 * 1000;   // a render or a stem separation can take a while

void respond (juce::StreamingSocket& s, int code, const juce::String& body, const char* type = "application/json; charset=utf-8")
{
    const char* reason = code == 200 ? "OK" : code == 400 ? "Bad Request" : code == 401 ? "Unauthorized" : code == 404 ? "Not Found"
                       : code == 413 ? "Payload Too Large" : "Error";
    const auto data = body.toRawUTF8();
    const int size = (int) body.getNumBytesAsUTF8();
    const auto head = juce::String ("HTTP/1.1 ") + juce::String (code) + " " + reason + "\r\nContent-Type: " + type
                      + "\r\nContent-Length: " + juce::String (size) + "\r\nConnection: close\r\n\r\n";
    s.write (head.toRawUTF8(), (int) head.getNumBytesAsUTF8());
    for (int sent = 0; sent < size;)
    {
        const int n = s.write (data + sent, size - sent);
        if (n <= 0)
            break;
        sent += n;
    }
}

juce::String headerValue (const juce::StringArray& lines, const juce::String& name)
{
    for (auto& line : lines)
        if (line.startsWithIgnoreCase (name + ":"))
            return line.fromFirstOccurrenceOf (":", false, false).trim();
    return {};
}

bool sameText (const juce::String& a, const juce::String& b)
{
    if (a.length() != b.length())
        return false;
    int diff = 0;
    for (int i = 0; i < a.length(); ++i)
        diff |= (int) a[i] ^ (int) b[i];
    return diff == 0;
}
}

ApiServer::ApiServer (std::function<juce::String (const juce::String&)> h, std::weak_ptr<bool> a)
    : juce::Thread ("Redwing API"), handle (std::move (h)), alive (std::move (a))
{
}

ApiServer::~ApiServer() { stop(); }

bool ApiServer::start (int port, const juce::String& t, juce::String& error)
{
    token = t;
    if (! listener.createListener (port, "127.0.0.1"))
    {
        if (port == 0 || ! listener.createListener (0, "127.0.0.1"))   // the wanted port is taken: any free one
        {
            error = "Cannot listen on 127.0.0.1";
            return false;
        }
    }
    boundPort = listener.getBoundPort();
    startThread();
    return true;
}

void ApiServer::stop()
{
    signalThreadShouldExit();
    stopThread (3000);
    listener.close();
}

void ApiServer::run()
{
    while (! threadShouldExit())
    {
        if (! listener.waitUntilReady (true, 200))
            continue;
        std::unique_ptr<juce::StreamingSocket> client (listener.waitForNextConnection());
        if (client != nullptr)
            serve (*client);
    }
}

void ApiServer::serve (juce::StreamingSocket& s)
{
    // read the head
    juce::MemoryBlock in;
    int headerEnd = -1;
    char buffer[4096];
    while (headerEnd < 0 && (int) in.getSize() < maxHeader)
    {
        if (! s.waitUntilReady (true, 5000))
            return;
        const int n = s.read (buffer, (int) sizeof (buffer), false);
        if (n <= 0)
            return;
        in.append (buffer, (size_t) n);
        const auto text = juce::String::fromUTF8 ((const char*) in.getData(), (int) in.getSize());
        headerEnd = text.indexOf ("\r\n\r\n");
    }
    if (headerEnd < 0)
    {
        respond (s, 400, "{\"ok\":false,\"error\":\"bad request\"}");
        return;
    }
    const auto all = juce::String::fromUTF8 ((const char*) in.getData(), (int) in.getSize());
    const auto head = all.substring (0, headerEnd);
    const auto lines = juce::StringArray::fromLines (head);
    const auto requestLine = juce::StringArray::fromTokens (lines[0], " ", "");
    const auto verb = requestLine[0];
    const auto path = requestLine[1];

    if (verb == "GET" && path == "/ping")
    {
        respond (s, 200, "{\"ok\":true,\"app\":\"Redwing\"}");
        return;
    }

    // a browser page cannot send these headers, so a web page cannot drive Redwing
    const auto host = headerValue (lines, "Host");
    const auto hostName = host.upToFirstOccurrenceOf (":", false, false);   // without the port
    const bool hostOk = hostName == "127.0.0.1" || hostName == "localhost";
    if (headerValue (lines, "Origin").isNotEmpty() || ! hostOk || ! sameText (headerValue (lines, "Authorization"), "Bearer " + token))
    {
        respond (s, 401, "{\"ok\":false,\"error\":\"unauthorized\"}");
        return;
    }
    if (verb != "POST" || path != "/call")
    {
        respond (s, 404, "{\"ok\":false,\"error\":\"POST /call\"}");
        return;
    }

    // the body
    const int length = headerValue (lines, "Content-Length").getIntValue();
    if (length < 0 || length > maxBody)
    {
        respond (s, 413, "{\"ok\":false,\"error\":\"too large\"}");
        return;
    }
    // the head and the start of the body arrived together; find where the body begins in the bytes
    const int bodyStart = (int) all.substring (0, headerEnd + 4).getNumBytesAsUTF8();
    juce::MemoryBlock body;
    if ((int) in.getSize() > bodyStart)
        body.append (static_cast<const char*> (in.getData()) + bodyStart, in.getSize() - (size_t) bodyStart);
    while ((int) body.getSize() < length)
    {
        if (! s.waitUntilReady (true, 10000))
            return;
        const int n = s.read (buffer, (int) juce::jmin ((int) sizeof (buffer), length - (int) body.getSize()), false);
        if (n <= 0)
            return;
        body.append (buffer, (size_t) n);
    }

    struct Job
    {
        juce::String body, reply;
        juce::WaitableEvent done;
    };
    auto job = std::make_shared<Job>();
    job->body = juce::String::fromUTF8 ((const char*) body.getData(), (int) body.getSize());
    juce::MessageManager::callAsync ([job, this, weak = alive]
    {
        if (auto a = weak.lock(); a != nullptr && *a)
            job->reply = handle (job->body);
        else
            job->reply = "{\"ok\":false,\"error\":\"Redwing is closing\"}";
        job->done.signal();
    });
    const auto began = juce::Time::getMillisecondCounter();
    while (! job->done.wait (200))
        if (threadShouldExit() || juce::Time::getMillisecondCounter() - began > (juce::uint32) waitMs)
        {
            respond (s, 200, "{\"ok\":false,\"error\":\"Redwing did not answer in time\"}");
            return;
        }
    respond (s, 200, job->reply);
}
}

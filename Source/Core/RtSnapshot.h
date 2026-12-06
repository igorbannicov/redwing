#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

namespace daw
{
// Hands an immutable object from the message thread to the audio thread without locking or freeing memory on the audio
// thread. publish() is for the message thread, acquire() for the audio thread; collect() (message thread, call it now and
// then) frees what the audio thread has let go of.
template <typename T>
class RtSnapshot
{
public:
    RtSnapshot() { retired.reserve (32); }

    void publish (std::shared_ptr<const T> next)
    {
        std::shared_ptr<const T> dropped;
        {
            const juce::SpinLock::ScopedLockType l (lock);
            dropped = std::move (pending);
            pending = std::move (next);
            hasPending = true;
        }
    }

    const T* acquire()
    {
        const juce::SpinLock::ScopedTryLockType l (lock);
        if (l.isLocked() && hasPending && retired.size() < retired.capacity())
        {
            retired.push_back (std::move (current));
            current = std::move (pending);
            pending.reset();
            hasPending = false;
        }
        return current.get();
    }

    void collect()
    {
        std::vector<std::shared_ptr<const T>> dead;
        {
            const juce::SpinLock::ScopedLockType l (lock);
            dead = retired;
            retired.clear();
        }
    }

private:
    juce::SpinLock lock;
    std::shared_ptr<const T> current, pending;
    std::vector<std::shared_ptr<const T>> retired;
    bool hasPending = false;
};
}

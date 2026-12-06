#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#ifdef _WIN32
 #include <windows.h>
#else
 #include <dlfcn.h>
#endif

// A plugin window embedded in the host owns the keyboard once it is clicked, so the host never sees Space or Ctrl+R.
// Redwing exports a function that takes such a key (it only acts on its transport keys); other hosts have none.
inline bool forwardKeyToHost (const juce::KeyPress& k)
{
    using Fn = bool (*) (int, int, unsigned int);
#ifdef _WIN32
    static const auto fn = (Fn) (void*) GetProcAddress (GetModuleHandleW (nullptr), "redwing_transport_key");   // the host exe
#else
    static const auto fn = (Fn) dlsym (RTLD_DEFAULT, "redwing_transport_key");
#endif
    return fn != nullptr && fn (k.getKeyCode(), k.getModifiers().getRawFlags(), (unsigned int) k.getTextCharacter());
}

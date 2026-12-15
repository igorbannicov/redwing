# Backports a fix to JUCE's Linux event loop in the libs/JUCE submodule (JUCE issue 1822, commit 797fc3e5, not in a
# release yet): the loop collects the callbacks of all ready file descriptors and then calls them in turn, also the ones
# an earlier call of the same pass has unregistered. Removing the last VST3 plugin freed the run loop its callbacks use,
# and Redwing crashed. Holding weak pointers skips those callbacks. Drop this file when JUCE has the fix.
set(LOOP_CPP "${CMAKE_SOURCE_DIR}/libs/JUCE/modules/juce_events/native/juce_Messaging_linux.cpp")
file(READ "${LOOP_CPP}" LOOP_SOURCE)
set(LOOP_ORIGINAL "${LOOP_SOURCE}")

function(loop_patch old new)
    string(FIND "${LOOP_SOURCE}" "${new}" done)
    if(done EQUAL -1)
        string(FIND "${LOOP_SOURCE}" "${old}" found)
        if(found EQUAL -1)
            message(FATAL_ERROR "juce_Messaging_linux.cpp has changed: check cmake/PatchJuceEventLoop.cmake (${old})")
        endif()
        string(REPLACE "${old}" "${new}" patched "${LOOP_SOURCE}")
        set(LOOP_SOURCE "${patched}" PARENT_SCOPE)
    endif()
endfunction()

loop_patch("for (auto& fn : callbackStorage)" "for (auto& weak : callbackStorage) if (auto fn = weak.lock())")
loop_patch("void getFunctionsToCallThisTime (std::vector<SharedCallback>& functions)"
    "void getFunctionsToCallThisTime (std::vector<std::weak_ptr<std::function<void()>>>& functions)")
loop_patch("std::vector<SharedCallback> callbackStorage;" "std::vector<std::weak_ptr<std::function<void()>>> callbackStorage;")

if(NOT LOOP_SOURCE STREQUAL LOOP_ORIGINAL)
    file(WRITE "${LOOP_CPP}" "${LOOP_SOURCE}")
endif()

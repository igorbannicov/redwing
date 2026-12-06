# Patches JUCE's JACK driver in the libs/JUCE submodule (Linux only):
#  - a choice of buffer sizes instead of just the current one, applied with jack_set_buffer_size;
#  - wait for that size after activating: PipeWire reports 0 (or its own default) for a few ms, and with
#    0 JUCE splits every block into chunks of 0 samples and spins forever.
set(JACK_CPP "${CMAKE_SOURCE_DIR}/libs/JUCE/modules/juce_audio_devices/native/juce_JackAudio.cpp")
file(READ "${JACK_CPP}" JACK_SOURCE)
set(JACK_ORIGINAL "${JACK_SOURCE}")

function(jack_patch old new)
    string(FIND "${JACK_SOURCE}" "${new}" done)
    if(done EQUAL -1)
        string(FIND "${JACK_SOURCE}" "${old}" found)
        if(found EQUAL -1)
            message(FATAL_ERROR "juce_JackAudio.cpp has changed: check cmake/PatchJuceJack.cmake (${old})")
        endif()
        string(REPLACE "${old}" "${new}" patched "${JACK_SOURCE}")
        set(JACK_SOURCE "${patched}" PARENT_SCOPE)
    endif()
endfunction()

set(decl "JUCE_DECL_JACK_FUNCTION (int, jack_activate, (jack_client_t* client), (client))")
jack_patch("${decl}"
    "JUCE_DECL_JACK_FUNCTION (int, jack_set_buffer_size, (jack_client_t* client, jack_nframes_t frames), (client, frames)) ${decl}")
jack_patch("sizes.add (static_cast<int> (juce::jack_get_buffer_size (client)));"
    "{ for (int n : { 32, 64, 128, 256, 512, 1024, 2048 }) sizes.add (n); sizes.addIfNotAlreadyThere (getCurrentBufferSizeSamples()); sizes.sort(); }")
jack_patch("double /* sampleRate */, int /* bufferSizeSamples */) override"
    "double /* sampleRate */, int bufferSizeSamples) override")
jack_patch("juce::jack_activate (client);"
    "juce::jack_activate (client); if (bufferSizeSamples > 0) juce::jack_set_buffer_size (client, (jack_nframes_t) bufferSizeSamples); for (int i = 0; i < 400; ++i) { const auto n = (int) juce::jack_get_buffer_size (client); if (n > 0 && (bufferSizeSamples <= 0 || n == bufferSizeSamples)) break; Thread::sleep (5); }")

if(NOT JACK_SOURCE STREQUAL JACK_ORIGINAL)
    file(WRITE "${JACK_CPP}" "${JACK_SOURCE}")
endif()

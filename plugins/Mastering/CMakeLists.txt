# Mastering: input trim, 6-band EQ, 4-band compressor, stereo imager, saturator and a true-peak limiter, with loudness
# meters, a spectrum and an assistant. Its own folder: Source/Dsp (the DSP), Source/Ui (one editor), Check.cpp (offline check).
set(MST_SOURCES
    Source/Params.cpp
    Source/Dsp/Assistant.cpp
    Source/PluginProcessor.cpp
    Source/Ui/Editor.cpp)
set(MST_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0 JUCE_STRICT_REFCOUNTEDPOINTER=1 JUCE_USE_MP3AUDIOFORMAT=1)

juce_add_plugin(Mastering
    PRODUCT_NAME "Mastering"
    COMPANY_NAME "DarkRooms"
    PLUGIN_MANUFACTURER_CODE DkRm
    PLUGIN_CODE Mst1
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics Mastering
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION})
target_sources(Mastering PRIVATE ${MST_SOURCES})
target_include_directories(Mastering PRIVATE Source)
target_compile_definitions(Mastering PUBLIC ${MST_DEFS})
target_compile_features(Mastering PRIVATE cxx_std_20)
target_link_libraries(Mastering
    PRIVATE FxCore juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
daw_bundle(Mastering "Mastering")

add_executable(MasteringCheck Check.cpp ${MST_SOURCES})
target_include_directories(MasteringCheck PRIVATE Source)
target_compile_definitions(MasteringCheck PUBLIC ${MST_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
target_compile_features(MasteringCheck PRIVATE cxx_std_20)
target_link_libraries(MasteringCheck
    PRIVATE FxCore juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
daw_check(MasteringCheck)

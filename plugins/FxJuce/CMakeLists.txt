# JUCE's modules, compiled once for all the effects and small plugins (see plugins/CMakeLists.txt)
add_library(FxJuce STATIC FxJuce.cpp)
target_compile_features(FxJuce PUBLIC cxx_std_20)
target_compile_definitions(FxJuce PUBLIC ${DAW_FX_JUCE_DEFINITIONS})
target_link_libraries(FxJuce PUBLIC juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_audio_formats juce::juce_dsp
    juce::juce_recommended_config_flags)
# As in every plugin: JUCE's symbols stay inside each module, or a plugin would call the host's copy of JUCE (and the host's, a plugin's)
set_target_properties(FxJuce PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

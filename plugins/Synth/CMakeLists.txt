# The engine, presets and wavetables are plain C++ (Source/), shared by the plugin and the render tool.
# The plugin (VST3) is JUCE 8.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)   # Linux: the static library goes into the VST3 module

# Files compiled into the binary: factory presets, factory wavetables (AKWF, CC0)
function(synth_embed list out)
    set(_out "${CMAKE_CURRENT_BINARY_DIR}/generated/Embedded_${list}.cpp")
    add_custom_command(OUTPUT "${_out}"
        COMMAND "${CMAKE_COMMAND}" "-DOUT=${_out}" "-DLIST=${list}" "-DFILES=${ARGN}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS ${ARGN} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
        VERBATIM)
    set(${out} "${_out}" PARENT_SCOPE)
endfunction()

file(GLOB SYNTH_PRESETS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Presets/*.synthpreset")
file(GLOB SYNTH_TABLES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Wavetables/*.wav")
synth_embed(presets EMBED_PRESETS ${SYNTH_PRESETS})
synth_embed(wavetables EMBED_TABLES ${SYNTH_TABLES})
file(GLOB SYNTH_LANG CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/*.txt")
synth_embed(lang EMBED_LANG ${SYNTH_LANG})
synth_embed(ui EMBED_UI "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/logo/mark-light.png" "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/logo/mark-dark.png")

add_library(SynthCore STATIC
    Source/Common.cpp
    Source/Params.cpp
    Source/Engine.cpp
    Source/Model.cpp
    ../libs/pugixml/pugixml.cpp
    ${EMBED_PRESETS}
    ${EMBED_TABLES}
    ${EMBED_LANG}
    ${EMBED_UI})
target_compile_features(SynthCore PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(SynthCore PRIVATE /W4 /wd4100 /bigobj)
endif()

# Offline render: plays a chord through the engine and writes a WAV; --selftest, --bench, --all
add_executable(SynthRender tools/Render.cpp)
target_link_libraries(SynthRender PRIVATE SynthCore)

daw_check(SynthRender)

# The plugin: VST3 (JUCE)
juce_add_plugin(Synth
    PRODUCT_NAME "Synth"
    COMPANY_NAME "DarkRooms"
    PLUGIN_MANUFACTURER_CODE DkRm
    PLUGIN_CODE Syn1
    FORMATS VST3
    VST3_CATEGORIES Instrument Synth
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION})

target_sources(Synth PRIVATE
    Source/SynthPlugin.cpp
    Source/SynthPlugin.h
    Source/Ui/Editor.cpp
    Source/Ui/Editor.h
    Source/Ui/Gfx.h
    Source/Ui/Hud.h
    Source/Ui/Controls.h
    Source/Ui/Panels.h
    Source/Ui/Visuals.h)
target_compile_definitions(Synth PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1   # a VST3 parameter's id is its index, as in the iPlug2 version
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)
target_compile_features(Synth PRIVATE cxx_std_17)
target_link_libraries(Synth PRIVATE
    SynthCore
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

# Strict warnings for our sources only (the target also compiles JUCE's)
set_source_files_properties(Source/SynthPlugin.cpp TARGET_DIRECTORY Synth PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/W4;/wd4100>")

daw_bundle(Synth "Synth")

# The editor drawn into PNGs without a window on screen: tools/UiShot.cpp
juce_add_console_app(SynthShot PRODUCT_NAME "SynthShot")
target_sources(SynthShot PRIVATE tools/UiShot.cpp Source/SynthPlugin.cpp Source/Ui/Editor.cpp)
target_compile_definitions(SynthShot PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_FORCE_USE_LEGACY_PARAM_IDS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JucePlugin_Name="Synth" JucePlugin_Build_Standalone=0)
target_compile_features(SynthShot PRIVATE cxx_std_17)
target_link_libraries(SynthShot PRIVATE SynthCore juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_recommended_config_flags)
daw_check(SynthShot)

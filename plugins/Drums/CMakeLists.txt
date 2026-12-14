# The kit loader, engine, mixer, grooves and state are plain C++ (Source/), shared by the plugin and the render tool.
# The plugin (VST3) is JUCE 8.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)   # Linux: the static library goes into the VST3 module

# Files compiled into the binary: the kit pictures and the translations
function(drums_embed list out)
    set(_out "${CMAKE_CURRENT_BINARY_DIR}/generated/Embedded_${list}.cpp")
    add_custom_command(OUTPUT "${_out}"
        COMMAND "${CMAKE_COMMAND}" "-DOUT=${_out}" "-DLIST=${list}" "-DFILES=${ARGN}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
        DEPENDS ${ARGN} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
        VERBATIM)
    set(${out} "${_out}" PARENT_SCOPE)
endfunction()

drums_embed(ui EMBED_UI
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/logo/mark-light.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../Resources/logo/mark-dark.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_kick.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_snare.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_racktom.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_floortom.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_hihat.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_crash.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_ride.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_china.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ui/kit_splash.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/ru.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/ro.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/de.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/es.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/lang/fr.txt")

add_library(DrumsCore STATIC
    ../Shared/Common.cpp
    Source/Params.cpp
    Source/Core.cpp
    Source/Pack.cpp
    Source/Lang.cpp
    Source/Flac.cpp
    ../libs/pugixml/pugixml.cpp
    ${EMBED_UI})
target_compile_features(DrumsCore PUBLIC cxx_std_17)
target_compile_definitions(DrumsCore PUBLIC REDWING_FLAC)   # Shared/Wav.h also reads FLAC (Source/Flac.cpp)
if(WIN32)
    target_link_libraries(DrumsCore PUBLIC bcrypt)
else()   # AES-GCM for the packs
    find_package(OpenSSL REQUIRED)
    target_link_libraries(DrumsCore PUBLIC OpenSSL::Crypto)
endif()
set_source_files_properties(Source/Lang.cpp PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
target_compile_definitions(DrumsCore PUBLIC DRUMS_VERSION="${REDWING_VERSION}")
if(MSVC)
    target_compile_options(DrumsCore PRIVATE /W4 /wd4100)
endif()

# Offline checks: test groove -> WAV, --selftest, --groove, --info
add_executable(DrumsRender tools/Render.cpp)
target_link_libraries(DrumsRender PRIVATE DrumsCore)
if(MSVC)
    target_compile_options(DrumsRender PRIVATE /W4 /wd4100)
endif()

daw_check(DrumsRender)

# The plugin: VST3 (JUCE)
juce_add_plugin(Drums
    PRODUCT_NAME "Drums"
    COMPANY_NAME "DarkRooms"
    PLUGIN_MANUFACTURER_CODE DkRm
    PLUGIN_CODE Drm1
    FORMATS VST3
    VST3_CATEGORIES Instrument Drum
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION})

target_sources(Drums PRIVATE
    Source/DrumsPlugin.cpp
    Source/DrumsPlugin.h
    Source/Ui/Editor.cpp
    Source/Ui/Editor.h
    Source/Ui/Hud.h
    Source/Ui/Controls.h
    Source/Ui/KitView.h
    Source/Ui/Pages.h)
target_compile_definitions(Drums PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1   # a VST3 parameter's id is its index, as in the iPlug2 version
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)
target_compile_features(Drums PRIVATE cxx_std_17)
target_link_libraries(Drums PRIVATE
    DrumsCore
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

# Strict warnings for our sources only (the target also compiles JUCE's)
set_source_files_properties(Source/DrumsPlugin.cpp TARGET_DIRECTORY Drums PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/W4;/wd4100>")

daw_bundle(Drums "Drums")

# The editor drawn into PNGs without a window on screen: tools/UiShot.cpp
juce_add_console_app(DrumsShot PRODUCT_NAME "DrumsShot")
target_sources(DrumsShot PRIVATE tools/UiShot.cpp Source/DrumsPlugin.cpp Source/Ui/Editor.cpp)
target_compile_definitions(DrumsShot PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_FORCE_USE_LEGACY_PARAM_IDS=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JucePlugin_Name="Drums" JucePlugin_Build_Standalone=0)
target_compile_features(DrumsShot PRIVATE cxx_std_17)
target_link_libraries(DrumsShot PRIVATE DrumsCore juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_recommended_config_flags)
daw_check(DrumsShot)

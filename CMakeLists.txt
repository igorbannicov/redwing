cmake_minimum_required(VERSION 3.25)

project(Redwing VERSION 0.16.0 LANGUAGES C CXX)
set(REDWING_VERSION "0.16.0-beta")   # shown to people (About, API, package); PROJECT_VERSION is the numeric part the plugin formats need

# Redwing: a multitrack DAW (audio + MIDI + VST3 hosting) on JUCE 8, with the same soft look as our plugins.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    # windows.h would turn std::min and std::max into macros, and its rpcndr.h makes "small" a macro (JUCE has an enum value of that name)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)   # keeps JUCE's own files out of "cmake --install"

add_subdirectory(plugins)   # Redwing's own VST3 effects and instruments

file(GLOB_RECURSE DAW_SOURCES CONFIGURE_DEPENDS Source/*.cpp Source/*.h)

juce_add_gui_app(Redwing
    PRODUCT_NAME "Redwing"
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Redwing"
    DOCUMENT_EXTENSIONS redwing redwingz
    ICON_BIG "${CMAKE_SOURCE_DIR}/Resources/icon.png")

target_sources(Redwing PRIVATE ${DAW_SOURCES})

# Rubber Band (time stretch and pitch shift), built from its single-file unit, see THIRD-PARTY.md
target_sources(Redwing PRIVATE libs/rubberband/single/RubberBandSingle.cpp)
set_source_files_properties(libs/rubberband/single/RubberBandSingle.cpp PROPERTIES COMPILE_OPTIONS "$<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>")

# Noto Sans (OFL) is built in, so the text looks the same on every system
set(DAW_ASIO_LOGO)
if(WIN32)
    set(DAW_ASIO_LOGO Resources/logo/asio-compatible-logo.png)   # shown in About and in the audio settings (Steinberg's usage guidelines)
endif()
juce_add_binary_data(DawFonts SOURCES ${DAW_ASIO_LOGO}
    Resources/logo/mark-light.png Resources/logo/mark-dark.png
    Resources/logo/wordmark-light.png Resources/logo/wordmark-dark.png
    Resources/fonts/NotoSans-Regular.ttf Resources/fonts/NotoSans-Bold.ttf
    Resources/fonts/NotoSansMono-Regular.ttf Resources/fonts/NotoSansMono-Bold.ttf
    Resources/fonts/NotoMusic-Regular.ttf
    # the translations, shared with the plugins
    plugins/Resources/lang/ru.txt plugins/Resources/lang/ro.txt plugins/Resources/lang/de.txt
    plugins/Resources/lang/es.txt plugins/Resources/lang/fr.txt)

# ASIO (Windows): JUCE brings the interface headers (Steinberg's ASIO SDK, used under its GPLv3 option, see THIRD-PARTY.md)
if(WIN32)
    set(REDWING_ASIO 1)
else()
    set(REDWING_ASIO 0)
endif()

target_compile_definitions(Redwing PRIVATE
    JUCE_APPLICATION_NAME_STRING="Redwing"
    JUCE_APPLICATION_VERSION_STRING="${REDWING_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_ASIO=${REDWING_ASIO})

if(UNIX AND NOT APPLE)
    # JUCE loads libjack at run time; building needs only its headers (libjack-jackd2-dev)
    target_compile_definitions(Redwing PRIVATE JUCE_JACK=1 JUCE_JACK_CLIENT_NAME="Redwing")
    include(cmake/PatchJuceJack.cmake)
    include(cmake/PatchJuceEventLoop.cmake)
endif()

if(MSVC)
    target_compile_options(Redwing PRIVATE /utf-8)
endif()
target_include_directories(Redwing PRIVATE Source libs/onnxruntime/include libs/rubberband)

target_link_libraries(Redwing PRIVATE
    DawFonts
    juce::juce_audio_utils
    juce::juce_cryptography
    juce::juce_audio_processors
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

set_target_properties(Redwing PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Builds")
# Our plugins call redwing_transport_key (PluginWindows.cpp) through dlsym
set_target_properties(Redwing PROPERTIES ENABLE_EXPORTS ON)
# The ONNX Runtime libraries and the models sit next to the executable
if(WIN32)
    set(ORT_LINK onnxruntime.lib)
    set(ORT_RUNTIME onnxruntime.dll onnxruntime_providers_shared.dll)
    target_link_options(Redwing PRIVATE /DEBUG)
else()
    set(ORT_LINK libonnxruntime.so)
    set(ORT_RUNTIME libonnxruntime.so libonnxruntime_providers_shared.so)
    set_target_properties(Redwing PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
    # the library asks for itself by its versioned soname
    set(ORT_SONAME libonnxruntime.so.1)
endif()
target_link_libraries(Redwing PRIVATE ${CMAKE_SOURCE_DIR}/libs/onnxruntime/lib/${ORT_LINK})
list(TRANSFORM ORT_RUNTIME PREPEND ${CMAKE_SOURCE_DIR}/libs/onnxruntime/lib/)
add_custom_command(TARGET Redwing POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ORT_RUNTIME} ${CMAKE_SOURCE_DIR}/Builds
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Resources/models ${CMAKE_SOURCE_DIR}/Builds/models)

if(ORT_SONAME)
    add_custom_command(TARGET Redwing POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E create_symlink libonnxruntime.so ${CMAKE_SOURCE_DIR}/Builds/${ORT_SONAME})
endif()

# Linux: "cmake --install" puts the app and its menu entry where every desktop looks (freedesktop.org layout)
if(UNIX AND NOT APPLE)
    install(TARGETS Redwing RUNTIME DESTINATION lib/redwing)
    install(FILES libs/onnxruntime/lib/libonnxruntime.so DESTINATION lib/redwing RENAME libonnxruntime.so.1)
    install(FILES libs/onnxruntime/lib/libonnxruntime_providers_shared.so DESTINATION lib/redwing)
    # the Demucs stem models are not shipped (the licence of their weights is unclear): the app downloads them on first use
    install(DIRECTORY Resources/models DESTINATION lib/redwing PATTERN "htdemucs*" EXCLUDE)
    # the plugins go where every host looks: ~/.vst3 for a ~/.local install, <prefix>/lib/vst3 otherwise
    install(CODE "set(_vst3 \"\${CMAKE_INSTALL_PREFIX}/lib/vst3/Redwing\")
        if(CMAKE_INSTALL_PREFIX STREQUAL \"\$ENV{HOME}/.local\")
            set(_vst3 \"\$ENV{HOME}/.vst3/Redwing\")
        endif()
        file(INSTALL \"${CMAKE_SOURCE_DIR}/Builds/VST3/\" DESTINATION \"\${_vst3}\" USE_SOURCE_PERMISSIONS)")
    install(PROGRAMS Resources/linux/redwing.sh DESTINATION bin RENAME redwing)
    install(FILES Resources/linux/redwing.png DESTINATION share/icons/hicolor/256x256/apps)
    # the menu entry needs the full path, and the prefix is only known at install time
    install(CODE "configure_file(\"${CMAKE_SOURCE_DIR}/Resources/linux/redwing.desktop.in\"
        \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/share/applications/redwing.desktop\" @ONLY)")
endif()

# sccache hides the /showIncludes output ninja needs, so header edits did not rebuild the sources that include them
# (stale objects, wrong struct layouts). Compile this target without the launcher.
set_target_properties(Redwing PROPERTIES C_COMPILER_LAUNCHER "" CXX_COMPILER_LAUNCHER "")

# Redwing's own VST3 plugins. They are built with the app and installed with it; any other host can load them too.
# The effects' DSP is plain C++ (Shared/Effect.h + <Plugin>/<Plugin>.h), checked offline by FxRender.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)   # Linux: the static and object libraries go into the VST3 modules

set(DAW_PLUGINS "${CMAKE_CURRENT_SOURCE_DIR}")
set(DAW_VST3 "${CMAKE_SOURCE_DIR}/Builds/VST3")
set(DAW_CHECKS "${CMAKE_SOURCE_DIR}/Builds/checks")

# <Builds>/VST3/<name>.vst3
function(daw_bundle target name)
    set(_bundle "${DAW_VST3}/${name}.vst3")
    add_custom_command(TARGET ${target}_VST3 POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${_bundle}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "$<TARGET_FILE_DIR:${target}_VST3>/../.." "${_bundle}")
endfunction()

# The offline checks go to <Builds>/checks
function(daw_check target)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${DAW_CHECKS}")
endfunction()

# What every JUCE target here is built with
set(DAW_FX_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1   # a VST3 parameter's id is its index, as in the iPlug2 versions
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_MP3AUDIOFORMAT=1)   # Mastering reads mp3 references
# JUCE's modules compiled once, for every effect and small plugin (each target used to compile its own copy, some 180 times):
# FxJuce, a static library in a folder of its own, is the one place that does. The other targets link it, and their copies of
# the modules' sources (JUCE adds them to every target that links a module) are marked as not to be compiled, per folder:
# daw_fx does it in its caller's folder, the small plugins below in this one.
add_subdirectory(FxJuce)
file(GLOB DAW_JUCE_MODULE_SOURCES "${CMAKE_SOURCE_DIR}/libs/JUCE/modules/juce_*/juce_*.cpp")
list(FILTER DAW_JUCE_MODULE_SOURCES EXCLUDE REGEX "/juce_audio_plugin_client/")   # the plugin wrapper is compiled per plugin
set(DAW_FX_JUCE_LIBRARIES FxJuce)


# Files compiled into the binaries: the knob frames and the translations
set(_embed_out "${CMAKE_CURRENT_BINARY_DIR}/generated/Embedded_ui.cpp")
set(_embed_files "${DAW_PLUGINS}/Resources/ui/knob.png;${DAW_PLUGINS}/../Resources/logo/mark-light.png;${DAW_PLUGINS}/../Resources/logo/mark-dark.png;${DAW_PLUGINS}/Resources/lang/ru.txt;${DAW_PLUGINS}/Resources/lang/ro.txt;${DAW_PLUGINS}/Resources/lang/de.txt;${DAW_PLUGINS}/Resources/lang/es.txt;${DAW_PLUGINS}/Resources/lang/fr.txt")
add_custom_command(OUTPUT "${_embed_out}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${_embed_out}" "-DLIST=ui" "-DFILES=${_embed_files}" -P "${DAW_PLUGINS}/cmake/embed.cmake"
    DEPENDS ${_embed_files} "${DAW_PLUGINS}/cmake/embed.cmake"
    VERBATIM)

# --- The shared code without iPlug2: helpers, file reading, state ---
add_library(FxCore STATIC
    Shared/Common.cpp
    Shared/AudioFile.cpp
    libs/pugixml/pugixml.cpp
    "${_embed_out}")
target_compile_features(FxCore PUBLIC cxx_std_20)
target_compile_definitions(FxCore PUBLIC DAW_FX_VERSION="${REDWING_VERSION}")
target_compile_options(FxCore PUBLIC $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# --- NeuralAmpModelerCore (MIT; Eigen MPL2, nlohmann MIT): its own flags. The model architectures register themselves
# through static objects nobody refers to, so the objects go straight into the binaries, not through a static library. ---
file(GLOB NAM_SOURCES NAM/NAM/*.cpp NAM/NAM/*/*.cpp)
add_library(nam OBJECT ${NAM_SOURCES})
target_include_directories(nam SYSTEM PUBLIC NAM NAM/Dependencies/eigen NAM/Dependencies/nlohmann)
target_compile_definitions(nam PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_features(nam PUBLIC cxx_std_20)
target_compile_options(nam PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/W0;/bigobj,-w>)

# --- Offline effect checks ---
add_executable(FxRender tools/FxRender.cpp $<TARGET_OBJECTS:nam>)
target_link_libraries(FxRender PRIVATE FxCore nam rnnoise)
target_compile_options(FxRender PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/W4;/wd4100>)
daw_check(FxRender)

add_executable(TubeAmpCheck tools/TubeAmpCheck.cpp)
target_link_libraries(TubeAmpCheck PRIVATE FxCore)
daw_check(TubeAmpCheck)

# --- RNNoise (Xiph, BSD-3): the Denoiser's speech model, with its trained weights compiled in ---
file(GLOB RNNOISE_SOURCES libs/rnnoise/src/*.c)
list(FILTER RNNOISE_SOURCES EXCLUDE REGEX "(dump_features|write_weights)\\.c$")
add_library(rnnoise STATIC ${RNNOISE_SOURCES})
target_include_directories(rnnoise PUBLIC libs/rnnoise/include PRIVATE libs/rnnoise/src)
target_compile_definitions(rnnoise PRIVATE OPUS_X86_MAY_HAVE_SSE OPUS_X86_MAY_HAVE_SSE2)   # vec.h only has SIMD paths on x86
target_compile_options(rnnoise PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/W0,-w>)

add_executable(DenoiserCheck tools/DenoiserCheck.cpp)
target_link_libraries(DenoiserCheck PRIVATE FxCore rnnoise)
daw_check(DenoiserCheck)

# --- The effect plugins (VST3): each folder has its DSP (<Name>.h) and UI (Ui.cpp); FxPlugin.cpp is the JUCE part.
# daw_fx (<target> <name> <code> <width> <height> [SIDECHAIN] [DEFINES ...] [LINK ...] [SOURCES ...]) — called from the
# folder's CMakeLists. The bundle is copied to Builds/VST3/<name>.vst3. ---
function(daw_fx target name code width height)
    cmake_parse_arguments(FX "SIDECHAIN" "" "DEFINES;LINK;SOURCES" ${ARGN})

    juce_add_plugin(${target}
        PRODUCT_NAME "${name}"
        COMPANY_NAME "DarkRooms"
        PLUGIN_MANUFACTURER_CODE DkRm
        PLUGIN_CODE ${code}
        FORMATS VST3
        VST3_CATEGORIES Fx
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VERSION ${PROJECT_VERSION})
    target_sources(${target} PRIVATE "${DAW_PLUGINS}/Shared/FxPlugin.cpp" ${FX_SOURCES})
    target_compile_definitions(${target} PRIVATE ${DAW_FX_JUCE_DEFINITIONS} FX_WIDTH=${width} FX_HEIGHT=${height} ${FX_DEFINES})
    if(FX_SIDECHAIN)
        target_compile_definitions(${target} PRIVATE DAW_FX_SIDECHAIN)   # a mono sidechain input (ducking)
    endif()
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE FxCore ${FX_LINK} ${DAW_FX_JUCE_LIBRARIES})
    # NAM's model architectures register themselves through static objects nobody refers to: keep every object of the
    # plugin's code (a static library under JUCE) in the module
    if("nam" IN_LIST FX_LINK)
        if(MSVC)
            target_link_options(${target}_VST3 PRIVATE "/WHOLEARCHIVE:$<TARGET_FILE:${target}>")
        else()
            target_link_options(${target}_VST3 PRIVATE "LINKER:--whole-archive,$<TARGET_FILE:${target}>,--no-whole-archive")
        endif()
    endif()
    # Strict warnings for our sources only (the target also compiles JUCE's)
    set_source_files_properties("${DAW_PLUGINS}/Shared/FxPlugin.cpp" Ui.cpp TARGET_DIRECTORY ${target} PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/W4;/wd4100>")

    set_source_files_properties(${DAW_JUCE_MODULE_SOURCES} PROPERTIES HEADER_FILE_ONLY ON)   # FxJuce has them
    daw_bundle(${target} "${name}")
    block()   # <target>Shot: the editor drawn into a PNG (the manual's pictures); built on request only
        add_executable(${target}Shot EXCLUDE_FROM_ALL "${DAW_PLUGINS}/Shared/FxShot.cpp" "${DAW_PLUGINS}/Shared/FxPlugin.cpp" ${FX_SOURCES})
        target_compile_definitions(${target}Shot PRIVATE ${DAW_FX_JUCE_DEFINITIONS} JucePlugin_Name="${name}" FX_WIDTH=${width} FX_HEIGHT=${height} ${FX_DEFINES})
        target_compile_features(${target}Shot PRIVATE cxx_std_20)
        target_link_libraries(${target}Shot PRIVATE FxCore ${FX_LINK} ${DAW_FX_JUCE_LIBRARIES})
        daw_check(${target}Shot)
    endblock()
endfunction()

foreach(_dir NoiseGate Compressor Overdrive AmpSim TubeAmp CabSim Filter GraphicEQ Harmonizer Delay Reverb Shimmer Tuner
            BitCrusher Fuzz ParametricEQ Modulation Phaser Tremolo RingMod Limiter Multiband SpectraEQ Denoiser DeEsser
            Leveler Saturator Utility Meter PitchCorrection Doubler AutoWah MidSideEQ
            Clipper VocalRider Imager)
    add_subdirectory(${_dir})
endforeach()

# --- The small plugins with one soft window (Shared/Simple/Soft.h): <Folder>/Source/{Plugin,Processor,Editor}.cpp + Check.cpp (Bass, Piano: Plugin.cpp + Library.h) ---
function(daw_simple folder name code synth)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/Source/Processor.cpp")
        set(_sources ${folder}/Source/Processor.cpp ${folder}/Source/Editor.cpp)
    else()   # a sampler: the code is shared, what tells it apart is in its Source/Library.h
        set(_sources Shared/Simple/SamplerProcessor.cpp Shared/Simple/SamplerEditor.cpp)
    endif()
    add_library(${folder}Core STATIC ${_sources} "${_embed_out}")
    target_include_directories(${folder}Core PUBLIC Shared/Simple ${folder}/Source)
    target_compile_features(${folder}Core PUBLIC cxx_std_20)
    target_compile_definitions(${folder}Core PUBLIC ${DAW_FX_JUCE_DEFINITIONS} DB_VERSION="${REDWING_VERSION}" DG_VERSION="${REDWING_VERSION}")
    target_compile_options(${folder}Core PUBLIC $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_link_libraries(${folder}Core PUBLIC ${DAW_FX_JUCE_LIBRARIES})
    juce_add_plugin(${folder}
        PRODUCT_NAME "${name}"
        COMPANY_NAME "DarkRooms"
        PLUGIN_MANUFACTURER_CODE DkRm
        PLUGIN_CODE ${code}
        FORMATS VST3
        VST3_CATEGORIES ${ARGN}
        IS_SYNTH ${synth}
        NEEDS_MIDI_INPUT ${synth}
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VERSION ${PROJECT_VERSION})
    target_sources(${folder} PRIVATE ${folder}/Source/Plugin.cpp)
    target_link_libraries(${folder} PRIVATE ${folder}Core)
    # Bass, Guitar and Piano share class and function names (db::catalog, db::SamplerEditor...): hidden, so a plugin loaded
    # into the host after another one does not get the other one's catalog or vtables
    set_target_properties(${folder} ${folder}Core PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    daw_bundle(${folder} "${name}")
    add_executable(${folder}Check ${folder}/Check.cpp)
    target_link_libraries(${folder}Check PRIVATE ${folder}Core)
    daw_check(${folder}Check)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${folder}/Source/Processor.h")   # the editor drawn into a PNG (the manual's pictures): <Folder>Shot <out.png>
        add_executable(${folder}Shot Shared/Simple/Shot.cpp)
        target_compile_definitions(${folder}Shot PRIVATE SHOT_PROCESSOR=${folder}Processor)
        target_link_libraries(${folder}Shot PRIVATE ${folder}Core)
        daw_check(${folder}Shot)
    endif()
endfunction()

set_source_files_properties(${DAW_JUCE_MODULE_SOURCES} PROPERTIES HEADER_FILE_ONLY ON)   # FxJuce has them (the small plugins are made in this folder)
daw_simple(Bass "Bass" Bas1 TRUE Instrument Sampler)
daw_simple(Guitar "Guitar" Gtr1 TRUE Instrument Sampler)
daw_simple(Piano "Piano" Pno1 TRUE Instrument Sampler)
daw_simple(LoFi "Lo-Fi" Lof1 FALSE Fx)
daw_simple(TransientShaper "Transient Shaper" Trs1 FALSE Fx Dynamics)

add_subdirectory(Synth)
add_subdirectory(Drums)
add_subdirectory(Mastering)

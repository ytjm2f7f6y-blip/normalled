cmake_minimum_required(VERSION 3.22)

project(Normalled VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(NM_BUILD_PLUGIN "Build the plugin (downloads JUCE)" ON)
option(NM_BUILD_TESTS "Build the engine and plugin tests" ON)

# ---------------------------------------------------------------------------------------------
# The Mutable Instruments modules (MIT, third_party/eurorack), built as their own test builds
# build them: TEST leaves out the hardware drivers. Each module's resources.h defines the same
# table names, so each is wrapped in its own file (engine/nm_mi_*.cpp) and only nm_mi.h is shared.
file(GLOB_RECURSE NM_MI_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/eurorack/*.cc)
set(NM_MI_WRAPPERS
    engine/nm_mi_plaits.cpp engine/nm_mi_warps.cpp engine/nm_mi_rings.cpp
    engine/nm_mi_tides.cpp engine/nm_mi_clouds.cpp engine/nm_mi_marbles.cpp)
add_library(nm_mi OBJECT ${NM_MI_SOURCES} ${NM_MI_WRAPPERS})
target_include_directories(nm_mi PRIVATE third_party/eurorack engine)
target_compile_definitions(nm_mi PRIVATE TEST)
if(MSVC)
    target_compile_options(nm_mi PRIVATE /FIcstdio /w)
else()
    target_compile_options(nm_mi PRIVATE -include cstdio -w -O2)
endif()

# The engine: Normalled's own code (voices, routes, the filter, generate, motion, the texture's
# plumbing) around the modules.
add_library(nm_engine STATIC engine/nm_engine.cpp engine/nm_params.cpp $<TARGET_OBJECTS:nm_mi>)
target_include_directories(nm_engine PUBLIC engine)
if(NOT MSVC)
    target_compile_options(nm_engine PRIVATE -O2 -Wall -Wextra)
endif()

if(NM_BUILD_TESTS)
    enable_testing()
    add_executable(engine_tests tests/engine_tests.cpp)
    target_link_libraries(engine_tests PRIVATE nm_engine)
    add_test(NAME engine_tests COMMAND engine_tests)
endif()

if(NM_BUILD_PLUGIN)
    include(FetchContent)
    if(DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
        add_subdirectory($ENV{JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
    else()
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 9.0.4
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    # An Audio Unit instrument for Logic. (Elsewhere a VST3 is built, only so the code can be checked.)
    if(APPLE)
        set(NM_FORMATS AU)
    else()
        set(NM_FORMATS VST3)
    endif()

    juce_add_plugin(Normalled
        PRODUCT_NAME "Normalled"
        PLUGIN_NAME "Normalled"
        DESCRIPTION "Polyphonic modular voice"
        COMPANY_NAME "Rumpus Room Records"
        BUNDLE_ID com.rumpusroomrecords.normalled
        PLUGIN_MANUFACTURER_CODE SamP
        PLUGIN_CODE Nrmd
        FORMATS ${NM_FORMATS}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        VST3_CATEGORIES Instrument Synth)

    # The rendered panel and parts (art/ renders them into plugin/assets), and the fonts the
    # readouts use: Barlow Condensed and Barlow (SIL Open Font License, plugin/fonts).
    file(GLOB NM_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/plugin/assets/*)
    juce_add_binary_data(NormalledData SOURCES
        ${NM_ASSETS}
        plugin/fonts/BarlowCondensed-SemiBold.ttf
        plugin/fonts/Barlow-SemiBold.ttf)
    set_target_properties(NormalledData PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

    set(NM_PLUGIN_SOURCES plugin/PluginProcessor.cpp plugin/PluginEditor.cpp)
    set(NM_DEFINES JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_sources(Normalled PRIVATE ${NM_PLUGIN_SOURCES})
    target_include_directories(Normalled PRIVATE plugin)
    target_compile_definitions(Normalled PUBLIC ${NM_DEFINES})
    target_link_libraries(Normalled
        PRIVATE nm_engine NormalledData juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

    if(NM_BUILD_TESTS)
        # End to end: the real processor, run the way a host runs it.
        juce_add_console_app(plugin_selftest PRODUCT_NAME "plugin_selftest")
        target_sources(plugin_selftest PRIVATE tests/plugin_selftest.cpp ${NM_PLUGIN_SOURCES})
        target_include_directories(plugin_selftest PRIVATE plugin tests)
        target_compile_definitions(plugin_selftest PRIVATE ${NM_DEFINES} JucePlugin_VersionString="${PROJECT_VERSION}")
        target_link_libraries(plugin_selftest PRIVATE nm_engine NormalledData juce::juce_audio_utils juce::juce_recommended_config_flags)
        add_test(NAME plugin_selftest COMMAND plugin_selftest)

        # Renders the window to PNGs, for checking it without a host.
        juce_add_console_app(ui_snapshot PRODUCT_NAME "ui_snapshot")
        target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp ${NM_PLUGIN_SOURCES})
        target_include_directories(ui_snapshot PRIVATE plugin tests)
        target_compile_definitions(ui_snapshot PRIVATE ${NM_DEFINES} JucePlugin_VersionString="${PROJECT_VERSION}")
        target_link_libraries(ui_snapshot PRIVATE nm_engine NormalledData juce::juce_audio_utils juce::juce_recommended_config_flags)

        # Mac: the installed Audio Unit, hosted through Core Audio as Logic hosts it (run after installing).
        if(APPLE)
            juce_add_console_app(au_host PRODUCT_NAME "au_host")
            target_sources(au_host PRIVATE tests/au_host.cpp)
            target_compile_definitions(au_host PRIVATE JUCE_PLUGINHOST_AU=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
            target_link_libraries(au_host PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags "-framework CoreAudioKit")
        endif()
    endif()
endif()

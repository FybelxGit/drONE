cmake_minimum_required(VERSION 3.22)
project(drONE VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

# JUCE: local checkout (-DJUCE_DIR=/path/to/JUCE) or fetched from GitHub
include(FetchContent)
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# CLAP (Bitwig, Reaper, FL Studio 2024+, ...) through clap-juce-extensions.
# Local checkout: -DCLAP_JUCE_EXTENSIONS_DIR=/path, otherwise fetched from GitHub (with its clap submodules).
option(DRONE_CLAP "Build the CLAP versions" ON)
if(DRONE_CLAP AND MINGW)
    set(DRONE_CLAP OFF)   # the MinGW cross build stays VST3 only; the release build (MSVC) makes the CLAPs
endif()
if(DRONE_CLAP)
    if(DEFINED CLAP_JUCE_EXTENSIONS_DIR)
        add_subdirectory(${CLAP_JUCE_EXTENSIONS_DIR} clap-juce-extensions EXCLUDE_FROM_ALL)
    else()
        FetchContent_Declare(clap_juce_extensions
            GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
            GIT_TAG cacbc07d54a86f35c2c4430ab37cdb57b6b746da   # main, Dec 2026 (JUCE 8 support; the last tag 0.26.0 is from 2022)
            GIT_SUBMODULES_RECURSE ON)
        FetchContent_GetProperties(clap_juce_extensions)
        if(NOT clap_juce_extensions_POPULATED)
            FetchContent_Populate(clap_juce_extensions)
            add_subdirectory(${clap_juce_extensions_SOURCE_DIR} ${clap_juce_extensions_BINARY_DIR} EXCLUDE_FROM_ALL)
        endif()
    endif()
endif()

function(drone_clap target id)
    if(DRONE_CLAP)
        clap_juce_extensions_plugin(TARGET ${target}
            CLAP_ID "${id}"
            CLAP_FEATURES ${ARGN}
            CLAP_MANUAL_URL "https://github.com/FybelxGit/drONE"
            CLAP_SUPPORT_URL "https://github.com/FybelxGit/drONE/issues"
            CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE)
    endif()
endfunction()

set(DRONE_SHARED_SOURCES
    Source/shared/ProcessorBase.cpp
    Source/shared/PresetManager.cpp
    Source/shared/DroneLookAndFeel.cpp
    Source/shared/DroneEditor.cpp
    Source/shared/Displays.cpp
    Source/shared/Pages.cpp
    Source/shared/LiteEditor.cpp
    Source/shared/FileOps.cpp
    Source/shared/SeriesAssets.cpp
    Source/shared/SeriesArt.cpp
    Source/shared/InkPanels.cpp)
if(MINGW)
    list(APPEND DRONE_SHARED_SOURCES Source/shared/MinGWSupport.cpp)
endif()

set(DRONE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DRONE_FORMATS AU)
endif()

function(drone_configure target)
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(${target}
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

# cross builds (e.g. Windows from Linux with MinGW) cannot run the plug-in to write its VST3 moduleinfo
if(CMAKE_CROSSCOMPILING)
    set(DRONE_VST3_AUTO_MANIFEST FALSE)
else()
    set(DRONE_VST3_AUTO_MANIFEST TRUE)
endif()

# ---------------- artwork of the Ink and Mythic series (backgrounds + type faces) ----------------
file(GLOB DRONE_SERIES_ASSETS CONFIGURE_DEPENDS Source/series/assets/*.jpg Source/series/assets/*.ttf Source/series/assets/*.otf)
juce_add_binary_data(drone_series_data HEADER_NAME SeriesData.h NAMESPACE SeriesData SOURCES ${DRONE_SERIES_ASSETS})
set_target_properties(drone_series_data PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------- the plug-ins: three looks (series) x four plug-ins ----------------
# Analog keeps the codes and IDs of the original drONE plug-ins, so existing sessions open in drONE Analog.
# Series index: 0 Analog, 1 Ink, 2 Mythic.
set(DRONE_SERIES_ONLY "" CACHE STRING "Build only this series (Analog, Ink or Mythic; empty = all)")

function(drone_plugin target series_index product code bundle main is_synth midi_in vst3_cat au_type clap_id)
    juce_add_plugin(${target}
        COMPANY_NAME "drONE Audio"
        BUNDLE_ID "${bundle}"
        PLUGIN_MANUFACTURER_CODE DrnA
        PLUGIN_CODE ${code}
        FORMATS ${DRONE_FORMATS}
        PRODUCT_NAME "${product}"
        IS_SYNTH ${is_synth}
        NEEDS_MIDI_INPUT ${midi_in}
        NEEDS_MIDI_OUTPUT FALSE
        VST3_CATEGORIES ${vst3_cat}
        AU_MAIN_TYPE ${au_type}
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_AUTO_MANIFEST ${DRONE_VST3_AUTO_MANIFEST})
    target_sources(${target} PRIVATE ${main} ${DRONE_SHARED_SOURCES})
    target_compile_definitions(${target} PRIVATE DRONE_SERIES=${series_index})
    if(NOT series_index EQUAL 0)
        target_compile_definitions(${target} PRIVATE DRONE_SERIES_ASSETS=1)
        target_link_libraries(${target} PRIVATE drone_series_data)
    endif()
    drone_configure(${target})
    drone_clap(${target} "${clap_id}" ${ARGN})
endfunction()

function(drone_series name index prefix codes idsuffix)
    if(DRONE_SERIES_ONLY AND NOT DRONE_SERIES_ONLY STREQUAL name)
        return()
    endif()
    list(GET codes 0 cS)
    list(GET codes 1 cF)
    list(GET codes 2 cL)
    list(GET codes 3 cK)
    drone_plugin(${prefix} ${index} "drONE ${name}" ${cS} "com.droneaudio.drone${idsuffix}" Source/synth/SynthMain.cpp
                 TRUE TRUE "Instrument Synth" kAudioUnitType_MusicDevice "com.droneaudio.drone${idsuffix}" instrument synthesizer ambient stereo)
    drone_plugin(${prefix}_FX ${index} "drONE ${name} FX" ${cF} "com.droneaudio.dronefx${idsuffix}" Source/fx/FxMain.cpp
                 FALSE TRUE "Fx Reverb" kAudioUnitType_Effect "com.droneaudio.dronefx${idsuffix}" audio-effect reverb granular ambient stereo)
    drone_plugin(${prefix}_Lite ${index} "drONE ${name} Lite" ${cL} "com.droneaudio.dronelite${idsuffix}" Source/synth/SynthLiteMain.cpp
                 TRUE TRUE "Instrument Synth" kAudioUnitType_MusicDevice "com.droneaudio.dronelite${idsuffix}" instrument synthesizer ambient stereo)
    drone_plugin(${prefix}_FX_Lite ${index} "drONE ${name} FX Lite" ${cK} "com.droneaudio.dronefxlite${idsuffix}" Source/fx/FxLiteMain.cpp
                 FALSE FALSE "Fx Reverb" kAudioUnitType_Effect "com.droneaudio.dronefxlite${idsuffix}" audio-effect reverb ambient stereo)
endfunction()

drone_series(Analog 0 drONE        "DrnS;DrnF;DrnL;DrnK" "")
drone_series(Ink    1 drONE_Ink    "DrIS;DrIF;DrIL;DrIK" ".ink")
drone_series(Mythic 2 drONE_Mythic "DrMS;DrMF;DrML;DrMK" ".mythic")

# ---------------- CLAP host test: loads each .clap like a DAW and plays it ----------------
if(DRONE_CLAP)
    if(DEFINED CLAP_JUCE_EXTENSIONS_DIR)
        set(DRONE_CLAP_INCLUDE ${CLAP_JUCE_EXTENSIONS_DIR}/clap-libs/clap/include)
    else()
        set(DRONE_CLAP_INCLUDE ${clap_juce_extensions_SOURCE_DIR}/clap-libs/clap/include)
    endif()
    add_executable(drone_clap_test tools/clap_host_test.cpp)
    target_include_directories(drone_clap_test PRIVATE ${DRONE_CLAP_INCLUDE})
    target_link_libraries(drone_clap_test PRIVATE ${CMAKE_DL_LIBS})
endif()

# ---------------- offline preset / DSP test (no JUCE) ----------------
add_executable(drone_preset_tool tools/preset_tool.cpp)
target_include_directories(drone_preset_tool PRIVATE Source)

# ---------------- host test: loads the VST3s like a DAW (optional) ----------------
option(DRONE_BUILD_HOST_TEST "Build the VST3 host test" OFF)
if(DRONE_BUILD_HOST_TEST)
    juce_add_console_app(drone_host_test PRODUCT_NAME "drone_host_test")
    target_sources(drone_host_test PRIVATE tools/host_test.cpp $<$<BOOL:${MINGW}>:Source/shared/MinGWSupport.cpp>)
    target_compile_definitions(drone_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(drone_host_test PRIVATE juce::juce_audio_processors juce::juce_gui_basics
                          PUBLIC juce::juce_recommended_config_flags)
endif()
if(DRONE_BUILD_HOST_TEST)
    juce_add_console_app(drone_snapshot PRODUCT_NAME "drone_snapshot")
    target_sources(drone_snapshot PRIVATE tools/snapshot.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_snapshot PRIVATE Source)
    target_compile_definitions(drone_snapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp drone_series_data PUBLIC juce::juce_recommended_config_flags)
    target_compile_definitions(drone_snapshot PRIVATE DRONE_SERIES_ASSETS=1)
    juce_add_console_app(drone_tutorial PRODUCT_NAME "drone_tutorial")
    target_sources(drone_tutorial PRIVATE tools/tutorial.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_tutorial PRIVATE Source)
    target_compile_definitions(drone_tutorial PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_tutorial PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(drone_melodies PRODUCT_NAME "drone_melodies")
    target_sources(drone_melodies PRIVATE tools/melodies.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_melodies PRIVATE Source)
    target_compile_definitions(drone_melodies PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_melodies PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(drone_trailer PRODUCT_NAME "drone_trailer")
    target_sources(drone_trailer PRIVATE tools/trailer.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_trailer PRIVATE Source)
    target_compile_definitions(drone_trailer PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_trailer PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(drone_ink_demo PRODUCT_NAME "drone_ink_demo")
    target_sources(drone_ink_demo PRIVATE tools/ink_demo.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_ink_demo PRIVATE Source)
    target_compile_definitions(drone_ink_demo PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0 DRONE_SERIES_ASSETS=1)
    target_link_libraries(drone_ink_demo PRIVATE juce::juce_audio_utils juce::juce_dsp drone_series_data PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(drone_render PRODUCT_NAME "drone_render")
    target_sources(drone_render PRIVATE tools/render_wav.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_render PRIVATE Source)
    target_compile_definitions(drone_render PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_render PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
    juce_add_console_app(drone_fileops_test PRODUCT_NAME "drone_fileops_test")
    target_sources(drone_fileops_test PRIVATE tools/fileops_test.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_fileops_test PRIVATE Source)
    target_compile_definitions(drone_fileops_test PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_fileops_test PRIVATE juce::juce_audio_utils juce::juce_dsp drone_series_data PUBLIC juce::juce_recommended_config_flags)
    target_compile_definitions(drone_fileops_test PRIVATE DRONE_SERIES_ASSETS=1)
    juce_add_console_app(drone_viz2 PRODUCT_NAME "drone_viz2")
    target_sources(drone_viz2 PRIVATE tools/viz2.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_viz2 PRIVATE Source)
    target_compile_definitions(drone_viz2 PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_viz2 PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endif()

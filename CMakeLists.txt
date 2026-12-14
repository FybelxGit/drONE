cmake_minimum_required(VERSION 3.22)
project(drONE VERSION 1.1.0)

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

set(DRONE_SHARED_SOURCES
    Source/shared/ProcessorBase.cpp
    Source/shared/PresetManager.cpp
    Source/shared/DroneLookAndFeel.cpp
    Source/shared/DroneEditor.cpp
    Source/shared/Displays.cpp
    Source/shared/Pages.cpp
    Source/shared/LiteEditor.cpp)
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

# ---------------- drONE (instrument) ----------------
# cross builds (e.g. Windows from Linux with MinGW) cannot run the plug-in to write its VST3 moduleinfo
if(CMAKE_CROSSCOMPILING)
    set(DRONE_VST3_AUTO_MANIFEST FALSE)
else()
    set(DRONE_VST3_AUTO_MANIFEST TRUE)
endif()

juce_add_plugin(drONE
    COMPANY_NAME "drONE Audio"
    BUNDLE_ID "com.droneaudio.drone"
    PLUGIN_MANUFACTURER_CODE DrnA
    PLUGIN_CODE DrnS
    FORMATS ${DRONE_FORMATS}
    PRODUCT_NAME "drONE"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${DRONE_VST3_AUTO_MANIFEST})
target_sources(drONE PRIVATE Source/synth/SynthMain.cpp ${DRONE_SHARED_SOURCES})
drone_configure(drONE)

# ---------------- drONE FX (effect) ----------------
juce_add_plugin(drONE_FX
    COMPANY_NAME "drONE Audio"
    BUNDLE_ID "com.droneaudio.dronefx"
    PLUGIN_MANUFACTURER_CODE DrnA
    PLUGIN_CODE DrnF
    FORMATS ${DRONE_FORMATS}
    PRODUCT_NAME "drONE FX"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${DRONE_VST3_AUTO_MANIFEST})
target_sources(drONE_FX PRIVATE Source/fx/FxMain.cpp ${DRONE_SHARED_SOURCES})
drone_configure(drONE_FX)

# ---------------- drONE Lite / drONE FX Lite (one knob) ----------------
juce_add_plugin(drONE_Lite
    COMPANY_NAME "drONE Audio"
    BUNDLE_ID "com.droneaudio.dronelite"
    PLUGIN_MANUFACTURER_CODE DrnA
    PLUGIN_CODE DrnL
    FORMATS ${DRONE_FORMATS}
    PRODUCT_NAME "drONE Lite"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${DRONE_VST3_AUTO_MANIFEST})
target_sources(drONE_Lite PRIVATE Source/synth/SynthLiteMain.cpp ${DRONE_SHARED_SOURCES})
drone_configure(drONE_Lite)

juce_add_plugin(drONE_FX_Lite
    COMPANY_NAME "drONE Audio"
    BUNDLE_ID "com.droneaudio.dronefxlite"
    PLUGIN_MANUFACTURER_CODE DrnA
    PLUGIN_CODE DrnK
    FORMATS ${DRONE_FORMATS}
    PRODUCT_NAME "drONE FX Lite"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Reverb
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST ${DRONE_VST3_AUTO_MANIFEST})
target_sources(drONE_FX_Lite PRIVATE Source/fx/FxLiteMain.cpp ${DRONE_SHARED_SOURCES})
drone_configure(drONE_FX_Lite)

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
    target_link_libraries(drone_snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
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
    juce_add_console_app(drone_viz2 PRODUCT_NAME "drone_viz2")
    target_sources(drone_viz2 PRIVATE tools/viz2.cpp ${DRONE_SHARED_SOURCES})
    target_include_directories(drone_viz2 PRIVATE Source)
    target_compile_definitions(drone_viz2 PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="drONE" JucePlugin_Build_Standalone=0)
    target_link_libraries(drone_viz2 PRIVATE juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
endif()

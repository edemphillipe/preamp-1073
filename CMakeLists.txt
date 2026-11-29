cmake_minimum_required(VERSION 3.22)

# Universal Binary (Apple Silicon + Intel) by default on macOS.
# Must be set before project().
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(Ruby73 VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RUBY73_TOOLS "Build developer tools (DSP tests, UI snapshot)" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(RUBY73_FORMATS AU VST3 Standalone)
else()
    set(RUBY73_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Ruby73
    COMPANY_NAME            "Edem Audio"
    COMPANY_WEBSITE         "https://github.com/edemphillipe/preamp-1073"
    BUNDLE_ID               com.edemaudio.ruby73
    PLUGIN_MANUFACTURER_CODE Edem
    PLUGIN_CODE             Rb73
    PRODUCT_NAME            "Ruby 73"
    DESCRIPTION             "Class A mic preamp and EQ"
    FORMATS                 ${RUBY73_FORMATS}
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE            kAudioUnitType_Effect
    VST3_CATEGORIES         Fx EQ Distortion)

target_sources(Ruby73 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/LookAndFeel73.cpp
    Source/PresetManager.cpp)

# Photo-real UI images rendered with Blender (tools/render/render_assets.py)
juce_add_binary_data(Ruby73Assets SOURCES
    assets/knob_gain.png assets/knob_hpf.png assets/knob_silver.png assets/knob_ring.png
    assets/panel.png assets/fader.png assets/button_on.png assets/button_off.png)
set_target_properties(Ruby73Assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(Ruby73 PRIVATE Source)

target_compile_definitions(Ruby73 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Ruby73
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        Ruby73Assets
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(RUBY73_TOOLS)
    # Plain C++ DSP checks
    add_executable(Ruby73DspTests tests/dsp_tests.cpp)
    target_include_directories(Ruby73DspTests PRIVATE Source)

    # Renders the plugin window to a PNG (used to check the look without a DAW)
    juce_add_console_app(Ruby73Snapshot PRODUCT_NAME "Ruby73Snapshot")
    target_sources(Ruby73Snapshot PRIVATE tests/snapshot.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/LookAndFeel73.cpp Source/PresetManager.cpp)
    target_include_directories(Ruby73Snapshot PRIVATE Source)
    target_compile_definitions(Ruby73Snapshot PRIVATE JucePlugin_Name="Ruby 73" JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(Ruby73Snapshot PRIVATE Ruby73Assets juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()

cmake_minimum_required(VERSION 3.22)

project(LUMN VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(LUMN_BUILD_TESTS "Build the tests" ON)
option(LUMN_BUILD_PLUGIN "Build the plugin itself" ON)
set(JUCE_SOURCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout. Leave empty to download JUCE 8 automatically.")

if(JUCE_SOURCE_DIR)
    add_subdirectory(${JUCE_SOURCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(LUMN_DSP_SOURCES Source/dsp/Engine.cpp Source/dsp/Builtins.cpp)

if(LUMN_BUILD_PLUGIN)
    set(LUMN_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND LUMN_FORMATS AU)
    endif()

    # LUMN 0.4 is an instrument only: play it from a MIDI track. A new plugin code, so hosts see it as a new plugin
    # (sets made with the 0.3 effect or LUMN Instrument open with those missing).
    juce_add_plugin(LUMN
        PRODUCT_NAME "LUMN"
        COMPANY_NAME "McEastlandAudio"
        BUNDLE_ID com.mceastlandaudio.lumn
        PLUGIN_MANUFACTURER_CODE McEm
        PLUGIN_CODE Lum4
        FORMATS ${LUMN_FORMATS}
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Instrument Synth
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        ICON_BIG Resources/icon/LUMN-icon-1024.png
        ICON_SMALL Resources/icon/LUMN-icon-256.png
        COPY_PLUGIN_AFTER_BUILD FALSE)

    # Inter typeface (SIL Open Font License, see Resources/fonts/OFL.txt), embedded so LUMN looks the same on every computer.
    juce_add_binary_data(LumnFonts SOURCES
        Resources/fonts/Inter-Light.otf
        Resources/fonts/Inter-Regular.otf
        Resources/fonts/Inter-Medium.otf
        Resources/fonts/Inter-Bold.otf
        Resources/fonts/Inter-ExtraBold.otf
        Resources/fonts/InterDisplay-Black.otf)

    foreach(target LUMN)
        target_sources(${target} PRIVATE
            ${LUMN_DSP_SOURCES}
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Source/gui/LumnLookAndFeel.cpp
            Source/gui/Widgets.cpp
            Source/gui/Display.cpp
            Source/gui/AboutSplash.cpp
            Source/gui/Panels.cpp
            Source/gui/PresetBar.cpp
            Source/gui/Shaping.cpp
            Source/gui/DragOut.cpp)

        target_include_directories(${target} PRIVATE Source)

        target_compile_definitions(${target} PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0)

        target_link_libraries(${target}
            PRIVATE
                LumnFonts
                juce::juce_audio_utils
                juce::juce_audio_formats
                juce::juce_dsp
            PUBLIC
                juce::juce_recommended_config_flags
                juce::juce_recommended_lto_flags
                juce::juce_recommended_warning_flags)
    endforeach()
endif()

if(LUMN_BUILD_TESTS)
    enable_testing()
    juce_add_console_app(LumnDspTests PRODUCT_NAME "LumnDspTests")
    target_sources(LumnDspTests PRIVATE Tests/DspTests.cpp ${LUMN_DSP_SOURCES})
    target_include_directories(LumnDspTests PRIVATE Source)
    target_compile_definitions(LumnDspTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(LumnDspTests PRIVATE juce::juce_audio_basics juce::juce_dsp
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_test(NAME LumnDspTests COMMAND LumnDspTests)

    if(LUMN_BUILD_PLUGIN)
        # Loads the built VST3 the way a DAW does (scan, instantiate, process, automate, save/restore, open editor).
        juce_add_console_app(LumnHostTest PRODUCT_NAME "LumnHostTest")
        target_sources(LumnHostTest PRIVATE Tests/HostTest.cpp)
        target_include_directories(LumnHostTest PRIVATE Source)
        target_compile_definitions(LumnHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(LumnHostTest PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
            juce::juce_recommended_config_flags)

        # Drives LUMN's own processor directly: loading and clearing a sound, undo, and saving it with the set.
        juce_add_console_app(LumnStateTests PRODUCT_NAME "LumnStateTests")
        target_sources(LumnStateTests PRIVATE Tests/StateTests.cpp)
        # it builds with the plugin's own settings and links its compiled code, so JUCE isn't compiled twice
        target_include_directories(LumnStateTests PRIVATE Source $<TARGET_PROPERTY:LUMN,INCLUDE_DIRECTORIES>)
        target_compile_definitions(LumnStateTests PRIVATE $<TARGET_PROPERTY:LUMN,COMPILE_DEFINITIONS>)
        target_link_libraries(LumnStateTests PRIVATE LUMN juce::juce_recommended_config_flags)
        add_test(NAME LumnStateTests COMMAND LumnStateTests)

        # Renders demos of factory presets to WAV, to listen before installing (not shipped).
        juce_add_console_app(LumnRender PRODUCT_NAME "LumnRender")
        target_sources(LumnRender PRIVATE Tests/Render.cpp)
        target_include_directories(LumnRender PRIVATE Source $<TARGET_PROPERTY:LUMN,INCLUDE_DIRECTORIES>)
        target_compile_definitions(LumnRender PRIVATE $<TARGET_PROPERTY:LUMN,COMPILE_DEFINITIONS>)
        target_link_libraries(LumnRender PRIVATE LUMN juce::juce_recommended_config_flags)

        # Opens LUMN in a window playing a sound through it, to look at the screen without a DAW.
        juce_add_console_app(LumnUiPreview PRODUCT_NAME "LumnUiPreview")
        target_sources(LumnUiPreview PRIVATE Tests/UiPreview.cpp)
        target_compile_definitions(LumnUiPreview PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
        target_link_libraries(LumnUiPreview PRIVATE juce::juce_audio_processors juce::juce_gui_basics
            juce::juce_recommended_config_flags)
    endif()
endif()

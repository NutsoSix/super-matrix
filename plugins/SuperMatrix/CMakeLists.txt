# SuperMatrix v0.4.0 - 32-voice Oberheim-style polysynth: Matrix-6/1000 voice
# plus Matrix-12/Xpander extensions (15-mode VCF, 5 ENV, 5 LFO, 20 mod paths),
# loads Matrix-6/6R/1000 and Matrix-12/Xpander SysEx (.syx / .mid).

if(WIN32)
    set(PLUGIN_FORMATS VST3 Standalone)
    set(NEEDS_WEBVIEW2 FALSE)
elseif(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
    set(NEEDS_WEBVIEW2 FALSE)
    set(AU_MAIN_TYPE kAudioUnitType_Synthesizer)
elseif(UNIX)
    set(PLUGIN_FORMATS VST3 LV2 Standalone)
    set(NEEDS_WEBVIEW2 FALSE)
    set(LV2_URI "https://github.com/NutsoSix/super-matrix")
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

message(STATUS "SuperMatrix: Building for ${PLUGIN_FORMATS}")

juce_add_plugin(SuperMatrix
    COMPANY_NAME "NutsoSix"
    PLUGIN_MANUFACTURER_CODE Noiz
    PLUGIN_CODE Smx1
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "SuperMatrix"
    VERSION 0.4.0
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon_small.png"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_WEBVIEW2 ${NEEDS_WEBVIEW2}
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE ${AU_MAIN_TYPE}
    LV2URI ${LV2_URI}
)

target_sources(SuperMatrix
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/SmxParams.h
        Source/SmxEngine.h
        Source/SmxSysex.h
        Source/SmxLibrary.h
        Source/ui/SmxWidgets.h
)

target_include_directories(SuperMatrix
    PRIVATE
        Source
)

target_link_libraries(SuperMatrix
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

target_compile_definitions(SuperMatrix
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        _USE_MATH_DEFINES=1
)

# Fine velocity and per-note expression in the VST3 (Source/midi2).
include("${CMAKE_CURRENT_SOURCE_DIR}/Source/midi2/Midi2.cmake")
notedetail_enable(SuperMatrix)

if(WIN32)
    # ASIO in the standalone's device list (JUCE 9 ships the IASIO headers).
    target_compile_definitions(SuperMatrix PUBLIC JUCE_ASIO=1)
endif()

# Standalone: own application class (ASIO first, MIDI inputs on, device errors
# reported), see Source/standalone/SuperMatrixStandaloneApp.cpp.
if(TARGET SuperMatrix_Standalone)
    target_compile_definitions(SuperMatrix PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
    target_sources(SuperMatrix_Standalone PRIVATE Source/standalone/SuperMatrixStandaloneApp.cpp)
endif()

if(APPLE)
    target_compile_definitions(SuperMatrix PUBLIC JUCE_USE_CURL=0)
endif()

if(UNIX AND NOT APPLE)
    target_compile_definitions(SuperMatrix PUBLIC JUCE_USE_CURL=0 JUCE_JACK=1)
endif()

# ---------------------------------------------------------------------------
#  Tests (opt-in): -DSUPERMATRIX_BUILD_TESTS=ON  ->  SuperMatrixTests.exe
#  SuperMatrixTests.exe [--snapshot out.png]
# ---------------------------------------------------------------------------
option(SUPERMATRIX_BUILD_TESTS "Build the Super Matrix tests" OFF)
if(SUPERMATRIX_BUILD_TESTS)
    juce_add_console_app(SuperMatrixTests PRODUCT_NAME "SuperMatrixTests")
    target_sources(SuperMatrixTests PRIVATE
        Tests/SuperMatrixTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(SuperMatrixTests PRIVATE Source)
    target_compile_definitions(SuperMatrixTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 _USE_MATH_DEFINES=1
        JucePlugin_Name="SuperMatrix" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(SuperMatrixTests PRIVATE
        juce::juce_audio_basics juce::juce_audio_devices juce::juce_audio_formats
        juce::juce_audio_processors juce::juce_audio_utils juce::juce_core
        juce::juce_data_structures juce::juce_dsp juce::juce_events
        juce::juce_graphics juce::juce_gui_basics juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

if(WIN32 AND SUPERMATRIX_BUILD_TESTS)
    # the real editor in a plain window, driven by Tests/ui_files_test.mjs
    juce_add_console_app(SuperMatrixUiHost PRODUCT_NAME "SuperMatrixUiHost")
    target_sources(SuperMatrixUiHost PRIVATE Tests/SuperMatrixUiHost.cpp)
    target_compile_features(SuperMatrixUiHost PRIVATE cxx_std_20)
    target_include_directories(SuperMatrixUiHost PRIVATE $<TARGET_PROPERTY:SuperMatrix,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SuperMatrixUiHost PRIVATE $<TARGET_PROPERTY:SuperMatrix,COMPILE_DEFINITIONS>)
    target_link_libraries(SuperMatrixUiHost PRIVATE SuperMatrix)
endif()

if(WIN32 AND SUPERMATRIX_BUILD_TESTS)
    # loads the built .vst3 through the VST3 interfaces (fine velocity, note expression)
    notedetail_add_test(SuperMatrixVst3NoteTest)
endif()

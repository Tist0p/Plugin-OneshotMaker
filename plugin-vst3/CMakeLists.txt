cmake_minimum_required(VERSION 3.22)
project(OneShotForge VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(
    shine
    GIT_REPOSITORY https://github.com/toots/shine.git
    GIT_TAG 1fbbe00843feece1166cc06b6599b91c5401edfa
)
FetchContent_GetProperties(shine)
if(NOT shine_POPULATED)
    FetchContent_Populate(shine)
endif()

file(GLOB SHINE_SOURCES "${shine_SOURCE_DIR}/src/lib/*.c")
add_library(shine_mp3 STATIC ${SHINE_SOURCES})
target_include_directories(shine_mp3 PUBLIC "${shine_SOURCE_DIR}/src/lib")
set_target_properties(shine_mp3 PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(ONNXRUNTIME_ROOT "" CACHE PATH "Path to ONNX Runtime root folder")

juce_add_plugin(OneShotForge
    COMPANY_NAME "OneShotForge"
    PLUGIN_MANUFACTURER_CODE OsFg
    PLUGIN_CODE OsK1
    FORMATS VST3 Standalone
    PRODUCT_NAME "OneShot Forge"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE
)

target_sources(OneShotForge
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/StudioLookAndFeel.cpp
        Source/StudioLookAndFeel.h
        Source/WaveformComponent.cpp
        Source/WaveformComponent.h
        Source/OnnxAudioEngine.cpp
        Source/OnnxAudioEngine.h
        Source/PromptConditioner.cpp
        Source/PromptConditioner.h
        Source/SampleHistory.cpp
        Source/SampleHistory.h
        Source/FeedbackStore.cpp
        Source/FeedbackStore.h
)

target_compile_definitions(OneShotForge
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

if(ONNXRUNTIME_ROOT)
    target_compile_definitions(OneShotForge PRIVATE HAS_ONNXRUNTIME=1)
    target_include_directories(OneShotForge SYSTEM PRIVATE "${ONNXRUNTIME_ROOT}/include")
    target_link_directories(OneShotForge PUBLIC "${ONNXRUNTIME_ROOT}/lib")
    target_link_libraries(OneShotForge PUBLIC onnxruntime)
    if(UNIX AND NOT APPLE)
        target_link_options(OneShotForge PUBLIC "LINKER:-rpath,${ONNXRUNTIME_ROOT}/lib")
    endif()
endif()

target_link_libraries(OneShotForge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
        shine_mp3
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# CTest : tests unitaires du moteur C++ (PromptConditioner + OnnxAudioEngine)
enable_testing()
juce_add_console_app(OneShotForgeTests PRODUCT_NAME "OneShotForgeTests")
target_sources(OneShotForgeTests
    PRIVATE
        Tests/EngineTests.cpp
        Source/OnnxAudioEngine.cpp
        Source/OnnxAudioEngine.h
        Source/PromptConditioner.cpp
        Source/PromptConditioner.h
        Source/SampleHistory.cpp
        Source/SampleHistory.h
        Source/FeedbackStore.cpp
        Source/FeedbackStore.h
)
target_compile_definitions(OneShotForgeTests
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)
if(ONNXRUNTIME_ROOT)
    target_compile_definitions(OneShotForgeTests PRIVATE HAS_ONNXRUNTIME=1)
    target_include_directories(OneShotForgeTests SYSTEM PRIVATE "${ONNXRUNTIME_ROOT}/include")
    target_link_directories(OneShotForgeTests PRIVATE "${ONNXRUNTIME_ROOT}/lib")
    target_link_libraries(OneShotForgeTests PRIVATE onnxruntime)
    if(UNIX AND NOT APPLE)
        target_link_options(OneShotForgeTests PRIVATE "LINKER:-rpath,${ONNXRUNTIME_ROOT}/lib")
    endif()
endif()
target_link_libraries(OneShotForgeTests
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_basics
        juce::juce_dsp
        juce::juce_core
        shine_mp3
)
add_test(NAME EngineTests COMMAND OneShotForgeTests)

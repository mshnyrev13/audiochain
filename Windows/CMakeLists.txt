cmake_minimum_required(VERSION 3.22)
project(AudioChainWindows VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
include(CTest)
add_library(AudioChainDocument STATIC Source/GraphDocument.cpp)
target_include_directories(AudioChainDocument PUBLIC Source)
if(MSVC)
    target_compile_options(AudioChainDocument PRIVATE /utf-8)
endif()
add_executable(AudioChainGraphTests Tests/GraphTests.cpp)
target_link_libraries(AudioChainGraphTests PRIVATE AudioChainDocument)
if(MSVC)
    target_compile_options(AudioChainGraphTests PRIVATE /utf-8)
endif()
add_test(NAME graph COMMAND AudioChainGraphTests)
option(AUDIOCHAIN_DOCUMENT_ONLY "Build portable graph tests without JUCE" OFF)
if(AUDIOCHAIN_DOCUMENT_ONLY)
    return()
endif()
set(AUDIOCHAIN_JUCE_SOURCE "" CACHE PATH "Existing JUCE 9.0.7 checkout; otherwise fetch pinned commit")
if(AUDIOCHAIN_JUCE_SOURCE)
    add_subdirectory("${AUDIOCHAIN_JUCE_SOURCE}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a GIT_SHALLOW FALSE)
    FetchContent_MakeAvailable(JUCE)
endif()
juce_add_gui_app(AudioChain
    PRODUCT_NAME "AudioChain" COMPANY_NAME "AudioChain"
    VERSION 0.1.0 BUNDLE_ID "local.AudioChain.Windows"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/AudioChainIcon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "AudioChain processes your selected audio input through the plugin graph.")
target_sources(AudioChain PRIVATE Source/Main.cpp Source/MainComponent.cpp Source/AudioEngine.cpp Source/SessionIO.cpp)
target_link_libraries(AudioChain PRIVATE AudioChainDocument juce::juce_audio_utils
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
target_compile_definitions(AudioChain PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=0 JUCE_PLUGINHOST_VST=0 JUCE_ASIO=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:AudioChain,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:AudioChain,JUCE_VERSION>"
    AUDIOCHAIN_WINDOWS_PREVIEW=1)
if(MSVC)
    target_compile_options(AudioChain PRIVATE /utf-8)
endif()
add_test(NAME engine_session COMMAND AudioChain --self-test --report-output "${CMAKE_BINARY_DIR}/self-test.json")
set_tests_properties(engine_session PROPERTIES TIMEOUT 60)
option(AUDIOCHAIN_BUILD_TEST_PLUGIN "Build a VST3 binary fixture for interoperability tests" ON)
if(AUDIOCHAIN_BUILD_TEST_PLUGIN)
    juce_add_plugin(AudioChainTestGain COMPANY_NAME "AudioChain" PLUGIN_MANUFACTURER_CODE AuCh
        PLUGIN_CODE Tg01 FORMATS VST3 PRODUCT_NAME "AudioChainTestGain" COPY_PLUGIN_AFTER_BUILD FALSE
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE VST3_CATEGORIES Fx)
    target_sources(AudioChainTestGain PRIVATE Tests/GainPlugin.cpp)
    target_compile_definitions(AudioChainTestGain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(AudioChainTestGain PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
    add_test(NAME vst3_host COMMAND AudioChain --vst3-self-test "${CMAKE_CURRENT_BINARY_DIR}/AudioChainTestGain_artefacts/$<CONFIG>/VST3/AudioChainTestGain.vst3" --report-output "${CMAKE_BINARY_DIR}/vst3-test.json")
    set_tests_properties(vst3_host PROPERTIES TIMEOUT 60)
endif()

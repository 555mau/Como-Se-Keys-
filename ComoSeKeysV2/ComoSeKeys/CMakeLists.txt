cmake_minimum_required(VERSION 3.22)
project(ComoSeKeys VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(CSK
    PRODUCT_NAME "Como Se Keys"
    COMPANY_NAME "BbyTeared Tech"
    BUNDLE_ID com.bbytearedtech.comosekeys
    PLUGIN_MANUFACTURER_CODE Bbyt
    PLUGIN_CODE Csky
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Piano
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(CSKAssets SOURCES Assets/background.png Assets/intro.wav
    Assets/keys1.wav Assets/keys2.wav Assets/keys3.wav Assets/keys4.wav Assets/keys5.wav Assets/keys6.wav Assets/keys7.wav)
target_sources(CSK PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(CSK PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(CSK
    PRIVATE CSKAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

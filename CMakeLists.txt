cmake_minimum_required(VERSION 3.22)
project(Aether8 VERSION 0.1.0) # Aether8 は開発の名前。製品名は Aether-8（PRODUCT_NAME）

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(external/JUCE)

juce_add_plugin(Aether8
    COMPANY_NAME "Etudes ouvertes" # DAW が化けないよう、アクセントなしの英字（AD-6・BZ-16 と同じ）
    BUNDLE_ID "com.etudesouvertes.Aether8"
    PLUGIN_MANUFACTURER_CODE Tyos # Études ouvertes の作品で共通
    PLUGIN_CODE Ae8s
    FORMATS VST3 Standalone
    PRODUCT_NAME "Aether-8" # DAW では「Aether-8 (Etudes ouvertes)」と出る
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    # Standalone のアイコン（Études ouvertes のロゴ。Resources/Icons/README.md）
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Resources/Icons/etudesouvertes-dark.svg")

# About の画面のロゴ（今は未使用。About を作るときに使う）
juce_add_binary_data(Aether8Brand
    HEADER_NAME BrandData.h
    NAMESPACE BrandData
    SOURCES Resources/Icons/etudesouvertes-mark-white.svg)
target_link_libraries(Aether8 PUBLIC Aether8Brand)

target_sources(Aether8
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

target_include_directories(Aether8 PRIVATE Source)

# JUCE に入っている音声ファイルと画像の読み書きのうち、使わないもの（FLAC・Ogg Vorbis・Opus・MP3・WebP など）は外す。
target_compile_definitions(Aether8
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0
        JUCE_USE_OPUS=0
        JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_USE_WINDOWS_MEDIA_FORMAT=0
        JUCE_USE_WEBP=0)

if(MSVC)
    target_compile_options(Aether8 PRIVATE /utf-8)
endif()

target_link_libraries(Aether8
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# 音源の単体テスト（JUCE を使わない）。NaN・クリップ・速度を確かめる
add_executable(Aether8EngineTest tests/EngineTest.cpp)
target_include_directories(Aether8EngineTest PRIVATE Source)
if(MSVC)
    target_compile_options(Aether8EngineTest PRIVATE /utf-8)
endif()

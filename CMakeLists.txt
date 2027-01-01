cmake_minimum_required(VERSION 3.22)
project(DF8 VERSION 1.1.1) # 製品名は DF-8（PRODUCT_NAME）。旧仮称は Aether-8

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Visual C++ のランタイムを中に組み込む（MSVCP140.dll などが入っていない PC でも動くように）。JUCE より先に決める
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_subdirectory(external/JUCE)

juce_add_plugin(DF8
    COMPANY_NAME "Etudes ouvertes" # DAW が化けないよう、アクセントなしの英字（AD-6・BZ-16 と同じ）
    BUNDLE_ID "com.etudesouvertes.DF8"
    PLUGIN_MANUFACTURER_CODE Tyos # Études ouvertes の作品で共通
    PLUGIN_CODE Ae8s # 旧仮称 Aether-8 のときのまま（変えると、保存したプロジェクトが別のプラグインとして扱われる）
    FORMATS VST3 Standalone
    PRODUCT_NAME "DF-8" # DAW では「DF-8 (Etudes ouvertes)」と出る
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

# About の画面のロゴ
juce_add_binary_data(DF8Brand
    HEADER_NAME BrandData.h
    NAMESPACE BrandData
    SOURCES Resources/Icons/etudesouvertes-mark-white.svg)
target_link_libraries(DF8 PUBLIC DF8Brand)

target_sources(DF8
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

target_include_directories(DF8 PRIVATE Source)

# JUCE に入っている音声ファイルと画像の読み書きのうち、使わないもの（FLAC・Ogg Vorbis・Opus・MP3・WebP など）は外す。
target_compile_definitions(DF8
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
    target_compile_options(DF8 PRIVATE /utf-8)
endif()

# 同梱の音色（Voices/Factory/*.df8）をプラグインに埋め込む。起動時に Documents の Voices\Factory へ書き出す（AD-6 と同じ）
file(GLOB DF8_FACTORY_VOICES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Voices/Factory/*.df8")
if(DF8_FACTORY_VOICES)
    juce_add_binary_data(DF8FactoryVoices
        HEADER_NAME FactoryVoicesData.h
        NAMESPACE FactoryVoicesData
        SOURCES ${DF8_FACTORY_VOICES})
    target_link_libraries(DF8 PUBLIC DF8FactoryVoices)
    target_compile_definitions(DF8 PUBLIC DF8_HAS_FACTORY_VOICES=1)
endif()

target_link_libraries(DF8
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# 音源の単体テスト（JUCE を使わない）。NaN・クリップ・速度を確かめる
add_executable(DF8EngineTest tests/EngineTest.cpp)
target_include_directories(DF8EngineTest PRIVATE Source)
if(MSVC)
    target_compile_options(DF8EngineTest PRIVATE /utf-8)
endif()

# 音色のライブラリーの検査（ファイル形式・保存と読み込み・元に戻す・一覧・整理・同梱の音色）。
# 一時フォルダーだけを使い、本物の Documents と settings.json には書き込まない
add_executable(DF8LibraryTest tests/LibraryTest.cpp)
target_include_directories(DF8LibraryTest PRIVATE Source)
target_link_libraries(DF8LibraryTest PRIVATE DF8 juce::juce_audio_formats)  # AD-6 の DiapasonRender と同じつなぎ方
if(MSVC)
    target_compile_options(DF8LibraryTest PRIVATE /utf-8)
endif()

# 音を作る処理の中でメモリを確保・解放しないことの検査
add_executable(DF8RealtimeTest tests/RealtimeTest.cpp tests/AllocationWatch.cpp)
target_include_directories(DF8RealtimeTest PRIVATE Source)
target_link_libraries(DF8RealtimeTest PRIVATE DF8 juce::juce_audio_formats)
if(MSVC)
    target_compile_options(DF8RealtimeTest PRIVATE /utf-8 /Zi)
    target_link_options(DF8RealtimeTest PRIVATE /DEBUG /OPT:REF /OPT:ICF)  # 見つけた場所を関数の名前で出すため
endif()

# 紹介動画の書き出し（台本どおりに本物の音源と画面で鳴らし、コマの画像と音を書き出す）。tools/make_promo.py から使う
add_executable(DF8PromoRender tools/PromoRender.cpp)
target_include_directories(DF8PromoRender PRIVATE Source)
target_link_libraries(DF8PromoRender PRIVATE DF8 juce::juce_audio_formats)
if(MSVC)
    target_compile_options(DF8PromoRender PRIVATE /utf-8)
endif()

# マニュアルの図とパラメーターの一覧（docs/manual/images と params.tsv）を、本物の画面から作る
add_executable(DF8ManualShots tools/ManualShots.cpp)
target_include_directories(DF8ManualShots PRIVATE Source)
target_link_libraries(DF8ManualShots PRIVATE DF8 juce::juce_audio_formats)
if(MSVC)
    target_compile_options(DF8ManualShots PRIVATE /utf-8)
endif()

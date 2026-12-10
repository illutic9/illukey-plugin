cmake_minimum_required(VERSION 3.22)

project(ILLUKEY VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS")
    # Mặc định Apple Silicon; CI có thể truyền "arm64;x86_64" để ra Universal
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)
    endif()
endif()

option(ILLUKEY_BUILD_TOOLS "Build dev tools (UI snapshot / engine test)" OFF)
option(ILLUKEY_STANDALONE "Also build the Standalone app (dev)" OFF)

# ---- JUCE: dùng bản trong external/JUCE nếu có, không thì tải về ----
set(ILLUKEY_JUCE_TAG "8.0.4")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt")
    add_subdirectory(external/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${ILLUKEY_JUCE_TAG}
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(ILLUKEY_FORMATS VST3)
if(APPLE)
    list(APPEND ILLUKEY_FORMATS AU)
endif()
if(ILLUKEY_STANDALONE)
    list(APPEND ILLUKEY_FORMATS Standalone)
endif()

juce_add_plugin(ILLUKEY
    PRODUCT_NAME                "ILLUKEY"
    COMPANY_NAME                "blf.illutic"
    COMPANY_WEBSITE             "https://www.instagram.com/blf.illutic/"
    BUNDLE_ID                   "com.blfillutic.illukey"
    PLUGIN_MANUFACTURER_CODE    Blfi
    PLUGIN_CODE                 Ilky
    FORMATS                     ${ILLUKEY_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Tools
    AU_MAIN_TYPE                kAudioUnitType_Effect
    DESCRIPTION                 "YouTube -> FL, BPM/Key finder (pass-through)"
    HARDENED_RUNTIME_ENABLED    FALSE)

juce_add_binary_data(ILLUKEYAssets
    NAMESPACE IllukeyAssets
    SOURCES
        assets/fonts/PressStart2P-Regular.ttf
        assets/fonts/VT323-Regular.ttf
        assets/donate_qr.png)

set(ILLUKEY_CORE_SOURCES
    source/core/FileTags.cpp
    source/core/Engine.cpp
    source/core/UpdateChecker.cpp
    source/core/AppModel.cpp
    source/ui/PixelGfx.cpp
    source/ui/Mascot.cpp
    source/ui/Widgets.cpp
    source/ui/Inventory.cpp
    source/ui/KeyShiftPanel.cpp
    source/ui/StatusBox.cpp
    source/ui/Overlays.cpp
    source/ui/SystemBlip.cpp
    source/PluginEditor.cpp
    source/PluginProcessor.cpp)

if(APPLE)
    list(APPEND ILLUKEY_CORE_SOURCES source/ui/SystemBlipMac.mm)
endif()

target_sources(ILLUKEY PRIVATE ${ILLUKEY_CORE_SOURCES})
target_include_directories(ILLUKEY PRIVATE source)

set(ILLUKEY_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DIRECT2D=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    ILLUKEY_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(ILLUKEY PUBLIC ${ILLUKEY_DEFS})

target_link_libraries(ILLUKEY
    PRIVATE
        ILLUKEYAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(ILLUKEY PRIVATE winmm)
    if(MSVC)
        target_compile_options(ILLUKEY PRIVATE /utf-8)
    endif()
endif()

# ---- Công cụ dev: chụp UI ra PNG + chạy engine qua code C++ thật ----
if(ILLUKEY_BUILD_TOOLS)
    juce_add_console_app(illukey_devtool PRODUCT_NAME "illukey_devtool")
    target_sources(illukey_devtool PRIVATE ${ILLUKEY_CORE_SOURCES} tools/DevTool.cpp)
    target_include_directories(illukey_devtool PRIVATE source)
    target_compile_definitions(illukey_devtool PRIVATE ${ILLUKEY_DEFS} JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(illukey_devtool PRIVATE
        ILLUKEYAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
        juce::juce_cryptography
        juce::juce_recommended_config_flags)
endif()

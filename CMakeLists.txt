# P0RT4L - the swtdr34mz plugin hub (install, update and remove the plugins), with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DP0RT4L_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version is the one in VERSION (the release, the file names and the window all say the same)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" P0RT4L_VERSION)
string(STRIP "${P0RT4L_VERSION}" P0RT4L_VERSION)

project(P0RT4L VERSION ${P0RT4L_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(P0RT4L_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(P0RT4L_JUCE_DIR)
    add_subdirectory(${P0RT4L_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

# a build without the internet libraries and X extensions (only for a quick local test)
option(P0RT4L_LOCAL_TEST "build without libcurl and the X extensions" OFF)

set(P0RT4L_DEFS
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    P0RT4L_VERSION_STRING="${P0RT4L_VERSION}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT P0RT4L_LOCAL_TEST)
    list(APPEND P0RT4L_DEFS JUCE_USE_CURL=1 JUCE_LOAD_CURL_SYMBOLS_LAZILY=1)
else()
    list(APPEND P0RT4L_DEFS JUCE_USE_CURL=0)
endif()
if(P0RT4L_LOCAL_TEST)
    list(APPEND P0RT4L_DEFS JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XRENDER=0)
endif()

juce_add_binary_data(P0RT4LData SOURCES
    fonts/SpaceGrotesk-Regular.ttf
    fonts/SpaceGrotesk-Medium.ttf
    fonts/SpaceGrotesk-Bold.ttf
    fonts/JetBrainsMono-Regular.ttf
    fonts/JetBrainsMono-Bold.ttf
    fonts/JetBrainsMono-ExtraBold.ttf
    res/logo.png
    res/icon.png)

# the part that knows the list, the folders and the archives - no windows (the tests use it too)
set(P0RT4L_CORE src/Catalog.cpp src/Installer.cpp src/Watch.cpp)

juce_add_gui_app(P0RT4L
    PRODUCT_NAME "P0RT4L"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.p0rt4l"
    VERSION ${P0RT4L_VERSION}
    ICON_BIG res/icon.png
    MICROPHONE_PERMISSION_ENABLED FALSE)

target_sources(P0RT4L PRIVATE
    src/Main.cpp
    src/MainComponent.cpp
    src/Look.cpp
    src/SelfUpdate.cpp
    src/Notes.cpp
    src/Tray.cpp
    ${P0RT4L_CORE})
target_include_directories(P0RT4L PRIVATE src)
target_compile_definitions(P0RT4L PRIVATE ${P0RT4L_DEFS})
target_link_libraries(P0RT4L PRIVATE
    P0RT4LData
    juce::juce_gui_extra
    juce::juce_cryptography
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# the tests: a list with plugins in made-up archives, installed, found, updated and removed in a made-up home
option(P0RT4L_TESTS "build the installer tests" ON)
if(P0RT4L_TESTS)
    juce_add_console_app(P0RT4LTests PRODUCT_NAME "P0RT4LTests")
    target_sources(P0RT4LTests PRIVATE tests/installer_tests.cpp ${P0RT4L_CORE})
    target_include_directories(P0RT4LTests PRIVATE src)
    target_compile_definitions(P0RT4LTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        P0RT4L_VERSION_STRING="${P0RT4L_VERSION}")
    target_link_libraries(P0RT4LTests PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
endif()

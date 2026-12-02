cmake_minimum_required(VERSION 3.28)

project(jot
    VERSION 0.9.1
    DESCRIPTION "Plain-file notes for Linux"
    HOMEPAGE_URL "https://jotwriter.org"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)

set(JOT_APP_ID "org.callieapp.Jot" CACHE STRING "Reverse-DNS application id")
# A development build runs beside an installed Jot, with its own app id,
# folders and keyring entries, so the two never share a vault index or settings.
option(JOT_DEVEL "Give this build its own identity, apart from an installed Jot" OFF)

option(JOT_BUILD_TESTS "Build the unit tests" ON)
option(JOT_WERROR "Treat compiler warnings as errors" OFF)
# Builds in the source tree's path, so it is for development builds only.
option(JOT_LIVE_QML "Add --live-qml to the app and gallery to reload QML from src/" OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(JOT_WERROR)
        add_compile_options(-Werror)
    endif()
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Gui Multimedia Network Qml Quick QuickControls2
             Sql)
# Colors fenced code by language; found here, where every target that links the UI sees it.
# 6.13 is what Debian trixie ships.
find_package(KF6SyntaxHighlighting 6.13 REQUIRED)
# Checks spelling through the desktop's dictionaries.
find_package(KF6Sonnet 6.13 REQUIRED)
# Keeps sync's keys in the desktop's keyring.
find_package(Qt6Keychain REQUIRED)
# Plays YouTube and Vimeo videos inside notes. Without it, a web video's card opens the browser.
set(JOT_WEB_VIDEO AUTO CACHE STRING
    "Play web videos in notes with Qt WebEngine: ON, OFF, or AUTO for when it is found")
set_property(CACHE JOT_WEB_VIDEO PROPERTY STRINGS AUTO ON OFF)
if(JOT_WEB_VIDEO STREQUAL "ON")
    find_package(Qt6 REQUIRED COMPONENTS WebEngineQuick)
    set(JOT_HAS_WEB_VIDEO ON)
elseif(JOT_WEB_VIDEO STREQUAL "AUTO")
    find_package(Qt6 QUIET COMPONENTS WebEngineQuick)
    set(JOT_HAS_WEB_VIDEO ${Qt6WebEngineQuick_FOUND})
else()
    set(JOT_HAS_WEB_VIDEO OFF)
endif()
message(STATUS "Web videos in notes: ${JOT_HAS_WEB_VIDEO}")
# Reads YAML data files, with where each value sits, so edits can keep the rest as written.
find_package(PkgConfig REQUIRED)
pkg_check_modules(YAML REQUIRED IMPORTED_TARGET yaml-0.1)
qt_standard_project_setup(REQUIRES 6.8)

# The built-in themes come from the core submodule, which a clone made without
# --recurse-submodules leaves empty.
if(NOT EXISTS "${PROJECT_SOURCE_DIR}/core/themes/callie.toml")
    message(FATAL_ERROR "core/ is not checked out; run git submodule update --init")
endif()

if(JOT_BUILD_TESTS)
    enable_testing()
    # A distribution's link-time optimization is for what it installs; linking every test with it
    # takes most of a package build. With GCC the objects keep plain code too, for the tests.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_FLAGS MATCHES "-flto")
        add_compile_options(-ffat-lto-objects)
        set(JOT_TESTS_WITHOUT_LTO ON)
    endif()
endif()

# Shared code and the built-in themes, from greylocklabs/core, built for Jot.
set(GREYLOCK_APP_ID "${JOT_APP_ID}")
set(GREYLOCK_APP_NAME "Jot")
set(GREYLOCK_APP_DIR "jot")
set(GREYLOCK_APP_ENV "JOT")
set(GREYLOCK_APP_REPO "greylocklabs/jot")
set(GREYLOCK_APP_DEVEL ${JOT_DEVEL})
add_subdirectory(core)
add_subdirectory(third_party)
add_subdirectory(src/core)
add_subdirectory(src/ui)
add_subdirectory(src/gui)
add_subdirectory(src/cli)
add_subdirectory(src/gallery)

# Every string the app, the command line and core show, in translations/, compiled into jotcore
# for both. The command line's completion scripts are not code lupdate can read.
set_property(TARGET jot PROPERTY QT_EXCLUDE_SOURCES_FROM_TRANSLATION
    "${PROJECT_SOURCE_DIR}/data/completions/*")
greylock_add_translations(jotcore SOURCE_TARGETS jotcore jotui jotcli jot jot-gui)
add_subdirectory(data)

# Built-in themes are compiled in; installed copies are a starting point for
# people writing their own.
install(DIRECTORY core/themes/ DESTINATION ${CMAKE_INSTALL_DATADIR}/jot/themes
    FILES_MATCHING PATTERN "*.toml")

if(JOT_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# Formatting is driven by one script so that CMake, CI and a local run agree.
# The script comes from the core submodule, which release tarballs leave out.
if(EXISTS "${CMAKE_SOURCE_DIR}/core/tooling/format.sh")
    add_custom_target(format
        COMMAND "${CMAKE_SOURCE_DIR}/core/tooling/format.sh" fix
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Formatting C++ and QML sources"
        VERBATIM
    )

    add_custom_target(format-check
        COMMAND "${CMAKE_SOURCE_DIR}/core/tooling/format.sh" check
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Checking C++ and QML formatting"
        VERBATIM
    )
endif()

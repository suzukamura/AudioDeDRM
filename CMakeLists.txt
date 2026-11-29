# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.21)

project(AudioDeDRM VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)

qt_add_executable(audiodedrm
    src/main.cpp
    src/application.cpp
    src/application.h
    src/mainwindow.cpp
    src/mainwindow.h
    src/decryptworker.cpp
    src/decryptworker.h
    src/cli.cpp
    src/cli.h
    src/pathutils.cpp
    src/pathutils.h
    src/outputdelegate.cpp
    src/outputdelegate.h
    src/reveal.cpp
    src/reveal.h
    src/appicon.cpp
    src/appicon.h
    src/maskloader.cpp
    src/maskloader.h
    src/core/container.cpp
    src/core/container.h
    src/core/kgmdecryptor.cpp
    src/core/kgmdecryptor.h
    src/core/ncm/ncmdecryptor.cpp
    src/core/ncm/ncmdecryptor.h
    src/core/qmc/qmcdecryptor.cpp
    src/core/qmc/qmcdecryptor.h
    src/core/qmc/qmc_tables.h
    src/core/qishui/qishui.cpp
    src/core/qishui/qishui.h
    third_party/tiny-aes-c/aes.c
    src/core/masktable.cpp
    src/core/masktable.h
    src/core/kgmtables.h
    resources.qrc
)

target_include_directories(audiodedrm PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
target_link_libraries(audiodedrm PRIVATE Qt6::Widgets)
target_compile_definitions(audiodedrm PRIVATE AUDIODEDRM_VERSION="${PROJECT_VERSION}")

if(WIN32)
    enable_language(RC)
    target_sources(audiodedrm PRIVATE windows/packaging/audiodedrm.rc)
    if(MSVC)
        set_source_files_properties(windows/packaging/audiodedrm.rc PROPERTIES
            COMPILE_FLAGS "/I\"${CMAKE_CURRENT_SOURCE_DIR}/windows/packaging\"")
    else()
        set_source_files_properties(windows/packaging/audiodedrm.rc PROPERTIES
            COMPILE_FLAGS "-I${CMAKE_CURRENT_SOURCE_DIR}/windows/packaging")
    endif()
    set_target_properties(audiodedrm PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(APPLE)
    target_sources(audiodedrm PRIVATE packaging/macos/audiodedrm.icns)
    set_source_files_properties(packaging/macos/audiodedrm.icns PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )
    set_target_properties(audiodedrm PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
        MACOSX_BUNDLE_ICON_FILE "audiodedrm.icns"
        MACOSX_BUNDLE_BUNDLE_NAME "音频解锁工具"
        MACOSX_BUNDLE_GUI_IDENTIFIER "local.audiodedrm.audiodedrm"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        OUTPUT_NAME "AudioDeDRM"
    )
endif()

# Optional: org.freedesktop.FileManager1 integration for "show in file manager".
if(UNIX AND NOT APPLE)
    find_package(Qt6 6.4 QUIET COMPONENTS DBus)
    if(TARGET Qt6::DBus)
        target_link_libraries(audiodedrm PRIVATE Qt6::DBus)
        target_compile_definitions(audiodedrm PRIVATE AUDIODEDRM_HAVE_DBUS)
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS audiodedrm
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)
install(FILES LICENSE README.md THIRD_PARTY_NOTICES.md
    DESTINATION ${CMAKE_INSTALL_DOCDIR}
)
if(UNIX AND NOT APPLE)
    install(FILES linux/packaging/audiodedrm.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    foreach(icon_size 16 24 32 48 64 72 96 128 256)
        install(FILES resources/icons/audiodedrm-${icon_size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${icon_size}x${icon_size}/apps
        )
    endforeach()
endif()

option(AUDIODEDRM_BUILD_TESTS "Build the KGM unit tests" ON)
if(AUDIODEDRM_BUILD_TESTS)
    enable_testing()
    qt_add_executable(kgm_tests
        tests/test_kgm.cpp
        src/pathutils.cpp
        src/pathutils.h
        src/maskloader.cpp
        src/maskloader.h
        src/core/container.cpp
        src/core/container.h
        src/core/kgmdecryptor.cpp
        src/core/kgmdecryptor.h
        src/core/ncm/ncmdecryptor.cpp
        src/core/ncm/ncmdecryptor.h
        src/core/qmc/qmcdecryptor.cpp
        src/core/qmc/qmcdecryptor.h
        src/core/qmc/qmc_tables.h
        src/core/qishui/qishui.cpp
        src/core/qishui/qishui.h
        third_party/tiny-aes-c/aes.c
        src/core/masktable.cpp
        src/core/masktable.h
        src/core/kgmtables.h
        resources.qrc
    )
    target_include_directories(kgm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
    target_compile_definitions(kgm_tests PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    target_link_libraries(kgm_tests PRIVATE Qt6::Core)
    add_test(NAME kgm_tests COMMAND kgm_tests)
endif()

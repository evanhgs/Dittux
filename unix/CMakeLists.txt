cmake_minimum_required(VERSION 3.21)
# Version: unix/../VERSION (major.minor), plus the CI build number as patch.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/../VERSION DITTUX_BASE_VERSION LIMIT_COUNT 1)
set(DITTUX_BUILD_NUMBER 0 CACHE STRING "Build number (CI run number)")
project(Dittux VERSION ${DITTUX_BASE_VERSION}.${DITTUX_BUILD_NUMBER} LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(APPLE)
    set(CMAKE_OBJCXX_STANDARD 20)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Test)
qt_standard_project_setup()
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ---------------------------------------------------------------------------
# SQLite3 Multiple Ciphers (amalgamation shared with the Windows build)
# ---------------------------------------------------------------------------
set(DITTUX_SQLITE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src/sqlite)
add_library(sqlite3mc STATIC ${DITTUX_SQLITE_DIR}/sqlite3mc_amalgamation.c)
target_include_directories(sqlite3mc PUBLIC ${DITTUX_SQLITE_DIR})
target_compile_options(sqlite3mc PRIVATE -w)
if(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(sqlite3mc PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

function(dittux_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Core library: database + clipboard formats (no UI)
# ---------------------------------------------------------------------------
add_library(dittux_core STATIC
    src/core/Crc32.cpp src/core/Crc32.h
    src/core/ClipFormats.cpp src/core/ClipFormats.h
    src/core/Database.cpp src/core/Database.h
    src/core/Settings.cpp src/core/Settings.h
)
target_include_directories(dittux_core PUBLIC src)
target_link_libraries(dittux_core PUBLIC Qt6::Gui sqlite3mc)
dittux_warnings(dittux_core)

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
set(DITTUX_SOURCES
    src/main.cpp
    src/platform/Platform.h
    src/platform/Autostart.cpp src/platform/Autostart.h
    src/ui/ClipListModel.cpp src/ui/ClipListModel.h
    src/ui/ClipDelegate.cpp src/ui/ClipDelegate.h
    src/ui/QuickPasteWindow.cpp src/ui/QuickPasteWindow.h
    src/ui/TrayIcon.cpp src/ui/TrayIcon.h
    src/ui/HotkeyDialog.cpp src/ui/HotkeyDialog.h
    resources/dittux.qrc
)

if(APPLE)
    list(APPEND DITTUX_SOURCES
        src/platform/mac/MacKeys.h
        src/platform/mac/MacKeys.mm
        src/platform/mac/Platform_mac.mm
        src/platform/mac/Hotkey_mac.mm
    )
    set(DITTUX_ICNS ${CMAKE_CURRENT_SOURCE_DIR}/resources/dittux.icns)
    set_source_files_properties(${DITTUX_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    add_executable(dittux MACOSX_BUNDLE ${DITTUX_SOURCES} ${DITTUX_ICNS})
    set_source_files_properties(
        src/platform/mac/MacKeys.mm src/platform/mac/Platform_mac.mm src/platform/mac/Hotkey_mac.mm
        PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    set_target_properties(dittux PROPERTIES
        OUTPUT_NAME Dittux
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME Dittux
        MACOSX_BUNDLE_GUI_IDENTIFIER fr.dittux.app
        MACOSX_BUNDLE_ICON_FILE dittux.icns
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    )
    target_link_libraries(dittux PRIVATE
        "-framework AppKit" "-framework Carbon" "-framework ApplicationServices")
    # Ad-hoc signature so the Accessibility permission sticks to a stable identity.
    add_custom_command(TARGET dittux POST_BUILD
        COMMAND codesign --force -s - --identifier fr.dittux.app $<TARGET_BUNDLE_DIR:dittux>
        COMMENT "Ad-hoc signing Dittux.app")
else()
    list(APPEND DITTUX_SOURCES src/platform/linux/Platform_linux.cpp)
    add_executable(dittux ${DITTUX_SOURCES})
    set_target_properties(dittux PROPERTIES OUTPUT_NAME dittux)

    include(GNUInstallDirs)
    install(TARGETS dittux RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES packaging/linux/fr.dittux.app.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/dittux.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME fr.dittux.app.png)

    # .deb package: cpack -G DEB (dependencies computed with dpkg-shlibdeps)
    set(CPACK_PACKAGE_NAME dittux)
    set(CPACK_PACKAGE_VENDOR "Dittux")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Clipboard history manager (Ditto for Linux)")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/evanhgs/Dittux")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Dittux <https://github.com/evanhgs/Dittux>")
    set(CPACK_DEBIAN_PACKAGE_SECTION utils)
    # Written by hand rather than with dpkg-shlibdeps: Qt runtime packages are
    # named libqt6*6t64 up to Ubuntu 24.04 / Debian 13 but libqt6*6 later, and
    # one package must install on both.
    set(DITTUX_QT_DEPS "")
    foreach(mod core gui network widgets)
        string(APPEND DITTUX_QT_DEPS ", libqt6${mod}6t64 (>= 6.4) | libqt6${mod}6 (>= 6.4)")
    endforeach()
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6 (>= 2.34), libstdc++6 (>= 12), libgcc-s1${DITTUX_QT_DEPS}")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "wl-clipboard, qt6-wayland")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_STRIP_FILES ON)
    set(CPACK_GENERATOR DEB)
    include(CPack)
endif()

target_link_libraries(dittux PRIVATE dittux_core Qt6::Widgets Qt6::Network)
target_compile_definitions(dittux PRIVATE DITTUX_VERSION="${PROJECT_VERSION}")
dittux_warnings(dittux)

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
enable_testing()
add_executable(dittux_tests tests/tst_database.cpp)
target_link_libraries(dittux_tests PRIVATE dittux_core Qt6::Test)
dittux_warnings(dittux_tests)
add_test(NAME dittux_tests COMMAND dittux_tests)
set_tests_properties(dittux_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

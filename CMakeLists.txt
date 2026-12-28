cmake_minimum_required(VERSION 3.21)
project(DosGameLauncher VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Qt 6.8 is located via CMAKE_PREFIX_PATH (cmake -D or environment) or QT_DIR.
if(NOT DEFINED CMAKE_PREFIX_PATH AND DEFINED ENV{QT_DIR})
    set(CMAKE_PREFIX_PATH "$ENV{QT_DIR}")
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Network Concurrent)

set(APP_SOURCES
    src/main.cpp
    src/AppPaths.h src/AppPaths.cpp
    src/Models.h
    src/Pinyin.h src/Pinyin.cpp
    src/MetadataStore.h src/MetadataStore.cpp
    src/ZipUtil.h src/ZipUtil.cpp
    src/Net.h src/Net.cpp
    src/InstallStore.h src/InstallStore.cpp
    src/ConfigGenerator.h src/ConfigGenerator.cpp
    src/CoverCache.h src/CoverCache.cpp
    src/DownloadManager.h src/DownloadManager.cpp
    src/DosBoxManager.h src/DosBoxManager.cpp
    src/ShortcutManager.h src/ShortcutManager.cpp
    src/SelfTest.h src/SelfTest.cpp
    src/Theme.h src/Theme.cpp
    src/ui/MainWindow.h src/ui/MainWindow.cpp
    src/ui/GameCardDelegate.h src/ui/GameCardDelegate.cpp
    src/ui/DetailDialog.h src/ui/DetailDialog.cpp
    src/ui/SettingsDialog.h src/ui/SettingsDialog.cpp
    src/ui/FirstRunDialog.h src/ui/FirstRunDialog.cpp
    src/ui/GameSettingsDialog.h src/ui/GameSettingsDialog.cpp
    src/ui/ConfEditDialog.h src/ui/ConfEditDialog.cpp
    src/ui/DownloadDialog.h src/ui/DownloadDialog.cpp
)

set(MINIZ_SOURCES
    third_party/miniz/miniz.c
    third_party/miniz/miniz_tdef.c
    third_party/miniz/miniz_tinfl.c
    third_party/miniz/miniz_zip.c
)

set(APP_RESOURCES
    assets/app.qrc
)

qt_add_executable(DosGameLauncher WIN32 ${APP_SOURCES} ${MINIZ_SOURCES} ${APP_RESOURCES})

# Windows executable icon: compile resources via windres in a custom command.
# CMake's built-in .rc rule forwards -I paths that break on workspace paths with spaces,
# so invoke windres directly with only the resource script (absolute ico path inside).
if(WIN32)
    set(APP_ICON_RC "${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc")
    set(APP_ICON_OBJ "${CMAKE_CURRENT_BINARY_DIR}/app_icon.rc.obj")
    file(WRITE "${APP_ICON_RC}"
        "IDI_ICON1 ICON \"${CMAKE_CURRENT_SOURCE_DIR}/assets/app.ico\"\n")
    find_program(WINDRES_EXECUTABLE windres HINTS "$ENV{MINGW_BIN}")
    if(WINDRES_EXECUTABLE)
        add_custom_command(
            OUTPUT "${APP_ICON_OBJ}"
            COMMAND "${WINDRES_EXECUTABLE}" -O coff "${APP_ICON_RC}" "${APP_ICON_OBJ}"
            DEPENDS "${APP_ICON_RC}" "${CMAKE_CURRENT_SOURCE_DIR}/assets/app.ico"
            VERBATIM
        )
        target_sources(DosGameLauncher PRIVATE "${APP_ICON_OBJ}")
    endif()
endif()

target_include_directories(DosGameLauncher PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz
)

target_compile_definitions(DosGameLauncher PRIVATE
    UNICODE _UNICODE
    MINIZ_NO_TIME
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(DosGameLauncher PRIVATE
    Qt6::Widgets Qt6::Network Qt6::Concurrent
    shell32 ole32 uuid advapi32 dwmapi
)

set_target_properties(DosGameLauncher PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME "DosGameLauncher"
)

install(TARGETS DosGameLauncher RUNTIME DESTINATION .)

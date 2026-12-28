# qmake project file for DosGameLauncher (alternative to CMakeLists.txt)
# Build with Qt 6.8.4 + MinGW 13.1.0 (adjust paths to your installation):
#   C:\Qt\6.8.4\mingw_64\bin\qmake.exe DosGameLauncher.pro
#   C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe -j4
#   C:\Qt\6.8.4\mingw_64\bin\windeployqt.exe --release --no-translations dist_qmake\DosGameLauncher.exe
# Or simply run qmake_build.bat (auto-detects Qt / MinGW, overridable via QT_DIR / MINGW_BIN)

TEMPLATE = app
TARGET = DosGameLauncher
QT += core gui widgets network concurrent
CONFIG += c++17 release warn_on windows
CONFIG -= console debug

DESTDIR = build_qmake
OBJECTS_DIR = build_qmake/obj
MOC_DIR = build_qmake/moc
RCC_DIR = build_qmake/rcc
UI_DIR = build_qmake/ui

INCLUDEPATH += src third_party/miniz
DEPENDPATH += src

DEFINES += UNICODE _UNICODE MINIZ_NO_TIME WIN32_LEAN_AND_MEAN NOMINMAX

RESOURCES += assets/app.qrc
RC_FILE += assets/app.rc

LIBS += -lshell32 -lole32 -luuid -ladvapi32 -ldwmapi

SOURCES += \
    src/main.cpp \
    src/AppPaths.cpp \
    src/Pinyin.cpp \
    src/MetadataStore.cpp \
    src/ZipUtil.cpp \
    src/Net.cpp \
    src/InstallStore.cpp \
    src/ConfigGenerator.cpp \
    src/CoverCache.cpp \
    src/DownloadManager.cpp \
    src/DosBoxManager.cpp \
    src/ShortcutManager.cpp \
    src/SelfTest.cpp \
    src/Theme.cpp \
    src/ui/MainWindow.cpp \
    src/ui/GameCardDelegate.cpp \
    src/ui/DetailDialog.cpp \
    src/ui/SettingsDialog.cpp \
    src/ui/FirstRunDialog.cpp \
    src/ui/GameSettingsDialog.cpp \
    src/ui/ConfEditDialog.cpp \
    src/ui/DownloadDialog.cpp \
    third_party/miniz/miniz.c \
    third_party/miniz/miniz_tdef.c \
    third_party/miniz/miniz_tinfl.c \
    third_party/miniz/miniz_zip.c

HEADERS += \
    src/AppPaths.h \
    src/Models.h \
    src/Pinyin.h \
    src/MetadataStore.h \
    src/ZipUtil.h \
    src/Net.h \
    src/InstallStore.h \
    src/ConfigGenerator.h \
    src/CoverCache.h \
    src/DownloadManager.h \
    src/DosBoxManager.h \
    src/ShortcutManager.h \
    src/SelfTest.h \
    src/Theme.h \
    src/ui/MainWindow.h \
    src/ui/GameCardDelegate.h \
    src/ui/DetailDialog.h \
    src/ui/SettingsDialog.h \
    src/ui/FirstRunDialog.h \
    src/ui/GameSettingsDialog.h \
    src/ui/ConfEditDialog.h \
    src/ui/DownloadDialog.h \
    third_party/miniz/miniz.h \
    third_party/miniz/miniz_common.h \
    third_party/miniz/miniz_tdef.h \
    third_party/miniz/miniz_tinfl.h \
    third_party/miniz/miniz_zip.h \
    third_party/miniz/miniz_export.h

QT += core gui qml quick quickcontrols2 network

CONFIG += c++17 release
TARGET = castme
TEMPLATE = app

HEADERS += \
    src/cursor.h \
    src/displays.h \
    src/hyprevents.h \
    src/mouse.h \
    src/reset.h \
    src/daemon.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/cursor.cpp \
    src/displays.cpp \
    src/hyprevents.cpp \
    src/mouse.cpp \
    src/reset.cpp \
    src/daemon.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc

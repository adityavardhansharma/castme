QT += core gui quick quickcontrols2 testlib network
CONFIG += c++17 testcase
TARGET = castme_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/cursor.h ../src/displays.h ../src/hyprevents.h ../src/mouse.h ../src/reset.h ../src/daemon.h ../src/theme.h ../src/translator.h
SOURCES += castme_tests.cpp ../src/cursor.cpp ../src/displays.cpp ../src/hyprevents.cpp ../src/mouse.cpp ../src/reset.cpp ../src/daemon.cpp ../src/theme.cpp ../src/translator.cpp

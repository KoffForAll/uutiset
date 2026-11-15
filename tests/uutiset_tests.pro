QT += core gui network testlib

CONFIG += c++17 console testcase
CONFIG -= app_bundle
TEMPLATE = app
TARGET = uutiset_tests

INCLUDEPATH += $$PWD/../src

HEADERS += \
    $$PWD/../src/backend.h \
    $$PWD/../src/theme.h \
    $$PWD/../src/translator.h

SOURCES += \
    $$PWD/uutiset_tests.cpp \
    $$PWD/../src/backend.cpp \
    $$PWD/../src/theme.cpp \
    $$PWD/../src/translator.cpp

# The demo feed and the catalogs are compiled in, so Backend::loadDemo() and
# Translator with ":/i18n" work without the app being installed.
RESOURCES += $$PWD/../src/resources.qrc

# Absolute path to the trimmed real feeds, so the tests run from any build dir.
DEFINES += FIXTURE_DIR=\\\"$$PWD/fixtures\\\"

QT += core gui widgets concurrent

CONFIG += c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = FileParserDemo

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    fileparser.cpp

HEADERS += \
    mainwindow.h \
    fileparser.h

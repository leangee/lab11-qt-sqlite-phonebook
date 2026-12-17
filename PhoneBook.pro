QT += core gui widgets sql
CONFIG += c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = PhoneBook

SOURCES += \
    main.cpp \
    database.cpp \
    mainwindow.cpp

HEADERS += \
    database.h \
    mainwindow.h

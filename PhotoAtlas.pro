QT += core gui widgets concurrent

TEMPLATE = app
TARGET = PhotoAtlas
VERSION = 1.0.0

CONFIG += c++11 release
CONFIG -= debug_and_release debug
CONFIG += windows

INCLUDEPATH += $$PWD/src

DEFINES += QT_DEPRECATED_WARNINGS
QMAKE_CXXFLAGS += -Wall -Wextra

HEADERS += \
    src/domain/photo.h \
    src/domain/photolibrary.h \
    src/domain/photocatalog.h \
    src/analysis/photoanalyzer.h \
    src/analysis/classification.h \
    src/storage/photorepository.h \
    src/ui/aspectratiolabel.h \
    src/ui/libraryitemdelegate.h \
    src/ui/photogallerymodel.h \
    src/ui/phototablemodel.h \
    src/ui/mainwindow.h

SOURCES += \
    src/main.cpp \
    src/domain/photo.cpp \
    src/domain/photolibrary.cpp \
    src/domain/photocatalog.cpp \
    src/analysis/photoanalyzer.cpp \
    src/analysis/classification.cpp \
    src/storage/photorepository.cpp \
    src/ui/aspectratiolabel.cpp \
    src/ui/libraryitemdelegate.cpp \
    src/ui/photogallerymodel.cpp \
    src/ui/phototablemodel.cpp \
    src/ui/mainwindow.cpp

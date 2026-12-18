TARGET = harbour-mattscheibe

CONFIG += sailfishapp c++11
QT += quick network

QMAKE_LFLAGS += -rdynamic

# Playback: libmpv and FFmpeg built by Flimmer's 3rdparty/build-deps.sh in the build engine.
# The spec copies the libraries to /usr/share/harbour-mattscheibe/lib.
isEmpty(MPV_DEPS): MPV_DEPS = /home/mersdk/flimmer-deps/aarch64/prefix
MPV_LIBDIR = /usr/share/harbour-mattscheibe/lib
INCLUDEPATH += $$MPV_DEPS/include
LIBS += -L$$MPV_DEPS/lib -lmpv -ldl
# DT_RPATH (not RUNPATH): also used for the libraries' own dependencies
QMAKE_LFLAGS += -Wl,-rpath,$$MPV_LIBDIR -Wl,--disable-new-dtags -Wl,-rpath-link,$$MPV_DEPS/lib

SOURCES += src/harbour-mattscheibe.cpp \
    src/mpvobject.cpp \
    src/downloads.cpp \
    src/library.cpp \
    src/subtitles.cpp \
    src/filejobs.cpp \
    src/fileops.cpp

HEADERS += src/mpvobject.h \
    src/downloads.h \
    src/library.h \
    src/subtitles.h \
    src/filejobs.h \
    src/fileops.h

DISTFILES += qml/harbour-mattscheibe.qml \
    qml/*.js \
    qml/logos/*.svg \
    qml/cover/CoverPage.qml \
    qml/pages/*.qml \
    qml/components/*.qml \
    rpm/harbour-mattscheibe.spec \
    harbour-mattscheibe.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

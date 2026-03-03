#-------------------------------------------------
#
# Project created by QtCreator 2026-02-02T16:35:12
#
#-------------------------------------------------

QT       += core gui sql multimedia multimediawidgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = body-worn
TEMPLATE = app

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

CONFIG += c++11

# Windows executable icon (for desktop/installer)
win32:RC_ICONS += $$PWD/img/logo.ico

#保证源码按UTF-8编译，避免乱码
win32-g++:QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32-g++:QMAKE_CFLAGS   += -finput-charset=UTF-8 -fexec-charset=UTF-8
win32:!win32-g++:QMAKE_CXXFLAGS += /utf-8
win32:!win32-g++:QMAKE_CFLAGS   += /utf-8

SOURCES += \
        controller/maincontroller.cpp \
        main.cpp \
        model/database_manager.cpp \
        model/decodetorgb32.cpp \
        model/decodetoyuv420p.cpp \
        model/encodetoh264.cpp \
        model/ffmpeg_manager.cpp \
        model/ffmpeg_player.cpp \
        model/camera_preview.cpp \
        model/qt_camera_preview.cpp \
        model/trancecode.cpp \
        view/mainwindow.cpp \
        view/startupwidget.cpp \
        view/settingswidget.cpp \
        view/loginwidget.cpp \
        view/registerdialog.cpp \
        view/transcodewidget.cpp \
        view/playbackwidget.cpp \
        view/capturewidget.cpp \
        view/photoswidget.cpp \
        view/logwidget.cpp

HEADERS += \
        controller/maincontroller.h \
        model/database_manager.h \
        model/decodetorgb32.h \
        model/decodetoyuv420p.h \
        model/encodetoh264.h \
        model/ffmpeg_manager.h \
        model/ffmpeg_player.h \
        model/camera_preview.h \
        model/qt_camera_preview.h \
        model/trancecode.h \
        view/mainwindow.h \
        view/startupwidget.h \
        view/settingswidget.h \
        view/loginwidget.h \
        view/registerdialog.h \
        view/transcodewidget.h \
        view/playbackwidget.h \
        view/capturewidget.h \
        view/photoswidget.h \
        view/logwidget.h

FORMS +=

INCLUDEPATH += $$PWD \
               $$PWD/controller \
               $$PWD/model \
               $$PWD/view \
               $$PWD/ffmpeglib/include

win32-g++:LIBS += -L$$PWD/ffmpeglib/lib  \
                  -lavcodec  \
                  -lavdevice  \
                  -lavfilter  \
                  -lavformat  \
                  -lavutil  \
                  -lswresample  \
                  -lswscale

win32:!win32-g++:LIBS += $$PWD/ffmpeglib/lib/avcodec.lib  \
                         $$PWD/ffmpeglib/lib/avdevice.lib  \
                         $$PWD/ffmpeglib/lib/avfilter.lib  \
                         $$PWD/ffmpeglib/lib/avformat.lib  \
                         $$PWD/ffmpeglib/lib/avutil.lib  \
                         $$PWD/ffmpeglib/lib/swresample.lib  \
                         $$PWD/ffmpeglib/lib/swscale.lib

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target


PRJ_MODULE      = Styles-QtEneboo
exists(../../../../settings.pro) {
        include(../../../../settings.pro)
}
else {
	error("settings.pro missing, unable to build")
}

TEMPLATE = lib
CONFIG += warn_off plugin
INCLUDEPATH += .
darwin_x11:INCLUDEPATH += /opt/X11/include
darwin_x11:LIBS += -L/opt/X11/lib -lX11
HEADERS += qtcurve.h \
           shortcuthandler.h \
           qtc_kstyle.h \
           pixmaps.h
SOURCES += common.cpp \
           config_file.cpp \
           colorutils.cpp \
           qtc_kstyle.cpp \
           qtcurve.cpp \
           shortcuthandler.cpp
DESTDIR = $$PREFIX/plugins/styles
DEFINES += qteneboo_EXPORTS
TARGET = qteneboo


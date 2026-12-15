QT += widgets
CONFIG += c++17 release
TARGET = sobert
DESTDIR = build
OBJECTS_DIR = build/obj
MOC_DIR = build/moc
SOURCES += src/main.cpp src/startscreen.cpp src/editor.cpp src/mathengine.cpp src/mathlayout.cpp src/charmenu.cpp
HEADERS += src/editor.h src/mathengine.h src/mathlayout.h src/charmenu.h src/theme.h src/startscreen.h

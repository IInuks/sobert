#!/bin/sh
# Mathe-Engine testen (Qt6 aus dem Arch-Stratum)
cd "$(dirname "$0")" && mkdir -p build &&
strat arch sh -c 'g++ -std=c++17 -O1 -fPIC tests/enginetest.cpp src/mathengine.cpp $(pkg-config --cflags --libs Qt6Core) -o build/enginetest && ./build/enginetest'
strat arch sh -c 'moc src/editor.h -o build/moc_editor_t.cpp 2>/dev/null || /usr/lib/qt6/moc src/editor.h -o build/moc_editor_t.cpp; g++ -std=c++17 -O1 -fPIC tests/uitest.cpp src/editor.cpp src/mathengine.cpp build/moc_editor_t.cpp $(pkg-config --cflags --libs Qt6Widgets Qt6Test) -o build/uitest && QT_QPA_PLATFORM=offscreen ./build/uitest'

#!/bin/sh
# Mathe-Engine testen (Qt6 aus dem Arch-Stratum)
if command -v strat >/dev/null 2>&1; then IN="strat arch"; else IN=""; fi
cd "$(dirname "$0")" && mkdir -p build &&
$IN sh -c 'g++ -std=c++17 -O1 -fPIC tests/enginetest.cpp src/mathengine.cpp $(pkg-config --cflags --libs Qt6Core) -o build/enginetest && ./build/enginetest'
$IN sh -c 'cd build && moc ../src/editor.h -o moc_editor_t.cpp 2>/dev/null || /usr/lib/qt6/moc ../src/editor.h -o moc_editor_t.cpp; cd .. && g++ -std=c++17 -O1 -fPIC tests/uitest.cpp src/editor.cpp src/mathengine.cpp src/mathlayout.cpp src/decor.cpp build/moc_editor_t.cpp $(pkg-config --cflags --libs Qt6Widgets Qt6Test) -o build/uitest && QT_QPA_PLATFORM=offscreen ./build/uitest'

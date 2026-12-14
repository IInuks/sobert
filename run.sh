#!/bin/sh
# Bauen (falls nötig) und starten
cd "$(dirname "$0")" || exit 1
strat arch sh -c 'qmake6 -o build/Makefile notepad.pro >/dev/null && make -s -C build' || exit 1
cd - >/dev/null
exec strat arch "$(dirname "$0")/build/notepad" "$@"

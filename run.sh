#!/bin/sh
# Bauen (falls nötig) und starten. Braucht Qt 6 (qmake6) und einen C++17-Compiler.
# Auf Bedrock Linux läuft alles im Arch-Stratum (dort liegt Qt 6).
cd "$(dirname "$0")" || exit 1
if command -v strat >/dev/null 2>&1; then IN="strat arch"; else IN=""; fi
$IN sh -c 'qmake6 -o build/Makefile sobert.pro >/dev/null && make -s -C build' || exit 1
exec $IN "$PWD/build/sobert" "$@"

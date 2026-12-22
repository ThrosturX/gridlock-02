#!/bin/sh
set -eu

cd "$(dirname "$0")"
deps='sdl2 epoxy pangocairo'
cflags=$(pkg-config --cflags $deps)
libs=$(pkg-config --libs $deps)
exec "${CXX:-clang++}" -std=c++17 -O2 -pthread $cflags gridlock.cpp -o "${1:-gridlock}" $libs

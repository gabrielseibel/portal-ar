#!/bin/sh
# Compiles and runs the physics test. Needs only a C++17 compiler, no Unreal.
cd "$(dirname "$0")" && out="${TMPDIR:-/tmp}/uptown_test_sim" && ${CXX:-g++} -std=c++17 -O2 -Wall -Wextra -I../Source/UptownHaul test_sim.cpp -o "$out" && "$out" "$@"

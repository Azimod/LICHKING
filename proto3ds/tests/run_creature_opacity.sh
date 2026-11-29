#!/bin/bash
set -e
T=$(cd "$(dirname "$0")" && pwd)
OUT=${OUT:-/tmp/w3d_creature_opacity}
mkdir -p "$OUT"
g++ -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined \
    -I"$T/stub" -I"$T/../source" -I"$T/../../common" \
    "$T/creature_opacity_test.cpp" -o "$OUT/creature_opacity_test"
"$OUT/creature_opacity_test"

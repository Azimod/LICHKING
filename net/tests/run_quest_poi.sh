#!/bin/bash
set -e
N=$(cd "$(dirname "$0")/.." && pwd)
OUT=${OUT:-/tmp/w3d_quest_poi}
mkdir -p "$OUT"
g++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra \
    "$N/tests/quest_poi_wire_test.cpp" -o "$OUT/quest_poi_wire_test"
"$OUT/quest_poi_wire_test"

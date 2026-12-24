#!/usr/bin/env bash
# Online play over a simulated link: run.sh test (safety and agreement), run.sh bench [matches] [policy], run.sh cost.
set -eu
cd "$(dirname "$0")/../.."
GK_SDK_DIR="${GK_SDK_DIR:-$PWD/../../gamekit/sdk}"
source "$GK_SDK_DIR/test/deps.sh"
WHAT=${1:-test}; shift || true
OUT=${TMPDIR:-/tmp}/coo_d_etat_link_$WHAT
g++ -O2 -std=c++17 -Wall -Wextra -DCOO_TUNE=tune -Isrc -Igk -Imp -Itest/link -I"$SI" -I"$NJ" -I"$CI" \
    "test/link/$WHAT.cpp" src/coo_d_etat.cpp gk/record.cpp mp/mp.cpp -L"$SL" -lsodium -pthread -o "$OUT"
DYLD_LIBRARY_PATH="$SL:${DYLD_LIBRARY_PATH:-}" LD_LIBRARY_PATH="$SL:${LD_LIBRARY_PATH:-}" "$OUT" "$@"

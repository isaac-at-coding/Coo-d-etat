#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
GK_SDK_DIR="${GK_SDK_DIR:-$PWD/../../gamekit/sdk}"
source "$GK_SDK_DIR/test/deps.sh"
OUT=${TMPDIR:-/tmp}/coo_d_etat_test
g++ -O2 -std=c++17 -Wall -Wextra -Isrc -Igk -Imp -I"$GK_SDK/test" -I"$SI" -I"$NJ" -I"$CI" \
    test/game_test.cpp test/bot.cpp src/coo_d_etat.cpp src/coo_d_etat_host.cpp "$GK_SDK/test/testkit.cpp" \
    gk/record.cpp gk/check.cpp gk/pow.cpp gk/claim.cpp gk/beacon.cpp gk/session.cpp gk/host.cpp gk/score.cpp gk/board.cpp mp/mp.cpp \
    -L"$SL" -L"$CL" -lsodium -lcurl -pthread -o "$OUT"
DYLD_LIBRARY_PATH="$SL:$CL:${DYLD_LIBRARY_PATH:-}" LD_LIBRARY_PATH="$SL:$CL:${LD_LIBRARY_PATH:-}" "$OUT" "$@"

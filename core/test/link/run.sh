#!/usr/bin/env bash
# Online play over a simulated link: run.sh test (safety and agreement), run.sh threads (a slow network in real
# time), run.sh bench [matches] [policy], run.sh cost.
set -eu
cd "$(dirname "$0")/../.."
GK_SDK_DIR="${GK_SDK_DIR:-$PWD/../../gamekit/sdk}"
source "$GK_SDK_DIR/test/deps.sh"
WHAT=${1:-test}; shift || true
SRCS="src/coo_d_etat.cpp gk/record.cpp mp/mp.cpp"
[ "$WHAT" = threads ] && SRCS="$SRCS src/coo_d_etat_host.cpp $(ls gk/{check,pow,claim,beacon,session,host,score,board}.cpp | tr '\n' ' ')"
OUT=${TMPDIR:-/tmp}/coo_d_etat_link_$WHAT
g++ -O2 -std=c++17 -Wall -Wextra -DCOO_TUNE=tune -Isrc -Igk -Imp -Itest/link -I"$SI" -I"$NJ" -I"$CI" \
    "test/link/$WHAT.cpp" $SRCS -L"$SL" -L"$CL" -lsodium -lcurl -pthread -o "$OUT"
DYLD_LIBRARY_PATH="$SL:$CL:${DYLD_LIBRARY_PATH:-}" LD_LIBRARY_PATH="$SL:$CL:${LD_LIBRARY_PATH:-}" "$OUT" "$@"

#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
source "$GK_SDK_DIR/test/deps.sh"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
clang++ -std=c++17 -O1 -Icore/src -Icore/gk -I"$GK_SDK/test" -I"$GK_SDK/rt" -I"$NJ" -I"$SI" core/test/rt_duel.cpp core/src/coo_d_etat.cpp core/gk/record.cpp "$GK_SDK"/rt/{node,wire,relay}.cpp -L"$SL" -lsodium -o "$out/test"
"$out/test"

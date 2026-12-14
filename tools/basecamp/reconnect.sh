#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/basecamp/env.sh
objs=()
for f in core/gk/{record,check,pow,claim,beacon,session,host,score,board}.cpp core/src/{coo_d_etat,coo_d_etat_host}.cpp;do objs+=("$d/$(basename "$f").o"); done
clang++ -std=c++17 -Icore/gk -Icore/src -I"$JSON_INCLUDE" -I"$SODIUM_INCLUDE" core/test/reconnect_test.cpp "${objs[@]}" -L"$SODIUM_LIB" -lsodium -L"$CURL_LIB" -lcurl -o "$d/reconnect"
"$d/reconnect"

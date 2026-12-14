#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
sdk=${GK_SDK_DIR:-$HOME/projects/gamekit/sdk}
source tools/basecamp/env.sh
mkdir -p .build
clang++ -std=c++17 -O2 -Icore/gk -Icore/src -I"$sdk/test" -I"$JSON_INCLUDE" -I"$SODIUM_INCLUDE" -I"$CURL_INCLUDE" \
 core/test/{claim_test,bot}.cpp core/src/coo_d_etat.cpp "$sdk/test/testkit.cpp" core/gk/{record,check,pow,claim,score,board,beacon}.cpp \
 -L"$SODIUM_LIB" -lsodium -L"$CURL_LIB" -lcurl -o .build/claim-test
.build/claim-test

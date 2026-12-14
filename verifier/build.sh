#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ -z "${GK_SDK_DIR:-}" ]]; then
    GK_SDK_DIR="$PWD/../../gamekit/sdk"
    [[ -d "$GK_SDK_DIR/wasm" ]] || GK_SDK_DIR="$HOME/projects/gamekit/sdk"
fi
[[ -f "$GK_SDK_DIR/wasm/build.sh" ]] || { echo "Set GK_SDK_DIR to the GameKit sdk directory" >&2; exit 1; }
OUT="${OUT:-$PWD/out}"
GK_NIXPKGS="${GK_NIXPKGS:-github:NixOS/nixpkgs/e9f00bd893984bc8ce46c895c3bf7cac95331127}"
JSON_INCLUDE="${JSON_INCLUDE:-$(nix build --no-link --print-out-paths "$GK_NIXPKGS#nlohmann_json" 2>/dev/null | head -1)/include}"
export JSON_INCLUDE
GAME_SRC="$PWD/../core/src/coo_d_etat.cpp $PWD/spec_entry.cpp" GAME_INC="$PWD/../core/src" NAME=coo-d-etat OUT="$OUT" \
    "$GK_SDK_DIR/wasm/build.sh"
node "$GK_SDK_DIR/wasm/compare.js" "$OUT/coo-d-etat-verifier.wasm" "$OUT/coo-d-etat-verify-native" "$PWD/vectors.json"

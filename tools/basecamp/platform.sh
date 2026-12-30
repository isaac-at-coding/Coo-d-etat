#!/usr/bin/env bash
# Run at the repository root. Windows is cross-compiled by the Logos Linux builder.
set -euo pipefail
case ${1:-} in
  x86_64-linux|x86_64-windows) arch=x86_64 ;;
  aarch64-linux) arch=aarch64 ;;
  *) echo "Usage: $0 {x86_64-linux|aarch64-linux|x86_64-windows}" >&2; exit 2 ;;
esac
if [[ $(uname -s) != Linux || $(uname -m) != "$arch" ]]; then
  echo "Run this target on an $arch Linux builder" >&2; exit 2
fi
out=".build/platforms/$1"
mkdir -p "$out"
for part in core ui; do
  nix build --no-write-lock-file --print-build-logs "./$part#packages.$1.lgx-portable" -o "$out/$part"
  python3 tools/basecamp/inspect_package.py "$1" "$part" "$out/$part"/*.lgx
done
for part in core ui; do
  cp "$out/$part"/*.lgx "$out/$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["name"])' "$part/metadata.json").lgx"
done

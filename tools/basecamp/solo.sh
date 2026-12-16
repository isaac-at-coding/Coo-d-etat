#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/basecamp/env.sh
fw=/Applications/LogosBasecamp.app/Contents/Frameworks
mkdir -p "$d/solo"
clang++ -include arm_acle.h -DCOO_SOLO -O1 -std=c++17 -fPIC "${inc[@]}" -c core/src/coo_d_etat_host.cpp -o "$d/solo/host.o"
objs=("$d/solo/host.o")
for f in core/src/*.cpp core/gk/*.cpp core/mp/*.cpp "$d"/*.cpp; do
 [[ $f == */sound_linux.cpp || $f == *_api.cpp || $f == */coo_d_etat_host.cpp ]] && continue
 objs+=("$d/$(basename "$f").o")
done
plugin="$d/solo/coo_d_etat_core_plugin.dylib"
clang++ -dynamiclib -Wl,-rpath,"$fw" -Wl,-rpath,@executable_path/../Frameworks -Wl,-install_name,@rpath/coo_d_etat_core_plugin.dylib "${objs[@]}" -L"$fw" -llogos_qt_host -llogos_protocol -F"$fw" -framework QtCore -framework QtRemoteObjects -framework QtNetwork -lsodium.26 -lcurl -o "$plugin"
for libname in liblogos_qt_host.dylib liblogos_protocol.dylib libsodium.26.dylib; do
 install_name_tool -change "@loader_path/./$libname" "@rpath/$libname" "$plugin"
done
codesign --force -s - "$plugin"
otool -L "$plugin"
python3 tools/basecamp/bcpack.py --solo
for pkg in Basecamp-Solo/*.lgx; do
 tar xzf "$pkg" -C "$d/solo" --strip-components 2 variants/darwin-arm64
done
python3 tools/basecamp/bctest.py "$plugin" --solo

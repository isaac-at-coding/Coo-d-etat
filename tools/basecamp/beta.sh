#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/basecamp/env.sh
# Regenerate the version embedded in the plugin with each release.
bash tools/basecamp/bcgen
"$qb/libexec/moc" "${inc[@]}" "$d/coo_d_etat_core_cdylib_glue.h" -o "$d/moc.cpp"
for f in "$d"/*.cpp; do
 [[ $f == *_api.cpp ]] && continue
 clang++ -include arm_acle.h -O1 -std=c++17 -fPIC "${inc[@]}" -c "$f" -o "$f.o"
done
fw=/Applications/LogosBasecamp.app/Contents/Frameworks
mkdir -p "$d/beta"
clang++ -include arm_acle.h  -O1 -std=c++17 -fPIC "${inc[@]}" -c core/src/coo_d_etat_host.cpp -o "$d/beta/host.o"
objs=("$d/beta/host.o" "$d/sound.o")
for f in core/src/*.cpp core/gk/*.cpp core/mp/*.cpp "$d"/*.cpp; do
 [[ $f == */sound_none.cpp || $f == */sound_linux.cpp || $f == *_api.cpp || $f == */coo_d_etat_host.cpp ]] && continue
 objs+=("$d/$(basename "$f").o")
done
plugin="$d/beta/coo_d_etat_core_plugin.dylib"
clang++ -dynamiclib -Wl,-rpath,"$fw" -Wl,-rpath,@executable_path/../Frameworks -Wl,-install_name,@rpath/coo_d_etat_core_plugin.dylib "${objs[@]}" -L"$fw" -llogos_qt_host -llogos_protocol -F"$fw" -framework AVFoundation -framework Foundation -framework QtCore -framework QtRemoteObjects -framework QtNetwork -lsodium.26 -lcurl -o "$plugin"
for libname in liblogos_qt_host.dylib liblogos_protocol.dylib libsodium.26.dylib; do
 install_name_tool -change "@loader_path/./$libname" "@rpath/$libname" "$plugin"
done
codesign --force -s - "$plugin"
otool -L "$plugin"
python3 tools/basecamp/bcpack.py --release
for pkg in Basecamp-Beta/*.lgx; do
 tar xzf "$pkg" -C "$d/beta" --strip-components 2 variants/darwin-arm64
done
python3 tools/basecamp/bctest.py "$plugin"

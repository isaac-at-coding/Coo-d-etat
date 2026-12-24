set -eu
export JSON_INCLUDE=$(echo /nix/store/hs7w*nlohmann_json-3.11.3/include) SODIUM_INCLUDE=$(echo /nix/store/8lr8*dev/include) SODIUM_LIB=$(echo /nix/store/5gav*20/lib) CURL_INCLUDE=$(echo /nix/store/3l3c*dev/include) CURL_LIB=$(echo /nix/store/32i2*1/lib) QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
d="$PWD/.build/bc"
qb=$(echo /nix/store/a9aq9*-qtbase-6.9.2)
qr=$(echo /nix/store/a0z4i*-qtremoteobjects-6.9.2)
lib=$(echo /nix/store/vfzd*/lib)
inc=(-Icore/src -Icore/gk -Icore/mp -Icore -I"$d" -I"$JSON_INCLUDE" -I"$SODIUM_INCLUDE" -I"$CURL_INCLUDE" -I$(echo /nix/store/22zi*/include) -I$(echo /nix/store/nnz7*/include/cpp) -I$(echo /nix/store/07sh*-source/cpp) -I$(echo /nix/store/9l5v*-source/cpp) -I$(echo /nix/store/82rs*/include/module_lib) -F"$qb/lib" -F"$qr/lib")
for f in QtCore QtNetwork; do inc+=("-I$qb/lib/$f.framework/Headers");done
inc+=("-I$qr/lib/QtRemoteObjects.framework/Headers")

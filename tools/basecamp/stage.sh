#!/bin/bash
set -eu
cd "$(dirname "$0")/../../Basecamp-dev"
deps=(/nix/store/g7c2w*-logos-coo_d_etat-plugin-dir-modules)
test -d "$deps/delivery_module" || { echo "Missing cached Logos development modules"; exit 1; }
mkdir -p modules/coo_d_etat_core view
for dep in capability_module modules_state delivery_module membership_allocation_client_module rln_module rln_lez_module;do
 test -f "$deps/$dep/manifest.json"
 if [[ ! -e "modules/$dep" ]];then ln -s "$deps/$dep" "modules/$dep";fi
done
tar xzf coo_d_etat_core.lgx -C modules/coo_d_etat_core manifest.json
tar xzf coo_d_etat_core.lgx -C modules/coo_d_etat_core --strip-components 2 variants/darwin-arm64-dev
tar xzf coo_d_etat.lgx -C view --strip-components 2 variants/darwin-arm64-dev

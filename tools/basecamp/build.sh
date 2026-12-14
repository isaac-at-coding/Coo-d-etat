#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
tools=tools/basecamp
bash "$tools/bcgen"
bash "$tools/bcbuild"
python3 "$tools/bcpack.py"
bash "$tools/stage.sh"
python3 "$tools/bctest.py" Basecamp-dev/modules/coo_d_etat_core/coo_d_etat_core_plugin.dylib
bash "$tools/bcuitest"

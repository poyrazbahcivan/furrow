#!/usr/bin/env bash
# Fetch the KiCad 10 symbol library (sparse: only the symbols the boards use) at a pinned commit.
# The footprint file list used by tools/check_footprints.py is committed as hardware/kicad_footprints.txt
# (from kicad-footprints @ a2aff252521d9e11c0b157b3d99c910e47f3ccfc).
set -euo pipefail
cd "$(dirname "$0")/../third_party"
SYM_COMMIT=63659d9742145fe38f5a04081971d3ca3944c313
if [ ! -d kicad-symbols ]; then
  git clone --filter=blob:none --no-checkout https://gitlab.com/kicad/libraries/kicad-symbols.git kicad-symbols
fi
cd kicad-symbols
git sparse-checkout init --no-cone
git sparse-checkout set --stdin < ../../hardware/kicad_symbols_sparse.txt
git checkout -q "$SYM_COMMIT"
echo "kicad-symbols at $(git rev-parse --short HEAD)"

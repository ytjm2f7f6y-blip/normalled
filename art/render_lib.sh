#!/bin/bash
# Normalled: the patch library page (it shares the panel's parts).
set -euo pipefail
cd "$(dirname "$0")"
export NM_LAYOUT=layout_lib NM_BUILD=build_lib
python3 textures.py --px 4
python3 render.py panel --state bare --px 2 --samples 64
python3 render.py panel --state lit --px 2 --samples 32

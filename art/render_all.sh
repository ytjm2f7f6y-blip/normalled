#!/bin/bash
# Normalled: every piece of the plugin's art, then pack it into plugin/assets.
#   bash art/render_all.sh            (about an hour on two cores)
set -euo pipefail
cd "$(dirname "$0")"
# The parts: knobs, encoders and trimmers as filmstrips; the keys and the fader cap
python3 render.py sprites --px 2 --samples 64
python3 render.py strips --px 2 --samples 40
# The panel: bare, and with every lamp lit
python3 textures.py --px 4
python3 render.py panel --state bare --px 2 --samples 64
python3 render.py panel --state lit --px 2 --samples 32
# The library page
bash render_lib.sh
python3 pack_assets.py

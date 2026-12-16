#!/usr/bin/env bash
# Create or update the greybox level /Game/Maps/L_Prototype (editor must be closed).
exec "$(dirname "$0")/run-editor-python.sh" "$(dirname "$0")/make_prototype_map.py"

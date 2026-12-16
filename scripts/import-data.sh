#!/usr/bin/env bash
# Import Data/*.csv into Data Tables under /Game/Data (editor must be closed).
exec "$(dirname "$0")/run-editor-python.sh" "$(dirname "$0")/import_data.py"

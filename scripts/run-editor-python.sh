#!/usr/bin/env bash
# Run an editor Python script headless (editor must be closed). Usage: ./scripts/run-editor-python.sh <script.py>
set -euo pipefail
source "$(dirname "$0")/env.sh"
SCRIPT="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$UPROJECT" -run=pythonscript -script="$SCRIPT" \
  -unattended -nosplash -nullrhi -stdout -FullStdOutLogOutput

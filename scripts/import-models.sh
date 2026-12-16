#!/usr/bin/env bash
# Import Art/Models/*/<Name>.glb into Content/Models/<Name>/ (editor must be closed).
# Usage: ./scripts/import-models.sh [Name ...]   (no arguments = all models)
set -euo pipefail
cd "$(dirname "$0")/.."
YOSYP_MODELS="$*" ./scripts/run-editor-python.sh scripts/import_models.py

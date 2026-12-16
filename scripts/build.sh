#!/usr/bin/env bash
# Compile the C++ editor target. Usage: ./scripts/build.sh [Development|DebugGame] [extra UBT args]
set -euo pipefail
source "$(dirname "$0")/env.sh"
CONFIG="${1:-Development}"; shift || true
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" BetterCallYosypEditor Linux "$CONFIG" \
  -Project="$UPROJECT" -WaitMutex -NoHotReloadFromIDE "$@"

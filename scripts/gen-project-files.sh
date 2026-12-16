#!/usr/bin/env bash
# Generate VS Code workspace + compile_commands.json (for clangd / IntelliSense).
set -euo pipefail
source "$(dirname "$0")/env.sh"
"$UE_ROOT/Engine/Build/BatchFiles/Linux/GenerateProjectFiles.sh" -project="$UPROJECT" -game -vscode
"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" BetterCallYosypEditor Linux Development \
  -Project="$UPROJECT" -mode=GenerateClangDatabase -OutputDir="$PROJECT_ROOT"

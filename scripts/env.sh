#!/usr/bin/env bash
# Shared paths. Override UE_ROOT if the engine lives elsewhere.
export UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine}"
export PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export UPROJECT="$PROJECT_ROOT/BetterCallYosyp.uproject"

if [[ ! -x "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" ]]; then
  echo "Unreal Engine not found at UE_ROOT=$UE_ROOT (expected Engine/Binaries/Linux/UnrealEditor)" >&2
  return 1 2>/dev/null || exit 1
fi

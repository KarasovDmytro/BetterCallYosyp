#!/usr/bin/env bash
# Run the game standalone (no editor UI), on the NVIDIA GPU.
set -euo pipefail
source "$(dirname "$0")/env.sh"
export __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only
exec "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$UPROJECT" -game -windowed -ResX=1280 -ResY=720 -log "$@"

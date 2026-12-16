#!/usr/bin/env bash
# Launch Unreal Editor on the discrete NVIDIA GPU (laptop is in PRIME on-demand mode).
set -euo pipefail
source "$(dirname "$0")/env.sh"
export __NV_PRIME_RENDER_OFFLOAD=1
export __GLX_VENDOR_LIBRARY_NAME=nvidia
export __VK_LAYER_NV_optimus=NVIDIA_only
export DRI_PRIME=1
exec "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$UPROJECT" "$@"

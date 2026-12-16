#!/usr/bin/env bash
# Знімки екрана інтерфейсу (новий UMG + старий текстовий для порівняння) у Saved/Screenshots/YosypUI/.
# Потрібен рендер (вікно гри відкриється на ~20 с). Використання: ./scripts/ui-screens.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"
LOG="$PROJECT_ROOT/Saved/Logs/UIScreens.log"
export __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia __VK_LAYER_NV_optimus=NVIDIA_only
rm -f "$PROJECT_ROOT"/Saved/Screenshots/YosypUI/*.png
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$UPROJECT" /Game/Maps/L_Prototype -game -windowed -ResX=1600 -ResY=900 -nosound -unattended \
  -NoYosypAutoLoad -NoYosypPrologue -YosypSaveSlot=UIScreens \
  -ExecCmds="Automation RunTests BetterCallYosyp.Screens; Quit" -TestExit="Automation Test Queue Empty" > "$LOG" 2>&1 || true
ls -1 "$PROJECT_ROOT"/Saved/Screenshots/YosypUI/

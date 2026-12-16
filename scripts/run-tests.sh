#!/usr/bin/env bash
# Run the project's automation tests headless in the game on L_Prototype. Usage: ./scripts/run-tests.sh [filter]
set -euo pipefail
source "$(dirname "$0")/env.sh"
FILTER="${1:-BetterCallYosyp}"
LOG="$PROJECT_ROOT/Saved/Logs/Tests.log"
"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$UPROJECT" /Game/Maps/L_Prototype -game -nullrhi -nosound -unattended -NoYosypAutoLoad -NoYosypPrologue -YosypSaveSlot=AutomationTests \
  -stdout -FullStdOutLogOutput -ExecCmds="Automation RunTests $FILTER; Quit" -TestExit="Automation Test Queue Empty" > "$LOG" 2>&1 || true
grep -E "Test Completed|Result=|Error:|LogAutomationController|LogAutomationCommandLine" "$LOG" | grep -vi 'shader' || true
grep -q "Result={Success}" "$LOG" && ! grep -q "Result={Fail" "$LOG"

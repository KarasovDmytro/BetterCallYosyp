#!/usr/bin/env bash
# Перегенерувати 3D-моделі з Art/Models/<Name>/<Name>.sculta: <Name>.glb + preview.png.
# Обладнання — півот по центру дна (як у скрипті). Предмети з рядком «pivot: center» центруються
# по габаритах усієї моделі (як кубик-заглушка). Потім: ./scripts/import-models.sh
# Використання: ./scripts/build-models.sh [Name ...]   (без аргументів — усі моделі)
set -euo pipefail
cd "$(dirname "$0")/.."
SCULTA="${SCULTA:-sculta}"
TMP="${TMPDIR:-/tmp}"
names=("$@")
if [ ${#names[@]} -eq 0 ]; then
  for d in Art/Models/*/; do names+=("$(basename "$d")"); done
fi
for n in "${names[@]}"; do
  dir="Art/Models/$n"
  src="$dir/$n.sculta"
  if grep -q "pivot: center" "$src"; then
    centered="$TMP/sculta-$n.sculta"
    "$SCULTA" eval --json --scene "$src" | python3 -c '
import json, sys
parts = json.load(sys.stdin)["parts"]
lo = [min(p["bbox_min"][i] for p in parts.values()) for i in range(3)]
hi = [max(p["bbox_max"][i] for p in parts.values()) for i in range(3)]
c = [-(lo[i] + hi[i]) / 2 for i in range(3)]
src = open(sys.argv[1]).read()
moves = "".join("%s = %s | move(%.5f, %.5f, %.5f)\n" % (k, k, c[0], c[1], c[2]) for k in parts)
open(sys.argv[2], "w").write(src + "\n# центрування (build-models.sh)\n" + moves)
' "$src" "$centered"
    src="$centered"
  fi
  "$SCULTA" eval --strict --scene --out "$dir/$n.glb" --render "$dir/preview.png" --view iso "$src" > "$TMP/sculta-$n.log" 2>&1 \
    || { echo "FAIL $n"; cat "$TMP/sculta-$n.log"; exit 1; }
  echo "ok   $n"
done

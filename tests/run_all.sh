#!/usr/bin/env bash
set -euo pipefail
BIN=${1:?binary path required}
DIR=$(cd "$(dirname "$0")" && pwd)
total=0
for t in "$DIR"/integration/test_*.sh; do
  echo "== $(basename "$t") =="
  out=$(bash "$t" "$BIN") || { echo "$out"; exit 1; }
  echo "$out"
  n=$(grep -Eo 'PASS [0-9]+ checks' <<<"$out" | awk '{sum+=$2} END{print sum+0}')
  total=$((total+n))
done
echo "Integration: $total checks passed"
if (( total < 70 )); then echo "Integration check floor not met"; exit 1; fi

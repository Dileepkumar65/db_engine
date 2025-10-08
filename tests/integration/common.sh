#!/usr/bin/env bash
set -euo pipefail
checks=0
failures=0
run_db() { local db="$1"; local sql="$2"; printf "%b" "$sql" | "$BIN" "$db"; }
check_contains() { local out="$1"; local pat="$2"; local msg="$3"; checks=$((checks+1)); if grep -Fq -- "$pat" <<<"$out"; then echo "ok $checks - $msg"; else echo "not ok $checks - $msg (missing $pat)"; echo "$out"; failures=$((failures+1)); fi; }
check_not_contains() { local out="$1"; local pat="$2"; local msg="$3"; checks=$((checks+1)); if ! grep -Fq -- "$pat" <<<"$out"; then echo "ok $checks - $msg"; else echo "not ok $checks - $msg (unexpected $pat)"; echo "$out"; failures=$((failures+1)); fi; }
check_eq() { local a="$1"; local b="$2"; local msg="$3"; checks=$((checks+1)); if [[ "$a" == "$b" ]]; then echo "ok $checks - $msg"; else echo "not ok $checks - $msg expected=$b actual=$a"; failures=$((failures+1)); fi; }
finish() { if (( failures != 0 )); then echo "FAIL $failures/$checks"; exit 1; fi; echo "PASS $checks checks"; }

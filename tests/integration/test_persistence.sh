#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/persist.db"; rm -f "$DB"
sql="CREATE TABLE t (id INT PRIMARY KEY, name TEXT(8));\n"; for i in $(seq 1 500); do sql+="INSERT INTO t VALUES ($i, 'x');\n"; done; sql+=".exit\n"; run_db "$DB" "$sql" >/dev/null
out=$(run_db "$DB" "SELECT COUNT(*) FROM t;\nSELECT * FROM t;\n")
check_contains "$out" "(500)" "count 500 after reopen"
rows=$(grep -c '^(' <<<"$out"); check_eq "$rows" "501" "select returns 500 rows plus count"
out2=$(run_db "$DB" "SELECT COUNT(*) FROM t;\n")
check_contains "$out2" "(500)" "reopen twice stable"
check_contains "$out" "(500, x)" "last row persisted"
finish

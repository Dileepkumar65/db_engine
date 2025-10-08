#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/explain.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE t (id INT PRIMARY KEY, name TEXT(20));\nEXPLAIN SELECT * FROM t;\nEXPLAIN SELECT * FROM t WHERE id = 1;\nEXPLAIN SELECT * FROM t WHERE name = 'x';\nEXPLAIN SELECT * FROM t ORDER BY name DESC LIMIT 2;\n")
check_contains "$out" "OP_REWIND" "plain select rewinds"
check_contains "$out" "OP_FIND_KEY" "pk explain find key"
check_contains "$out" "OP_FILTER" "nonpk explain filter"
check_contains "$out" "OP_SORT_EMIT" "sort explain"
check_contains "$out" "Limit 2" "limit explain"
finish

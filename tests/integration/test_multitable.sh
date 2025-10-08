#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/multi.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE a (id INT PRIMARY KEY, v TEXT(10));\nCREATE TABLE b (id INT PRIMARY KEY, v TEXT(10));\nINSERT INTO a VALUES (1, 'aa');\nINSERT INTO b VALUES (1, 'bb');\nSELECT * FROM a;\nSELECT * FROM b;\nDROP TABLE a;\n.tables\n")
check_contains "$out" "(1, aa)" "table a row"
check_contains "$out" "(1, bb)" "table b row"
check_contains "$out" "b" "table b still listed"
post=$(tail -n 1 <<<"$out"); check_not_contains "$post" "a" "table a dropped"
out2=$(run_db "$DB" "SELECT * FROM b;\n")
check_contains "$out2" "(1, bb)" "b persists reopen"
check_contains "$out" "Executed." "ddl executed"
finish

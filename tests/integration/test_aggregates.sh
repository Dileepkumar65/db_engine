#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/aggs.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE t (id INT PRIMARY KEY, name TEXT(20), age INT);\nSELECT COUNT(*) FROM t;\nINSERT INTO t VALUES (1, 'c', 10);\nINSERT INTO t VALUES (2, 'a', 20);\nINSERT INTO t VALUES (3, 'b', 30);\nSELECT COUNT(*) FROM t;\nSELECT MIN(age) FROM t;\nSELECT MAX(age) FROM t;\nSELECT SUM(age) FROM t;\nSELECT AVG(age) FROM t;\nSELECT MIN(name) FROM t;\nSELECT MAX(name) FROM t;\nSELECT SUM(name) FROM t;\n")
check_contains "$out" "(0)" "count empty"
check_contains "$out" "(3)" "count populated"
check_contains "$out" "(10)" "min int"
check_contains "$out" "(30)" "max int"
check_contains "$out" "(60)" "sum int"
check_contains "$out" "(20)" "avg int"
check_contains "$out" "(a)" "min text"
check_contains "$out" "(c)" "max text"
check_contains "$out" "requires INT" "sum text error"
finish

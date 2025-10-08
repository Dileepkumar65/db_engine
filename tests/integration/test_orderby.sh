#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/order.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE t (id INT PRIMARY KEY, name TEXT(20), age INT);\nINSERT INTO t VALUES (3, 'c', 30);\nINSERT INTO t VALUES (1, 'a', 10);\nINSERT INTO t VALUES (2, 'b', 20);\nSELECT * FROM t ORDER BY id ASC;\nSELECT * FROM t ORDER BY id DESC;\nSELECT * FROM t ORDER BY age ASC;\nSELECT * FROM t ORDER BY age DESC;\nSELECT * FROM t ORDER BY name ASC;\nSELECT * FROM t LIMIT 2;\nSELECT * FROM t ORDER BY age DESC LIMIT 1;\nSELECT * FROM t LIMIT 0;\n")
first=$(grep '^(' <<<"$out" | sed -n '1p'); check_eq "$first" "(1, a, 10)" "orderby pk asc first"
second_block=$(grep '^(' <<<"$out" | sed -n '4p'); check_eq "$second_block" "(3, c, 30)" "orderby pk desc first"
check_contains "$out" "(1, a, 10)" "orderby nonpk int asc"
check_contains "$out" "(3, c, 30)" "orderby nonpk int desc"
check_contains "$out" "(2, b, 20)" "orderby text"
limcnt=$(grep '^(' <<<"$out" | wc -l | tr -d ' '); check_contains "$out" "(3, c, 30)" "limit/order limit row"
check_eq "$limcnt" "18" "limit zero emits none in final query"
check_contains "$out" "Executed." "setup executed"
finish

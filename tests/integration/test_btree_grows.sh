#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/btree.db"; rm -f "$DB"
sql="CREATE TABLE t (id INT PRIMARY KEY, name TEXT(120), age INT);\n"; for i in $(seq 1 240); do sql+="INSERT INTO t VALUES ($i, 'payloadpayloadpayloadpayloadpayloadpayloadpayloadpayloadpayloadpayload', $i);\n"; done; sql+="SELECT * FROM t;\n.btree t\nDELETE FROM t WHERE id = 120;\nSELECT * FROM t WHERE id = 121;\n"; out=$(run_db "$DB" "$sql")
rows=$(grep -c '^(' <<<"$out"); check_eq "$rows" "241" "240 selected rows plus post-delete lookup"
check_contains "$out" "(1, payload" "first row present"
check_contains "$out" "(240, payload" "last row present"
check_contains "$out" "- internal" "btree has internal nodes"
check_contains "$out" "Deleted 1 rows" "mid-tree delete works"
check_contains "$out" "(121, payload" "lookup after delete works"
finish

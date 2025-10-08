#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/errors.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE users (id INT PRIMARY KEY, name TEXT(10))\nCREATE TABLE foo (id INT);\nSELECT FROM users;\nINSERT INTO users;\nSELECT * FROM;\nSELECT * FROM users WHERE;\nSELECT * FROM missing;\nCREATE TABLE bad (id TEXT(3) PRIMARY KEY);\n")
check_contains "$out" "Executed." "missing semicolon accepted"
check_contains "$out" "has no valid primary key" "no pk clean error"
check_contains "$out" "parse error" "parse errors labelled"
check_contains "$out" "expected select column" "select from users error"
check_contains "$out" "expected VALUES" "insert no values error"
check_contains "$out" "expected table name" "select from no table error"
check_contains "$out" "expected column name" "incomplete predicate error"
check_contains "$out" "PRIMARY KEY must be INT" "text pk rejected"
finish

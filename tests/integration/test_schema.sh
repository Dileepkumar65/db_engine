#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/schema.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE nopk (id INT);\nCREATE TABLE users (id INT PRIMARY KEY, name TEXT(12));\nCREATE TABLE users (id INT PRIMARY KEY);\n.schema\n.schema users\n.schema --json\nDROP TABLE users;\n.tables\nCREATE TABLE bad (id BLOB PRIMARY KEY);\n")
check_contains "$out" "has no valid primary key" "missing pk error"
check_contains "$out" "Executed." "create executed"
check_contains "$out" "table already exists" "duplicate table error"
check_contains "$out" "CREATE TABLE users" "schema prints users"
check_contains "$out" '"name": "users"' "json includes users"
check_contains "$out" "unknown" "unknown type error"
last=$(tail -n 3 <<<"$out")
check_not_contains "$last" "users" "drop removed users from later tables"
check_contains "$out" "TEXT(12)" "text size displayed"
finish

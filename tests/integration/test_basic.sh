#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/basic.db"; rm -f "$DB"
out=$(run_db "$DB" "CREATE TABLE users (id INT PRIMARY KEY, name TEXT(20), age INT);\nINSERT INTO users VALUES (1, 'a', 10);\nINSERT INTO users VALUES (2, 'b', 20);\nINSERT INTO users VALUES (3, 'c', 30);\nINSERT INTO users VALUES (4, 'd', 40);\nINSERT INTO users VALUES (5, 'e', 50);\nSELECT * FROM users;\n.exit\n")
check_contains "$out" "Executed." "create/insert executed"
for i in 1 2 3 4 5; do check_contains "$out" "($i," "row $i selected"; done
out2=$(run_db "$DB" "SELECT * FROM users;\n.tables\n")
check_contains "$out2" "users" "tables lists users"
check_contains "$out2" "(5, e, 50)" "reopen persisted row"
finish

#!/usr/bin/env bash
set -euo pipefail
BIN=$1; DIR=$(cd "$(dirname "$0")" && pwd); source "$DIR/common.sh"; DB="$DIR/where.db"; rm -f "$DB"
setup="CREATE TABLE users (id INT PRIMARY KEY, name TEXT(20), age INT);\nINSERT INTO users VALUES (1, 'ann', 10);\nINSERT INTO users VALUES (2, 'bob', 20);\nINSERT INTO users VALUES (3, 'cat', 30);\nINSERT INTO users VALUES (4, 'dan', 40);\n"
out=$(run_db "$DB" "$setup\nEXPLAIN SELECT * FROM users WHERE id = 3;\nSELECT * FROM users WHERE id = 3;\nEXPLAIN SELECT * FROM users WHERE age = 20;\nSELECT * FROM users WHERE age = 20;\nSELECT * FROM users WHERE name = 'ann';\nSELECT * FROM users WHERE name != 'ann';\nSELECT * FROM users WHERE age < 30;\nSELECT * FROM users WHERE age <= 20;\nSELECT * FROM users WHERE age > 20;\nSELECT * FROM users WHERE age >= 30;\nSELECT * FROM users WHERE age >= 20 AND name = 'cat';\nSELECT * FROM users WHERE age = 10 OR name = 'dan';\n")
check_contains "$out" "OP_FIND_KEY" "pk equality fast path"
check_contains "$out" "(3, cat, 30)" "pk equality result"
check_contains "$out" "OP_FILTER" "non-pk filter plan"
check_contains "$out" "(2, bob, 20)" "non-pk int result"
check_contains "$out" "(1, ann, 10)" "text equality"
check_contains "$out" "(4, dan, 40)" "text inequality/includes dan"
check_contains "$out" "(1, ann, 10)" "less than result"
check_contains "$out" "(2, bob, 20)" "less equal result"
check_contains "$out" "(4, dan, 40)" "greater than result"
check_contains "$out" "(3, cat, 30)" "greater equal result"
check_contains "$out" "(3, cat, 30)" "AND result"
check_contains "$out" "(4, dan, 40)" "OR result"
finish

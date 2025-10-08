# Changelog

- Rebuilt db_engine v2 in C++17 with RAII Pager, POD catalog, typed schema/value row codec, hand-written lexer/parser, bytecode VM, and multi-table support.
- Ported the v1 B+ tree layout and algorithms, including leaf splits, internal splits, parent pointers, next-leaf links, and root height growth.
- Page size remains 4096 bytes. MAX_TABLES is 4 and MAX_COLUMNS is 8; the catalog is 1616 bytes and fits in page 0.
- Added integration/unit test harnesses, Makefile build path using g++ directly, ASan/UBSan target, and CI workflow.

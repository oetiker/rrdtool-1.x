#!/usr/bin/env bash
set -eu

# GCC paths can be relative and LLVM paths absolute. A file with no
# GCC line observations must retain its LLVM misses.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/gcc" <<'GCC'
SF:./src/shared.c
DA:1,0
LF:1
LH:0
end_of_record
SF:fuzz/missed.c
LF:0
LH:0
end_of_record
GCC
cat > "$tmp/llvm" <<'LLVM'
SF:/build/src/shared.c
DA:1,4
DA:2,0
LF:2
LH:1
end_of_record
SF:/build/fuzz/mixed.c
DA:1,1
DA:2,0
DA:3,0
BRDA:1,0,0,1
BRF:1
BRH:1
LF:3
LH:1
end_of_record
SF:/build/fuzz/missed.c
DA:1,0
LF:1
LH:0
end_of_record
LLVM
awk -v root=/build -f fuzz/coverage.awk "$tmp/gcc" "$tmp/llvm" > "$tmp/actual"
diff -u - "$tmp/actual" <<'EXPECTED'
SF:/build/src/shared.c
DA:1,4
LF:1
LH:1
end_of_record
SF:/build/fuzz/mixed.c
DA:1,1
DA:2,0
DA:3,0
LF:3
LH:1
end_of_record
SF:/build/fuzz/missed.c
DA:1,0
LF:1
LH:0
end_of_record
EXPECTED

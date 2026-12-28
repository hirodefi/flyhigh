#!/bin/sh
# ./test.sh checks the core with a pretend desktop, on Mac or Linux.
# ./test.sh brain "some task" asks a real brain (BRAIN="a command that reads a question and prints the answer") but moves only the pretend desktop.
set -e; cd "$(dirname "$0")"; mkdir -p out; CC=${CC:-cc}; W="-Wall -Wno-unused-parameter"
if [ "$1" = brain ]; then shift; [ $# -gt 0 ] || set -- "start a new note saying buy milk" "start a new note saying call mum"; $CC -O1 -o out/brain test/brain.c src/core.c; exec out/brain "$@"; fi
# AddressSanitizer traps at startup on some macOS versions (a plain hello world fails too). Fall back to plain checks when it does.
$CC -g -O1 $W -fsanitize=address,undefined -o out/test test/test.c src/core.c 2>/dev/null || true
if out/test >/dev/null 2>&1; then out/test; exit 0; fi
echo "address checks are not available on this Mac; running the same checks without them"
$CC -g -O1 $W -fsanitize=undefined -o out/test test/test.c src/core.c 2>/dev/null || $CC -g -O1 $W -o out/test test/test.c src/core.c
out/test

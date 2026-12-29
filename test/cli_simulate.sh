#!/bin/sh
# The binary against its own slave: the end-to-end path in one process.
set -eu
BIN="$1"
OUT="$("$BIN" --simulate)"
echo "$OUT"
echo "$OUT" | grep -q 'ok=1' || { echo "the simulated run did not come out as expected" >&2; exit 1; }
echo "$OUT" | grep -q 'state=operational' || { echo "NMT start did not take effect" >&2; exit 1; }
echo "$OUT" | grep -q 'aborts=2' || { echo "the two aborts were not both raised" >&2; exit 1; }

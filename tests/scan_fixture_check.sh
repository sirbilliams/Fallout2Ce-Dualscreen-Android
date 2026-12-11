#!/bin/sh
# Runs the scanner in folder mode over a fixture and checks its exit code and output.
# usage: scan_fixture_check.sh <fallout2-ce> <fixture dir> <expected exit code> <grep -E pattern that must match> [pattern that must not match]
binary=$1
fixture=$2
expected=$3
present=$4
absent=$5

output=$("$binary" "--scan-unimplemented-folder=$fixture" --scan-unimplemented-exit 2>&1)
code=$?
echo "$output"

if [ "$code" -ne "$expected" ]; then
    echo "FAIL: exit code $code, expected $expected"
    exit 1
fi
if ! printf '%s\n' "$output" | grep -E -q "$present"; then
    echo "FAIL: output lacks /$present/"
    exit 1
fi
if [ -n "$absent" ] && printf '%s\n' "$output" | grep -E -q "$absent"; then
    echo "FAIL: output has /$absent/"
    exit 1
fi
exit 0

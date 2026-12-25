#!/usr/bin/env bash
#
# run_all.sh — build every lab and check its output with run_lab.sh.
#
# Usage:  ci/run_all.sh [lab_dir ...]     (default: every lab)
#
# Carries on after a failure, so one run reports every lab that is broken,
# then exits non-zero. Compiler warnings count as errors.

set -uo pipefail
cd "$(dirname "$0")/.."
[ $# -gt 0 ] || set -- lab*/

on_actions() { [ "${GITHUB_ACTIONS:-}" = true ]; }

build() {
    cmake -S "$1" -B "$1/build" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON &&
        cmake --build "$1/build" --config Release
}

results=""
failed=0
for lab in "$@"; do
    lab=${lab%/}
    if on_actions; then echo "::group::$lab"; else echo "=== $lab"; fi
    result=pass
    if ! build "$lab"; then
        result="FAIL (build)"
        if on_actions; then echo "::error title=$lab::build failed"; fi
    elif ! bash ci/run_lab.sh "$lab"; then
        result="FAIL (output)"
    fi
    if on_actions; then echo "::endgroup::"; fi
    [ "$result" = pass ] || failed=$((failed + 1))
    results="$results$result  $lab"$'\n'
done

echo
printf '%s' "$results"
echo "$# labs, $failed failed"
[ "$failed" -eq 0 ]

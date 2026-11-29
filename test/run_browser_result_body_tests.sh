#!/bin/sh
set -eu
test_dir=$(dirname "$0")
node "$test_dir/browser_result_body_test.js"
if [ "${1:-}" = "--browser" ]; then
  shift
  python3 "$test_dir/browser_result_body_live.py" "$@"
fi

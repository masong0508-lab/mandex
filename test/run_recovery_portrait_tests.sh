#!/bin/sh
set -eu
cd "$(dirname "$0")"
node browser_recovery_portrait_test.js
if [ "${1:-}" = "--browser" ]; then
  shift
  python3 browser_recovery_portrait_live.py "$@"
fi

#!/bin/sh
set -eu
cd "$(dirname "$0")"
node browser_recovery_presentation_test.js
node browser_recovery_sleepers_test.js
if [ "${1:-}" = "--browser" ]; then
  shift
  python3 browser_recovery_presentation_live.py "$@"
fi

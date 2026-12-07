#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

require_live=${MANDEX_REQUIRE_LIVE_BROWSER:-0}
node_flags=()
for flag in "$@"; do
  case "$flag" in
    --require-live) require_live=1 ;;
    --benchmark) node_flags+=("$flag") ;;
    *) echo "Usage: $0 [--require-live] [--benchmark]" >&2; exit 2 ;;
  esac
done

node browser_tile_word_test.js
node browser_destruction_grid_test.js
node browser_impact_bounds_test.js
node browser_frame_work_test.js "${node_flags[@]}"
python3 browser_cloud_cull_test.py --check-scope
if [[ "$require_live" == 1 ]]; then
  python3 browser_cloud_cull_test.py
else
  echo "Browser Canvas gate skipped locally. Use --require-live to require Chromium."
fi

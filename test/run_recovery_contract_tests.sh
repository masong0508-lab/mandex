#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for mode in float fixed; do
  flags=''
  if [ "$mode" = fixed ]; then flags=-DMX_FIXED; fi
  cc -std=gnu99 -O1 $flags -Icore test/contract_snapshot.c -lm -o "$tmp/native"
  "$tmp/native" > "$tmp/native.ndjson"
  cmp test/fixtures/contracts_native.ndjson "$tmp/native.ndjson"
done
node test/contract_snapshot.js > "$tmp/web.ndjson"
cmp test/fixtures/contracts_web.ndjson "$tmp/web.ndjson"
echo '96 raw and loaded contracts match PRs 58 and 59 (browser, float and fixed)'

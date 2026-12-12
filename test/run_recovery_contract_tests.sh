#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 test/archive_save_test.py
node tools/contract_pack.js --check
node test/contract_complex_test.js
node test/contract_awards_test.js
node test/contract_perfect_test.js
cc -std=gnu99 -O1 -Icore test/contract_disjoint_test.c -lm -o "$tmp/disjoint"
"$tmp/disjoint"
cc -std=gnu99 -O1 -Ids/source -Icore test/contract_nav_test.c core/mx_meta.c core/mx.c -lm -o "$tmp/nav"
"$tmp/nav"
node tools/render_contract_music.js "$tmp/audio"
cmp web/audio/manifest.json "$tmp/audio/manifest.json"
node test/contract_music_test.js "$tmp/audio"
for mode in float fixed; do
  flags=''
  if [ "$mode" = fixed ]; then flags=-DMX_FIXED; fi
  cc -std=gnu99 -O1 $flags -Icore test/contract_snapshot.c -lm -o "$tmp/native"
  "$tmp/native" > "$tmp/native.ndjson"
  cmp test/fixtures/contracts_native.ndjson "$tmp/native.ndjson"
  cc -std=gnu99 -O1 $flags -Icore test/contract_progress_test.c core/mx.c core/mx_meta.c -lm -o "$tmp/progress"
  "$tmp/progress"
  cc -std=gnu99 -O1 $flags -Icore test/contract_tube_test.c core/mx.c -lm -o "$tmp/tubes"
  "$tmp/tubes"
done
node test/contract_snapshot.js > "$tmp/web.ndjson"
cmp test/fixtures/contracts_web.ndjson "$tmp/web.ndjson"
echo '96 raw and loaded contracts match PRs 58 and 59; 480 contracts checked for disjoint layouts and expansion loads'

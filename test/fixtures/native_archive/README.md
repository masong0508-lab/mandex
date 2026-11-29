# Native archive save fixtures

Each hex file contains the exact journal bytes produced by the corresponding archived C writer. The embedded raw payload also serves as the DS fixture. The test constructs cartridge capacity and VMU block padding around the original bytes.

| File | Archived writer commit | Payload bytes | Journal bytes |
| --- | --- | ---: | ---: |
| pr58.hex | a74786fa3a62a60b56f45118a3a0e3bea7b087c7 | 496 | 508 |
| pr59.hex | 3bb22e64cc7d7711ef0fb21bcb31339fa1efdbec | 736 | 748 |

To reproduce one fixture, set `revision` and `origin` to the commit and origin in its row (for example `origin=pr58`), and run the following from the repository root with that commit available locally.

```sh
tmpdir=$(mktemp -d)
git archive "$revision" core | tar -xC "$tmpdir"
cc -std=gnu99 -ffunction-sections -Wl,--gc-sections -I"$tmpdir/core" \
   test/archive_save_probe.c "$tmpdir/core/mx_meta.c" -lm -o "$tmpdir/writer"
"$tmpdir/writer" "$origin" > "$tmpdir/fixture.bin"
python3 -c 'import sys; from pathlib import Path; assert Path(sys.argv[1]).read_bytes() == bytes.fromhex(Path(sys.argv[2]).read_text())' \
   "$tmpdir/fixture.bin" "test/fixtures/native_archive/$origin.hex"
```

`test/archive_save_test.py` requires only the current checkout, Python 3 and the host C compiler. It compiles the current production reader, loads each converted save, and checks all decoded fields against a current native save with the expected progression.

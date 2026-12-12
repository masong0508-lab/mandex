#!/usr/bin/env python3
"""Recover a known PR 58 or PR 59 native save into a separate current console save."""
import argparse
from pathlib import Path
import struct
import zlib

# The v2 writers share a layout and have no archive identifier. Only the player
# can select the mapping. The stored count must then match that choice.
ARCHIVES = {'pr58': (84, 1110), 'pr59': (132, 1134)}
STORY = 60
CURRENT_LEVELS = 1590
CART_BYTES = 8192
BLOCK_BYTES = 512


def with_crc(data):
    return data + struct.pack('<I', zlib.crc32(data))


def check_crc(data, name):
    if len(data) < 4 or zlib.crc32(data[:-4]) != struct.unpack_from('<I', data, len(data) - 4)[0]:
        raise ValueError(name + ' checksum mismatch')


def recover_payload(raw, source):
    count, first = ARCHIVES[source]
    if raw[:6] != b'MXS1\x02' + bytes([count]):
        raise ValueError('expected an original v2 MXS1 payload from ' + source)
    check_crc(raw, 'MXS1')
    # core/mx_meta.c v2: header, 15 u32 counters, stars, achievements and
    # outfit, best scores, one options byte, CRC. v4 widens count to u16 and
    # appends the presentation byte (all defaults for an archived save).
    counters = raw[6:66]
    stars = raw[66:66 + count]
    awards = raw[66 + count:71 + count]
    scores = raw[71 + count:-5]
    options = raw[-5]
    last_tool = 7 if source == 'pr58' else 6
    if (max(stars) > 3 or awards[4] >= 16 or int.from_bytes(awards[:4], 'little') >> 25
            or options >> 5 or ((options >> 1) & 7) > last_tool
            or any(v > 0x7fffffff for (v,) in struct.iter_unpack('<I', counters + scores))):
        raise ValueError('field values outside the original archive save format')

    def remap(records, width):
        current = bytearray(CURRENT_LEVELS * width)
        current[:STORY * width] = records[:STORY * width]
        current[first * width:(first + count - STORY) * width] = records[STORY * width:]
        return current

    header = struct.pack('<4sBH', b'MXS1', 4, CURRENT_LEVELS)
    return with_crc(header + counters + remap(stars, 1) + awards
                    + remap(scores, 4) + bytes([options, 0]))


def convert(data, source):
    count, _ = ARCHIVES[source]
    size = 76 + 5 * count
    if data.startswith(b'MXS1'):
        if len(data) not in (size, CART_BYTES):
            raise ValueError('expected an exact archive payload or an 8192-byte DS cartridge dump')
        payload = recover_payload(data[:size], source)
        # The new record grows into EEPROM space formerly outside the payload.
        # Keep every cartridge byte after the new record, at its original offset.
        tail = data[len(payload):] if len(data) == CART_BYTES else bytes(CART_BYTES - len(payload))
        return payload + tail, 'DS cartridge. The new record occupies bytes 0 through %d.' % (len(payload) - 1)

    if data.startswith(b'MXJ1'):
        length = size + 12
        disk_length = (length + BLOCK_BYTES - 1) // BLOCK_BYTES * BLOCK_BYTES
        if len(data) not in (length, disk_length) or any(data[length:]):
            raise ValueError('expected one exact 3DS journal or one zero-padded Dreamcast VMU file')
        check_crc(data[:length], 'MXJ1')
        record = with_crc(data[:8] + recover_payload(data[8:length - 4], source))
        generation = int.from_bytes(data[4:8], 'little')
        if len(data) == length:
            return record, '3DS journal, generation %d.' % generation
        return record + bytes(-len(record) % BLOCK_BYTES), 'VMU file, generation %d.' % generation
    raise ValueError('unrecognized file. Supply a raw DS save or an extracted 3DS/VMU journal slot')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', '--origin', choices=ARCHIVES, required=True,
                        help='the archive build that wrote the original file')
    parser.add_argument('input', type=Path)
    parser.add_argument('output', type=Path, help='new file to create')
    args = parser.parse_args()
    try:
        with args.input.open('rb') as src:
            data = src.read(CART_BYTES + 1)
        if len(data) > CART_BYTES:
            raise ValueError('file exceeds 8192 bytes. Extract the native save from its container')
        result, kind = convert(data, args.source)
        out = args.output.open('xb')  # includes same-file, hard-link and symlink cases
        try:
            with out:
                out.write(result)
        except OSError:
            args.output.unlink()
            raise
    except (OSError, ValueError) as error:
        parser.exit(1, '%s: %s\n' % (parser.prog, error))
    print('Wrote %s (%d bytes). %s' % (args.output, len(result), kind))


if __name__ == '__main__':
    main()

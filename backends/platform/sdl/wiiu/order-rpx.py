#!/usr/bin/env python3
"""Keep RPX reads forward and fit text plus temporary relocations in Aroma's code heap."""
import argparse
import struct
import zlib
from pathlib import Path

SECTION = struct.Struct(">10I")
IMPORTS = 0x80000002
EXPORTS = 0x80000001
CRCS = 0x80000003
FILEINFO = 0x80000004
RELA = 4
ALLOC = 2
DEFLATED = 0x08000000
LOAD_BASE = 0xC0000000
MIB = 1024 * 1024
# MochaPayload sets max_codesize to 64 MiB for homebrew. Leave 2 MiB for
# heap tracking, module records and other loader allocations.
CODE_BUDGET = 62 * MIB


def order_metadata(source):
    if source[:7] != b"\x7fELF\x01\x02\x01" or source[16:20] != b"\xfe\x01\x00\x14":
        raise ValueError("expected a big-endian PowerPC RPX")
    table, = struct.unpack_from(">I", source, 32)
    stride, count = struct.unpack_from(">HH", source, 46)
    if stride != SECTION.size or table + count * stride > len(source):
        raise ValueError("invalid section table")

    # Cafe processes allocated data first, then loader sections in section
    # index order, then text. elf2rpl 1.3.4 moves imports behind the string
    # tables on disk, which can force a backward read across a 4 MiB window.
    group = []
    for index in range(count):
        _, kind, flags, _, offset, size, *_ = SECTION.unpack_from(source, table + index * stride)
        if size and kind != 8 and flags & 2 and not flags & 1:
            if kind in (IMPORTS, EXPORTS) or not flags & 4:
                group.append((offset, size, index))
    if not group:
        raise ValueError("missing RPX loader metadata")

    physical = sorted(group)
    start = physical[0][0]
    end = start
    for offset, size, _ in physical:
        if offset != end or offset + size > len(source):
            raise ValueError("unexpected elf2rpl metadata layout")
        end += size
    if start < table + count * stride:
        raise ValueError("metadata overlaps section headers")

    result = bytearray(source)
    cursor = start
    for offset, size, index in group:
        result[cursor:cursor + size] = source[offset:offset + size]
        struct.pack_into(">I", result, table + index * stride + 16, cursor)
        cursor += size
    return result


def sections(blob):
    table, = struct.unpack_from(">I", blob, 32)
    count, = struct.unpack_from(">H", blob, 48)
    return [list(SECTION.unpack_from(blob, table + i * SECTION.size)) for i in range(count)]


def code_usage(blob):
    # LiSetupOneRPL allocates the whole span of non-allocated sections in
    # the code heap, in addition to the decompressed text. FILEINFO.tempSize
    # is an upper bound based on *uncompressed* sizes, not this allocation.
    headers = sections(blob)
    info = headers[-1]
    if info[1] != FILEINFO or info[2] or info[5] != 96:
        raise ValueError("expected elf2rpl 4.2 file info")
    text, = struct.unpack_from(">I", blob, info[4] + 4)
    ranges = [(h[4], h[4] + h[5]) for h in headers if h[5] and not h[2] & ALLOC
              and h[1] not in (8, FILEINFO, CRCS)]
    span = max(end for _, end in ranges) - min(start for start, _ in ranges) if ranges else 0
    return ((text + 127) & ~127) + ((span + 127) & ~127)


def fit_code_heap(blob):
    usage = code_usage(blob)
    if usage <= CODE_BUDGET:
        return blob

    # Keep every relocation. Allocate the largest tables as read-only loader
    # data, which Cafe places in the data area. They must be uncompressed:
    # both the allocated-section reader and the relocation pass interpret
    # SHF_DEFLATED. Keep small tables in their normal temporary buffer.
    headers = sections(blob)
    crc, info = headers[-2:]
    if crc[1] != CRCS or crc[2] or crc[5] != 4 * len(headers):
        raise ValueError("invalid RPX CRC table")
    load_size, align, temp = struct.unpack_from(">3I", blob, info[4] + 20)
    if align != 32 or load_size % align:
        raise ValueError("unexpected RPX loader alignment")
    moved = {}
    for i in sorted(range(len(headers)), key=lambda i: headers[i][5], reverse=True):
        h = headers[i]
        if h[1] != RELA or h[2] & ALLOC or not h[5]:
            continue
        if h[2] not in (0, DEFLATED) or h[3] or h[8] != 4 or h[9] != 12:
            raise ValueError("unexpected relocation format")
        data = blob[h[4]:h[4] + h[5]]
        if h[2] & DEFLATED:
            expected, = struct.unpack_from(">I", data)
            data = zlib.decompress(data[4:])
            if len(data) != expected:
                raise ValueError("invalid relocation size")
        checksum, = struct.unpack_from(">I", blob, crc[4] + 4 * i)
        if len(data) % 12 or zlib.crc32(data) != checksum:
            raise ValueError("invalid relocation table")
        moved[i] = data
        h[2], h[3] = ALLOC, LOAD_BASE + load_size
        load_size += (len(data) + align - 1) & -align
        temp -= len(data) + 128
        usage -= h[5]
        if usage <= CODE_BUDGET:
            break

    # Repack in the loader's four passes, preserving all section indices.
    table, = struct.unpack_from(">I", blob, 32)
    result = bytearray(blob[:info[4] + info[5]])
    for group in range(4):
        for i, h in enumerate(headers):
            kind, flags, _, offset, size = h[1:6]
            if not size or kind in (8, CRCS, FILEINFO):
                continue
            if not flags & ALLOC:
                phase = 3
            elif flags & 1:
                phase = 0
            elif kind in (IMPORTS, EXPORTS) or not flags & 4:
                phase = 1
            else:
                phase = 2
            if phase != group:
                continue
            data = moved[i] if i in moved else memoryview(blob)[offset:offset + size]
            h[4], h[5] = len(result), len(data)
            SECTION.pack_into(result, table + i * SECTION.size, *h)
            result.extend(data)

    struct.pack_into(">3I", result, info[4] + 20, load_size, align, temp)
    struct.pack_into(">I", result, crc[4] + crc[5] - 4,
                     zlib.crc32(result[info[4]:info[4] + info[5]]))
    if code_usage(result) > CODE_BUDGET:
        raise ValueError("RPX exceeds the Wii U code heap budget even after moving relocations")
    print(f"RPX code + temporary tables: {code_usage(blob)/MIB:.2f} -> "
          f"{code_usage(result)/MIB:.2f} MiB, moved sections {list(moved)}")
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_bytes(fit_code_heap(order_metadata(args.source.read_bytes())))

#!/usr/bin/env python3
"""Check an elf2rpl 1.3.4 output and the corresponding Wii U package input."""
import argparse
from pathlib import Path
import runpy
import struct
import zlib

parser = argparse.ArgumentParser()
parser.add_argument("raw", type=Path)
parser.add_argument("rpx", type=Path)
args = parser.parse_args()
layout = runpy.run_path(str(Path(__file__).resolve().parents[2] / "order-rpx.py"))
raw, rpx = args.raw.read_bytes(), args.rpx.read_bytes()
old, new = map(layout["sections"], (raw, rpx))
assert raw[:52] == rpx[:52] and len(old) == len(new)


def contents(blob, h):
    data = blob[h[4]:h[4] + h[5]] if h[1] != 8 else b""
    if h[2] & 0x08000000:
        size, = struct.unpack_from(">I", data)
        data = zlib.decompress(data[4:])
        assert len(data) == size
    return data


crcs = contents(rpx, new[-2])
info = contents(rpx, new[-1])
old_info = contents(raw, old[-1])
assert old_info[:20] == info[:20] and old_info[24:28] == info[24:28] and old_info[32:] == info[32:]
text, _, data_size, _, load_size, _, temp_size = struct.unpack_from(">7I", info, 4)
reads = [[], [], [], []]
ranges = []
temp = 128  # elf2rpl counts the null section in its per-section overhead.
moved = []
for i, (a, b) in enumerate(zip(old, new)):
    _, kind, flags, addr, off, size, link, target, align, entry = b
    assert a[:2] == b[:2] and a[6:] == b[6:]
    if i == len(new) - 2:
        continue
    data = contents(rpx, b)
    assert zlib.crc32(data) == struct.unpack_from(">I", crcs, 4 * i)[0]
    if i == len(new) - 1:
        continue
    assert contents(raw, a) == data, i
    if a[2:4] != b[2:4]:
        assert kind == 4 and not a[2] & 2 and flags == 2 and entry == 12 and size % 12 == 0
        moved.append(i)
    else:
        assert a[5] == size
    if not size or kind == 8:
        continue
    if not flags & 2:
        phase = 3
        temp += len(data) + 128
    elif flags & 1:
        phase = 0
    elif flags & 4 and kind not in (0x80000001, 0x80000002):
        phase = 2
    else:
        phase = 1
        assert addr % max(1, align) == 0 and 0xc0000000 <= addr < addr + len(data) <= 0xc0000000 + load_size
        ranges.append((addr, addr + len(data)))
    reads[phase].append((off, off + size))

assert temp == temp_size
ranges.sort()
assert all(a[1] <= b[0] for a, b in zip(ranges, ranges[1:]))
end = new[-1][4] + new[-1][5]
for phase in reads:
    for start, stop in phase:
        assert start == end and start < stop <= len(rpx), (start, stop, end)
        end = stop
assert end == len(rpx)
span = reads[3][-1][1] - reads[3][0][0] if reads[3] else 0
usage = sum((n + 127) // 128 * 128 for n in (span, text))
assert usage == layout["code_usage"](rpx) <= 62 * 1024**2
ordered = layout["order_metadata"](raw)
if layout["code_usage"](ordered) <= 62 * 1024**2:
    assert not moved and rpx == ordered
else:
    assert moved
# A build whose code alone exceeds the budget must never be packaged.
struct.pack_into(">I", ordered, old[-1][4] + 4, 64 * 1024**2)
try:
    layout["fit_code_heap"](ordered)
except ValueError as exc:
    assert "exceeds" in str(exc)
else:
    raise AssertionError("oversize RPX accepted")
print(f"PASS: {len(new)} sections, CRCs, all payloads, load bounds, forward reads, overflow rejection")
print(f"Moved RELA indices {moved}, text {text}, temp span {span}, rounded code use {usage}, load {load_size}")

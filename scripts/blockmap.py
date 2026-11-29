#!/usr/bin/env python3
"""Block map of a file, for updates that download only the parts that changed.

    blockmap.py <file> [<out>]        writes <file>.blockmap (or <out>)
    blockmap.py --plan <old> <map>    prints how much an update from <old> needs

The game (GameOS/gameos/update/gos_update_delta.cpp) reads the map of the new
release's AppImage, finds every block it already has anywhere in the old
AppImage (rolling checksum, then SHA-256) and downloads only the others with
HTTP range requests.

Format (little endian):
    "MC2BLOCKMAP1\\n"
    u64 file size, u32 block size, u32 block count
    per block: u32 weak checksum, 16 bytes of the block's SHA-256
The last block may be shorter than the block size.
"""

import hashlib
import itertools
import struct
import sys

MAGIC = b"MC2BLOCKMAP1\n"
BLOCK = 64 * 1024


def weak(data):
    """rsync-style checksum: a = sum of bytes, b = sum of running a (16 bits each)."""
    a = b = 0
    n = len(data)
    for i, c in enumerate(data):
        a += c
        b += (n - i) * c
    return (a & 0xFFFF) | ((b & 0xFFFF) << 16)


def weak_fast(data):
    # Same value as weak(): b = sum((n - i) * c) is the sum of the running sums
    return (sum(data) & 0xFFFF) | ((sum(itertools.accumulate(data)) & 0xFFFF) << 16)


def write_map(path, out):
    blocks = []
    size = 0
    with open(path, "rb") as f:
        while True:
            data = f.read(BLOCK)
            if not data:
                break
            size += len(data)
            blocks.append(struct.pack("<I", weak_fast(data)) + hashlib.sha256(data).digest()[:16])
    with open(out, "wb") as f:
        f.write(MAGIC)
        f.write(struct.pack("<QII", size, BLOCK, len(blocks)))
        for b in blocks:
            f.write(b)
    return size, len(blocks)


def read_map(path):
    with open(path, "rb") as f:
        data = f.read()
    if not data.startswith(MAGIC):
        sys.exit("not a block map: " + path)
    size, bs, count = struct.unpack_from("<QII", data, len(MAGIC))
    off = len(MAGIC) + 16
    blocks = []
    for i in range(count):
        w, = struct.unpack_from("<I", data, off)
        blocks.append((w, data[off + 4:off + 20]))
        off += 20
    return size, bs, blocks


def plan(old_path, map_path):
    """Reference of the game's search, for trying a map out (needs numpy)."""
    import numpy as np
    size, bs, blocks = read_map(map_path)
    full = [i for i in range(len(blocks)) if i < len(blocks) - 1 or size % bs == 0]
    want = {}
    for i in full:
        want.setdefault(blocks[i][0], []).append(i)
    raw = open(old_path, "rb").read()
    n = len(raw)
    found = set()
    keys = np.array(sorted(want), dtype=np.int64)
    nxt = 0
    chunk = 16 * 1024 * 1024
    for base in range(0, max(0, n - bs + 1), chunk):
        end = min(n, base + chunk + bs - 1)
        c = np.frombuffer(raw, dtype=np.uint8, count=end - base, offset=base).astype(np.int64)
        m = len(c)
        s1 = np.concatenate(([0], np.cumsum(c)))
        s2 = np.concatenate(([0], np.cumsum(c * np.arange(m, dtype=np.int64))))
        starts = np.arange(m - bs + 1, dtype=np.int64)
        a = s1[starts + bs] - s1[starts]
        ix = s2[starts + bs] - s2[starts] - starts * a
        b = bs * a - ix
        w = (a & 0xFFFF) | ((b & 0xFFFF) << 16)
        for q in np.nonzero(np.isin(w, keys))[0]:
            p = base + int(q)
            if p < nxt:
                continue
            cand = [i for i in want.get(int(w[q]), []) if i not in found]
            if not cand:
                continue
            h = hashlib.sha256(raw[p:p + bs]).digest()[:16]
            ok = [i for i in cand if blocks[i][1] == h]
            if ok:
                found.update(ok)
                nxt = p + bs
    missing = [i for i in range(len(blocks)) if i not in found]
    need = sum(min(bs, size - i * bs) for i in missing)
    print("blocks %d, found %d, missing %d -> %.1f MB of %.1f MB" %
          (len(blocks), len(found), len(missing), need / 1e6, size / 1e6))


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "--plan":
        plan(sys.argv[2], sys.argv[3])
        return
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    out = sys.argv[2] if len(sys.argv) == 3 else sys.argv[1] + ".blockmap"
    size, count = write_map(sys.argv[1], out)
    print("wrote %s (%d bytes, %d blocks)" % (out, size, count))


if __name__ == "__main__":
    main()

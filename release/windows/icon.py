"""icon: draws weaveros.ico, three threads that go over and under three others, and the installer's two pictures of the
same: beside.png on its first and last page, corner.png on the others; and ../weaveros.png, for Linux. Run it when they are to look otherwise:

    python release/windows/icon.py
"""
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
GROUND, WARP, WEFT = (16, 19, 24), (232, 236, 244), ((91, 140, 255), (95, 184, 120), (242, 184, 75))
AT, WIDE = (0.27, 0.5, 0.73), 0.075  # where the threads lie, and half of how wide they are


def colour(x, y):
    """What is at a point from 0 to 1, or nothing outside of the round corners."""
    r = 0.22
    dx, dy = max(r - x, x - 1 + r, 0), max(r - y, y - 1 + r, 0)
    if dx * dx + dy * dy > r * r:
        return None
    down = next((i for i, at in enumerate(AT) if abs(x - at) < WIDE and 0.12 < y < 0.88), None)
    across = next((i for i, at in enumerate(AT) if abs(y - at) < WIDE and 0.12 < x < 0.88), None)
    if down is not None and across is not None:
        return WARP if (down + across) % 2 else WEFT[across]
    for one, other, near, paint in ((down, y, 0, WARP), (across, x, 1, None)):
        if one is not None:  # darker where it goes under the next one
            under = any(abs(other - at) < WIDE + 0.035 and (i + one) % 2 == near for i, at in enumerate(AT))
            c = paint or WEFT[one]
            return tuple(int(v * 0.55) for v in c) if under else c
    return GROUND


def cloth(x, y):
    """The same threads as a whole cloth, from the top left to the bottom right, going out into the dark."""
    x, y = (x + y * 0.35) * 5, (y - x * 0.35) * 5
    i, j = int(x // 1), int(y // 1)
    u, v = x - i, y - j
    gone = max(0.0, min(1.0, 1.15 - 0.16 * (y + 0.2 * x)))
    down, across = 0.2 < u < 0.8, 0.2 < v < 0.8
    over = (i + j) % 2 == 0
    c = GROUND
    if down and (over or not across):
        c = WARP if over or 0.0 < v < 1.0 and not across else GROUND
        c = c if over else tuple(int(t * 0.55) for t in c)
    elif across:
        c = WEFT[j % 3]
        c = c if not over else tuple(int(t * 0.55) for t in c)
    return tuple(int(g + (t - g) * gone) for g, t in zip(GROUND, c))


def png(wide, tall=0, of=colour, fine=4):
    rows, tall = b"", tall or wide
    for j in range(tall):
        rows += b"\0"
        for i in range(wide):
            seen = [of((i + (a + .5) / fine) / wide, (j + (b + .5) / fine) / wide) for a in range(fine) for b in range(fine)]
            there = [c for c in seen if c]
            rows += bytes([sum(c[k] for c in there) // len(there) for k in range(3)] + [255 * len(there) // len(seen)]) if there else b"\0\0\0\0"

    def part(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows, 9)) + part(b"IEND", b"")


def main():
    all_ = [(n, png(n)) for n in (16, 20, 24, 32, 48, 64, 128, 256)]
    head, at = struct.pack("<HHH", 0, 1, len(all_)), 6 + 16 * len(all_)
    for n, data in all_:
        head += struct.pack("<BBBBHHII", n % 256, n % 256, 0, 0, 1, 32, len(data), at)
        at += len(data)
    for name, data in (("weaveros.ico", head + b"".join(d for _, d in all_)), ("corner.png", png(174)), ("beside.png", png(492, 942, cloth, 3)), ("../weaveros.png", png(256))):
        with open(os.path.join(HERE, name), "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()

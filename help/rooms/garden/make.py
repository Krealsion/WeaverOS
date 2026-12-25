"""make: builds the garden's two builds and lays them here, with what they are licensed under.

    python help/rooms/garden/make.py             garden-1.wasm and garden-2.wasm, and licences/
    python help/rooms/garden/make.py picture     draws assets/hedgehog.png anew

It wants what every application for the box wants: `python weaveros.py needs applications`. The two files are kept in the
repository, as a practice room is there for people who build nothing.
"""
import math
import os
import shutil
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))


def build():
    pieces = os.path.join(HERE, "build-boxed", "pieces")
    shutil.rmtree(pieces, ignore_errors=True)  # so that nothing from before is taken for what is made now
    if subprocess.run([sys.executable, "-B", os.path.join(REPO, "weaveros.py"), "make", HERE], stdout=subprocess.DEVNULL).returncode:
        return 1
    if not os.path.isdir(pieces):
        print("make: it was built, but not for the box, whose compiler is not here: `python weaveros.py needs applications`", file=sys.stderr)
        return 1
    for each in ("garden-1", "garden-2"):
        shutil.copyfile(os.path.join(pieces, each + ".wasm"), os.path.join(HERE, each + ".wasm"))
        print("%s.wasm: %d KB" % (each, os.path.getsize(os.path.join(HERE, each + ".wasm")) // 1024))
    shutil.rmtree(os.path.join(HERE, "licences"), ignore_errors=True)
    shutil.copytree(os.path.join(pieces, "garden-1", "licences"), os.path.join(HERE, "licences"))
    return 0


# ---- the hedgehog: shapes from back to front, each a colour and whether a point lies in it ----
WIDE, HIGH, FINE = 208, 156, 3


def oval(x, y, rx, ry, turned=0.0):
    c, s = math.cos(turned), math.sin(turned)
    return lambda px, py: (((px - x) * c + (py - y) * s) / rx) ** 2 + (((py - y) * c - (px - x) * s) / ry) ** 2 <= 1


def spines(x, y, rx, ry, count, deep):
    def within(px, py):
        a = math.atan2((py - y) / ry, (px - x) / rx)
        return math.hypot((px - x) / rx, (py - y) / ry) <= 1 - deep * abs((a / (2 * math.pi) * count) % 1 * 2 - 1) and py < 134
    return within


def snout(px, py):  # from the cheeks to the nose, which points at the bed
    t = (px - 14) / 60
    return 0 <= t <= 1 and abs(py - (106 - 6 * t)) <= 6 + 26 * t ** 0.8


SHAPES = [((0x2f, 0x20, 0x18, 70), oval(110, 143, 84, 9)),
          ((0x5a, 0x3c, 0x2a, 255), oval(74, 138, 14, 9)), ((0x5a, 0x3c, 0x2a, 255), oval(148, 138, 14, 9)),
          ((0x4b, 0x33, 0x27, 255), spines(124, 86, 80, 74, 34, 0.17)), ((0x6e, 0x4c, 0x38, 255), spines(126, 90, 66, 58, 27, 0.2)), ((0x8d, 0x66, 0x4a, 255), spines(128, 94, 50, 42, 20, 0.24)),
          ((0xf0, 0xd2, 0xac, 255), snout), ((0xf0, 0xd2, 0xac, 255), oval(78, 102, 30, 33)),
          ((0xc9, 0x9a, 0x74, 255), oval(88, 70, 12, 13)), ((0xf0, 0xc0, 0xa0, 255), oval(87, 72, 7, 8)),
          ((0xf2, 0xa0, 0x90, 150), oval(74, 114, 9, 6)), ((0x24, 0x1a, 0x18, 255), oval(15, 105, 9, 8)), ((0xff, 0xff, 0xff, 200), oval(12, 102, 2.6, 2.2)),
          ((0x24, 0x1a, 0x18, 255), oval(58, 92, 6.5, 7.5)), ((0xff, 0xff, 0xff, 255), oval(56, 89, 2.4, 2.6)),
          ((0x8a, 0x5a, 0x44, 255), lambda x, y: abs(math.hypot(x - 42, y - 108) - 12) < 1.3 and y > 114)]
SHAPES += [((0xff, 0xff, 0xff, 255), oval(142 + 11 * math.cos(a), 34 + 11 * math.sin(a), 9, 5, a)) for a in (2 * math.pi * i / 8 for i in range(8))]
SHAPES += [((0xf2, 0xb6, 0x32, 255), oval(142, 34, 6.5, 6.5))]


def picture():
    rows = bytearray()
    for y in range(HIGH):
        rows.append(0)
        for x in range(WIDE):
            red = green = blue = solid = 0.0
            for part in range(FINE * FINE):
                px, py = x + (part % FINE + 0.5) / FINE, y + (part // FINE + 0.5) / FINE
                r = g = b = a = 0.0
                for (cr, cg, cb, ca), within in SHAPES:
                    if within(px, py):
                        c = ca / 255
                        r, g, b, a = cr * c + r * (1 - c), cg * c + g * (1 - c), cb * c + b * (1 - c), c + a * (1 - c)
                red, green, blue, solid = red + r, green + g, blue + b, solid + a
            rows += bytes(round(v / solid) if solid else 0 for v in (red, green, blue)) + bytes([round(255 * solid / FINE ** 2)])

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    with open(os.path.join(HERE, "assets", "hedgehog.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", WIDE, HIGH, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))
    return 0


if __name__ == "__main__":
    sys.exit(picture() if sys.argv[1:] == ["picture"] else build())

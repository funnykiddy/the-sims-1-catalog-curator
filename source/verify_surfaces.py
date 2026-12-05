"""Independently check wall/floor edit containers and exported image pixels.

Usage: python verify_surfaces.py /directory/from/verify_surfaces
Requires Pillow. Does not change any input or generated file.
"""

from pathlib import Path
import struct
import sys
from PIL import Image


def resources(b):
    assert b[:9] == b"IFF FILE "
    p = 64
    out = []
    while p < len(b):
        assert len(b) - p >= 76
        size, ident, flags = struct.unpack_from(">IHH", b, p + 4)
        assert 76 <= size <= len(b) - p
        out.append((b[p : p + 4], ident, flags, b[p + 12 : p + 76], b[p + 76 : p + size], p))
        p += size
    return out


def strings(b):
    fmt, count = struct.unpack_from("<hH", b)
    assert fmt == -3
    out, p = [], 4
    for _ in range(count):
        language = b[p]
        p += 1
        end = b.index(0, p)
        value = b[p:end]
        p = end + 1
        end = b.index(0, p)
        comment = b[p:end]
        p = end + 1
        out.append((language, value, comment))
    return fmt, out, b[p:]


def check_map(b, chunks):
    (offset,) = struct.unpack_from(">I", b, 60)
    if b[9:12] != b"2.5":
        return
    m = next(c for c in chunks if c[0] == b"rsmp" and c[-1] == offset)
    body = m[4]
    assert body[8:12] == b"pmsr"
    (count,) = struct.unpack_from("<I", body, 16)
    p, entries = 20, []
    for _ in range(count):
        typ = body[p : p + 4][::-1]
        (n,) = struct.unpack_from("<I", body, p + 4)
        p += 8
        for _ in range(n):
            at, ident, flags = struct.unpack_from("<IHH", body, p)
            p += 8
            end = body.index(0, p)
            name = body[p:end]
            p = end + 1
            p += p % 2
            c = next(c for c in chunks if c[-1] == at)
            assert c[:3] == (typ, ident, flags) and c[3].split(b"\0", 1)[0] == name
            entries.append((typ, ident))
    assert sorted(entries) == sorted(c[:2] for c in chunks if c[0] not in (b"rsmp", b"XXXX"))


def main():
    root = Path(sys.argv[1])
    pairs = 0
    for path in sorted(root.glob("edited-*")):
        original = (root / path.name.replace("edited-", "source-", 1)).read_bytes()
        edited = path.read_bytes()
        before, after = resources(original), resources(edited)
        check_map(edited, after)
        regular = [c for c in after if c[0] != b"rsmp"]
        assert len(regular) == len([c for c in before if c[0] != b"rsmp"])
        for a, b in zip((c for c in before if c[0] != b"rsmp"), regular):
            assert a[:4] == b[:4]
            if a[0] != b"STR#" or a[1] != 0:
                assert a[4] == b[4]
                continue
            old, new = strings(a[4]), strings(b[4])
            assert old[0] == new[0] and old[2] == new[2] and len(old[1]) == len(new[1])
            indexes = [i for i, r in enumerate(old[1]) if r[0] in (0, 1)]
            assert len(indexes) >= 3
            for i, (x, y) in enumerate(zip(old[1], new[1])):
                assert x[0] == y[0] and x[2] == y[2]
                if i == indexes[0]:
                    assert y[1] == x[1] + b" [catalog test]"
                elif i == indexes[1]:
                    assert int(y[1]) == int(x[1]) + 1
                elif i == indexes[2]:
                    assert y[1] == x[1] + b"x" * 1024
                else:
                    assert x == y
        pairs += 1
    assert pairs == 4
    images = 0
    for line in (root / "samples.tsv").read_text().splitlines():
        stem, w, h = line.split("\t")
        w, h = int(w), int(h)
        raw = (root / (stem + ".rgba")).read_bytes()
        assert len(raw) == w * h * 4
        with Image.open(root / (stem + ".png")) as png:
            assert png.size == (w, h) and png.convert("RGBA").tobytes() == raw
        rgb = bytes(
            (raw[p + c] * raw[p + 3] + 238 * (255 - raw[p + 3]) + 127) // 255
            for p in range(0, len(raw), 4)
            for c in range(3)
        )
        with Image.open(root / (stem + ".bmp")) as bmp:
            assert bmp.size == (w, h) and bmp.convert("RGB").tobytes() == rgb
        images += 1
    assert images == 24
    print(
        f"PASS: independent raw parser checked {pairs} real wall/floor edits, untouched resources/translations and rebuilt map offsets"
    )
    print(
        f"PASS: Pillow decoded {images} PNGs and {images} BMPs with exact dimensions and expected pixels"
    )


if __name__ == "__main__":
    main()

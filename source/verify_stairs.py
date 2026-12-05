"""Independent resource-preservation and map checks for staircase test copies.

Usage: python verify_stairs.py 8DSsmldungeonstairs.iff VERIFY_STAIRS_OUTPUT_DIR
Requires Pillow. Reads the input and temporary test copies; changes no files.
"""

from pathlib import Path
from PIL import Image
import hashlib
import io
import struct
import sys

source, folder = Path(sys.argv[1]), Path(sys.argv[2])
original = source.read_bytes()
assert (
    hashlib.sha256(original).hexdigest()
    == "3c7882e7288c1c23b4cb559963e2ef0d0bcc154f7e660baf89f8686cdec6fd64"
)


def chunks(data):
    assert data[:12] == b"IFF FILE 2.5" and len(data) >= 64
    result, p = [], 64
    while p < len(data):
        assert len(data) - p >= 76
        size = struct.unpack_from(">I", data, p + 4)[0]
        assert 76 <= size <= len(data) - p
        result.append((p, data[p : p + 76], data[p + 76 : p + size]))
        p += size
    return result


def key(h):
    return h[:4], struct.unpack_from(">H", h, 8)[0]


def label(h):
    return h[12:].split(b"\0", 1)[0]


def check_map(data):
    entries = chunks(data)
    active = {key(h): (p, h) for p, h, _ in entries if h[:4] not in (b"rsmp", b"XXXX")}
    maps = [(p, b) for p, h, b in entries if h[:4] == b"rsmp"]
    assert len(maps) == 1
    offset, body = maps[0]
    assert struct.unpack_from(">I", data, 60)[0] == offset
    reserved, version, magic, size, types = struct.unpack_from("<II4sII", body)
    assert reserved == version == 0 and magic == b"pmsr" and size == len(body) + 76
    seen, p = set(), 20
    for _ in range(types):
        kind, count = body[p : p + 4][::-1], struct.unpack_from("<I", body, p + 4)[0]
        p += 8
        for _ in range(count):
            start, identifier, flags = struct.unpack_from("<IHH", body, p)
            p += 8
            end = body.index(b"\0", p)
            name, p = body[p:end], end + 1
            p += p % 2
            k = kind, identifier
            assert k not in seen
            seen.add(k)
            actual_start, header = active[k]
            assert (
                start == actual_start
                and flags == struct.unpack_from(">H", header, 10)[0]
                and name == label(header)
            )
    assert p == len(body) and seen == active.keys()


before = [(h, b) for _, h, b in chunks(original) if h[:4] != b"rsmp"]
for mode in ("with-thumbnails", "edited"):
    output = (folder / ("stairs-" + mode + ".iff")).read_bytes()
    after = [(h, b) for _, h, b in chunks(output) if h[:4] != b"rsmp"]
    assert original[:60] == output[:60] and len(before) == len(after)
    changed = 0
    for (h, b), (nh, nb) in zip(before, after):
        assert h[:4] + h[8:] == nh[:4] + nh[8:]
        if mode == "with-thumbnails" and h[:4] == b"BMP_" and label(h).lower() == b"catalog":
            image = Image.open(io.BytesIO(nb))
            image.load()
            assert image.size == (74, 37) and image.mode == "RGB" and b != nb
            changed += 1
        elif mode == "edited" and key(h) == (b"OBJD", 16808):
            assert len(b) == len(nb)
            assert all(b[i] == nb[i] for i in range(len(b)) if i not in (36, 37, 78, 79))
            for offset in (36, 78):
                assert struct.unpack_from("<H", nb, offset)[0] == (
                    struct.unpack_from("<H", b, offset)[0] ^ 1
                )
            changed += 1
        else:
            assert (h, b) == (nh, nb), key(h)
    assert changed == (6 if mode == "with-thumbnails" else 1)
    check_map(output)
assert source.read_bytes() == original
print(
    "PASS: independent parser confirms six catalog BMPs and only intended catalog fields change; every pad/stub, sprite, script and other resource is preserved; map offsets/IDs/flags/labels match"
)

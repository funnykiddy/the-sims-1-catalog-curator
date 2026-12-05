"""Independent container/level metadata and exported-pixel checks.

Usage: python verify_object_graphics.py /input-fixtures /output-from-C++-test
Does not modify originals or outputs. Requires Pillow.
"""

from pathlib import Path
import hashlib
import struct
import sys
from PIL import Image
from verify_surfaces import resources, check_map


def main():
    source, out = map(Path, sys.argv[1:3])
    santa = (source / "tso_christmas_santa.iff").read_bytes()
    elevator = (source / "ssw_elevator_aqTSO-Hotel.iff").read_bytes()
    assert (
        hashlib.sha256(santa).hexdigest()
        == "9f91cc39a510bc094310369e5792247e24b78a56c3befd69863b8a604caf01a0"
    )
    assert (
        hashlib.sha256(elevator).hexdigest()
        == "635acc3aecb1d3fa79a09986621c91ab499fd92478af6c8a0cf033c80c2ec19f"
    )
    sr, er = resources(santa), resources(elevator)
    assert not any(r[0] == b"OBJD" for r in sr)
    assert len([r for r in sr if r[0] == b"XXXX"]) == 1
    assert [(r[1]) for r in sr if r[0] == b"DGRP"] == [1100]
    defs = [r for r in er if r[0] == b"OBJD"]
    assert len(defs) == 5
    visible, pads = {}, []
    for r in defs:
        b = r[4]
        graphic, count = struct.unpack_from("<HH", b, 6)
        table, typ, master, sub = struct.unpack_from("<H2xHHh", b, 14)
        (level,) = struct.unpack_from("<H", b, 112)
        assert typ == 8 and master == 1
        if sub < 0:
            continue
        if graphic:
            assert count == 6 and sub == 1
            visible[level] = r[1]
        else:
            assert table == 0xFFFF and count == 6
            pads.append((level, sub))
    assert visible == {0: 16808, 1: 16809} and sorted(pads) == [(0, 0), (1, 0)]
    saved = (out / "elevator-thumbnail.iff").read_bytes()
    after = resources(saved)
    check_map(saved, after)
    a = [r for r in er if r[0] != b"rsmp"]
    b = [r for r in after if r[0] != b"rsmp"]
    assert len(a) == len(b)
    changes = []
    for old, new in zip(a, b):
        assert old[:4] == new[:4]
        if old[4] != new[4]:
            assert old[0] == b"BMP_" and old[1] == 2000
            changes.append(old[1])
    assert changes == [2000]
    assert not list(out.glob("santa*.iff"))
    images = 0
    for line in (out / "images.tsv").read_text().splitlines():
        name, w, h = line.split("\t")
        w, h = int(w), int(h)
        raw = (out / (name + ".rgba")).read_bytes()
        assert len(raw) == w * h * 4
        with Image.open(out / (name + ".png")) as im:
            assert im.size == (w, h) and im.convert("RGBA").tobytes() == raw
        rgb = bytes(
            (raw[p + c] * raw[p + 3] + 238 * (255 - raw[p + 3]) + 127) // 255
            for p in range(0, len(raw), 4)
            for c in range(3)
        )
        with Image.open(out / (name + ".bmp")) as im:
            assert im.size == (w, h) and im.convert("RGB").tobytes() == rgb
        images += 1
    assert images == 156
    print(
        "PASS: independent raw parser confirms no Santa OBJD, separate elevator levels/pads and a thumbnail-only elevator write with valid map"
    )
    print(
        f"PASS: Pillow independently decoded {images} PNGs and {images} BMPs with exact dimensions, pixels and alpha handling"
    )


if __name__ == "__main__":
    main()

"""Independently decode exported PNG/BMP test images and compare native pixels.

Usage: python verify_image_export.py VERIFY_IMAGE_EXPORT_OUTPUT_DIRECTORY
Requires Pillow. Reads test outputs; changes no files.
"""

from pathlib import Path
from PIL import Image
import binascii
import struct
import sys
import zlib


def main():
    folder = Path(sys.argv[1])
    references = sorted(folder.glob("*.rgba"))
    assert len(references) >= 3
    multi_block = False
    for reference in references:
        raw = reference.read_bytes()
        width, height = struct.unpack_from("<II", raw)
        rgba = raw[8:]
        assert len(rgba) == width * height * 4 and 0 < width <= 4096 and 0 < height <= 4096
        data = reference.with_suffix(".png").read_bytes()
        assert data[:8] == b"\x89PNG\r\n\x1a\n"
        p, types, compressed = 8, [], b""
        while p < len(data):
            length = struct.unpack_from(">I", data, p)[0]
            kind = data[p + 4 : p + 8]
            body = data[p + 8 : p + 8 + length]
            checksum = struct.unpack_from(">I", data, p + 8 + length)[0]
            assert checksum == (binascii.crc32(kind + body) & 0xFFFFFFFF)
            types.append(kind)
            if kind == b"IHDR":
                assert struct.unpack(">IIBBBBB", body) == (width, height, 8, 6, 0, 0, 0)
            elif kind == b"IDAT":
                compressed += body
            elif kind == b"IEND":
                assert not body
            p += length + 12
        assert p == len(data) and types == [b"IHDR", b"IDAT", b"IEND"]
        decoded = zlib.decompress(compressed)
        stride = width * 4
        assert len(decoded) == (stride + 1) * height
        for y in range(height):
            row = decoded[y * (stride + 1) : (y + 1) * (stride + 1)]
            assert row[0] == 0 and row[1:] == rgba[y * stride : (y + 1) * stride]
        if len(decoded) > 65535:
            multi_block = True
        with Image.open(reference.with_suffix(".png")) as im:
            im.load()
            assert im.mode == "RGBA" and im.size == (width, height) and im.tobytes() == rgba
        rgb = bytearray()
        for i in range(0, len(rgba), 4):
            r, g, b, alpha = rgba[i : i + 4]
            rgb.extend(
                (component * alpha + 238 * (255 - alpha) + 127) // 255 for component in (r, g, b)
            )
        with Image.open(reference.with_suffix(".bmp")) as im:
            im.load()
            assert im.mode == "RGB" and im.size == (width, height) and im.tobytes() == rgb
    assert multi_block
    print(
        f"PASS: independently decoded {len(references)} PNGs and {len(references)} BMPs: exact native dimensions/pixels, PNG transparency/CRC/zlib/Adler checks, BMP grey compositing/orientation/padding; multi-block PNG verified"
    )


if __name__ == "__main__":
    main()
